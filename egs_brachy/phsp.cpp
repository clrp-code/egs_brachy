/*
################################################################################
#
#  egs_brachy phsp.cpp
#  Copyright (C) 2016 Rowan Thomson, Dave Rogers, Randle Taylor, and Marc
#  Chamberland
#
#  This file is part of egs_brachy
#
#  egs_brachy is free software: you can redistribute it and/or modify it
#  under the terms of the GNU Affero General Public License as published
#  by the Free Software Foundation, either version 3 of the License, or
#  (at your option) any later version.
#
#  egs_brachy is distributed in the hope that it will be useful, but
#  WITHOUT ANY WARRANTY; without even the implied warranty of
#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
#  Affero General Public License for more details:
#  <http://www.gnu.org/licenses/>.
#
################################################################################
#
#  When egs_brachy is used for publications, please cite our paper:
#  M. J. P. Chamberland, R. E. P. Taylor, D. W. O. Rogers, and R. M. Thomson,
#  egs brachy: a versatile and fast Monte Carlo code for brachytherapy,
#  Phys. Med. Biol. 61, 8214-8231 (2016).
#
################################################################################
#
#  Author:        Randle Taylor, 2016
#
#  Contributors:  Marc Chamberland
#                 Dave Rogers
#                 Rowan Thomson
#
################################################################################
*/

/*! \file phsp.cpp
 *
 * \brief Implementation of the PHSPControl object.
 * */

#include "phsp.h"
#include <sys/types.h>
#include <sys/stat.h>
#include "egs_interface2.h"
#include "iaea_header.h"
#include "iaea_record.h"
#include <cstdio>

/*! \brief return true if input path is an existing directory */
bool dirExists(string path) {

    struct stat info;
    int res = stat(path.c_str(), &info);
    return res == 0 && (info.st_mode & S_IFDIR);
}


/*! \brief true if file \a path exists */
static bool fileExists(const string &path) {
    struct stat info;
    return stat(path.c_str(), &info) == 0;
}

/*! \brief true if file \a path exists and is not empty */
static bool fileHasData(const string &path) {
    struct stat info;
    return stat(path.c_str(), &info) == 0 && info.st_size > 0;
}

/* An index of the source arrays of the IAEA routines that they never give to
 * a source: they hand out indices 0 to MAX_NUM_SOURCES - 2. */
static const IAEA_I32 IAEA_SPARE_SLOT = MAX_NUM_SOURCES - 1;

/*! \brief open the IAEA phase space with root name \a root, returning the
 * result of iaea_new_source (negative on failure).
 *
 * \a source_id must hold a valid index of the source arrays of the IAEA
 * routines that no open source uses. iaea_new_source only sets the id when it
 * gives the source a new slot: when it reuses the slot of a source that was
 * destroyed, it stores the source at the index it was passed. Passing an
 * index that is not valid (e.g. -1) would make it write out of bounds. */
static IAEA_I32 openIAEA(IAEA_I32 *source_id, const string &root, IAEA_I32 access) {
    vector<char> name(root.begin(), root.end());
    name.push_back('\0');
    IAEA_I32 result;
    iaea_new_source(source_id, &name[0], &access, &result, root.size());
    return result;
}

/* the metadata file of the phase space with root name \a root */
static string metadataFile(const string &root) {
    return root + ".json";
}

/* delete the metadata file of a phase space that was deleted or replaced */
static void removeMetadata(const string &root) {
    if (!readMetadata(metadataFile(root), "phase space").empty()) {
        remove(metadataFile(root).c_str());
    }
}

static void removePhsp(const string &root) {
    remove((root + ".IAEAheader").c_str());
    remove((root + ".IAEAphsp").c_str());
}


PHSPControl::PHSPControl(EGS_Input *inp, EGS_AffineTransform *trans, EGS_AdvancedApplication *the_app, Publisher *pub):
    id(-1), app(the_app), is_open(false), is_finished(false), combine_done(false),
    delete_job_files(false),
    num_written(0), num_total(0), num_orig(0), num_orig_at_open(0), num_before(0), n_combined(0),
    cur_history(0), last_written_history(-1), transform(trans), boundary_step(1E-4) {

    string dir;
    int err = inp->getInput("phsp output directory", dir);
    if (err) {
        // The output directory of the run. The file is not written to the
        // temporary directory of the run like other output files, which are
        // moved to the output directory when the run ends: a later run could
        // then not append to it.
        dir = app->getOutputDir();
    } else {
        // the examples give this directory as $EGS_HOME/egs_brachy/...
        dir = egsExpandPath(dir);
        user_dir = dir;
    }

    if (!dirExists(dir)) {
        egsFatal("PHSPControl:: unable to access directory %s\n", dir.c_str());
    }

    fname = egsJoinPath(dir, app->getOutputFile())+".phsp";

    vector<string> yn_choices;
    yn_choices.push_back("no");
    yn_choices.push_back("yes");
    kill_after_scoring = (bool)inp->getInput("kill after scoring", yn_choices, 0);
    print_header = (bool)inp->getInput("print header", yn_choices, 0);
    delete_job_files = (bool)inp->getInput("delete job files after combining", yn_choices, 0);

    err = inp->getInput("boundary step", boundary_step);


    vector<string> access_choices;
    access_choices.push_back("append");
    access_choices.push_back("write");
    int imode = inp->getInput("access mode", access_choices, 0);
    if (imode == 0) {
        mode = APPEND;
    } else if (imode == 1) {
        mode = WRITE;
    } else {
        egsFatal("PHSPControl:: unknown access mode\n");
    }

    // The file is opened when the first particle is written, or at the end
    // of the simulation if no particle was. It must not be opened here: when
    // the results of a parallel run are combined without running a
    // simulation, this object is created with the name of the combined file,
    // which is written by combine().

    pub->subscribe(this, PARTICLE_ESCAPED_SOURCE);
}


short PHSPControl::getIAEAParticleType(const EGS_Particle *p) {

    if (p->q == 0) {
        return PHOTON;
    } else if (p->q == -1) {
        return ELECTRON;
    } else if (p->q == 1) {
        return POSITRON;
    }

    egsFatal("PHSPControl::Tried to write unknown particle type\n");
    return -1;
}

void PHSPControl::writeParticle(EGS_Particle *p) {

    if (is_finished) {
        return;
    }
    openIfNeeded();

    // first move back to non transformed location
    EGS_Vector new_loc(p->x);
    EGS_Vector new_dir(p->u);
    EGS_Vector new_dir_norm(p->u);

    new_dir_norm.normalize();
    transform->transform(new_loc);
    transform->rotate(new_dir);

    // take very small step so we are ensured to be outside source geom
    new_loc += boundary_step*new_dir_norm;


    // Flag the first particle written from each history. Particles from the
    // same history (e.g. split brem photons) are correlated, and a source
    // reading the file needs to know which particles belong together to
    // calculate uncertainties.
    IAEA_I32 n_stat = cur_history != last_written_history ? 1 : 0;
    last_written_history = cur_history;

    const IAEA_I32 type = getIAEAParticleType(p);

    // The IAEA format stores kinetic energy. The energy of a charged particle
    // received here is its total energy, as on the EGSnrc stack: take the
    // rest mass off. A source reading the file expects kinetic energy, so an
    // electron written with its total energy would be started with 0.511 MeV
    // too much.
    const EGS_Float kinetic_energy = p->q != 0 ? p->E - app->getRM() : p->E;

    const IAEA_Float E = (IAEA_Float)kinetic_energy,
                     wt = (IAEA_Float)p->wt,
                     x = (IAEA_Float)new_loc.x,
                     y = (IAEA_Float)new_loc.y,
                     z = (IAEA_Float)new_loc.z,
                     u = (IAEA_Float)new_dir.x,
                     v = (IAEA_Float)new_dir.y,
                     w = (IAEA_Float)new_dir.z;

    const IAEA_Float extra_float = 0.;
    const IAEA_I32 extra_int = 0;

    iaea_write_particle(&id, &n_stat, &type, &E, &wt, &x, &y, &z, &u, &v, &w, &extra_float, &extra_int);

    num_written++;

    if (kill_after_scoring) {
        p->wt = 0.;
        int np = the_stack->np - 1;
        the_stack->wt[np] = 0;
    }

}


void PHSPControl::initSource() {

    char *hname = new char[fname.size()+1];
    copy(fname.begin(), fname.end(), hname);
    hname[fname.size()] =  '\0';

    // append to an existing file, or start a new one if there is none
    IAEA_I32 open_mode = mode;
    if (mode == APPEND) {
        if (fileHasData(fname + ".IAEAheader") && fileExists(fname + ".IAEAphsp")) {
            checkAppendable();
        } else {
            open_mode = WRITE;
        }
    }

    // iaea_new_source does not set the id when it reuses the slot of a
    // source that was destroyed, but stores the source at the index it is
    // passed: pass it an index that no source uses
    id = IAEA_SPARE_SLOT;
    IAEA_I32 iaea_idx;
    iaea_new_source(&id, hname, &open_mode, &iaea_idx, fname.size());

    if (iaea_idx < 0 || id < 0) {
        egsFatal("PHSPControl:: failed to initialize source %s.* with IAEA error %d\n", fname.c_str(), iaea_idx);
    }

    // the original histories of the particles already in the file
    num_orig_at_open = 0;
    if (open_mode == APPEND) {
        iaea_get_total_original_particles(&id, &num_orig_at_open);
        if (num_orig_at_open < 0) {
            num_orig_at_open = 0;
        }
        IAEA_I64 n_particles = 0;
        IAEA_I32 particle_type = ALL_TYPES;
        iaea_get_max_particles(&id, &particle_type, &n_particles);
        readMetadataBefore(fname, n_particles);
    }
    if (num_before == 0) {
        // of a file that this run replaces, also if the run does not finish
        removeMetadata(fname);
    }

    // we're not currently writing any extra parameters
    IAEA_I32 n_extra_float=0, n_extra_int=0;
    iaea_set_extra_numbers(&id, &n_extra_float, &n_extra_int);

    delete[] hname;

    is_open = true;

}

void PHSPControl::checkAppendable() {

    // A file scored by a version of egs_brachy that did not flag the first
    // particle of each history has no flagged particle among those with a
    // weight below 1 (see EB_IAEASource::checkHistoryFlags). Appending
    // flagged particles to it would give a file that a source can neither
    // group in histories nor recognize as an old file.
    IAEA_I32 check_id = IAEA_SPARE_SLOT, result;
    if (openIAEA(&check_id, fname, READ) < 0) {
        egsFatal("PHSPControl:: failed to read the existing phase space %s.* to append to it\n", fname.c_str());
    }

    IAEA_I64 n_particles = 0;
    IAEA_I32 particle_type = ALL_TYPES;
    iaea_get_max_particles(&check_id, &particle_type, &n_particles);
    const IAEA_I64 n_check = n_particles < 100000 ? n_particles : 100000;

    IAEA_I64 n_split = 0, n_split_flagged = 0;
    for (IAEA_I64 i = 0; i < n_check; i++) {
        IAEA_I32 n_stat, type, extra_ints = 0;
        IAEA_Float E, wt, x, y, z, u, v, w, extra_floats = 0;
        iaea_get_particle(&check_id, &n_stat, &type, &E, &wt, &x, &y, &z, &u, &v, &w, &extra_floats, &extra_ints);
        if (n_stat < 0) {
            break;
        }
        if (wt < 1) {
            n_split++;
            if (n_stat > 0) {
                n_split_flagged++;
            }
        }
    }

    iaea_destroy_source(&check_id, &result);

    if (n_split > 0 && n_split_flagged == 0) {
        egsFatal("PHSPControl:: cannot append to the phase space %s.*:\n"
                 "it was scored by a version of egs_brachy that did not record which particles\n"
                 "belong to the same history. Score a new phase space (access mode = write or\n"
                 "another file name).\n", fname.c_str());
    }
}

void PHSPControl::readMetadataBefore(const string &root, IAEA_I64 n_particles) {

    num_before = n_particles;
    metadata_before = "";
    if (num_before <= 0) {
        return;
    }
    const string text = readMetadata(metadataFile(root), "phase space");
    const string before = to_string((long long)num_before);
    const string particles = metadataMember(text, "particles");
    if (particles == before) {
        metadata_before = text;
    } else if (combine_done && particles == to_string((long long)num_total) &&
               metadataMember(text, "particles before this run") == before) {
        // the same results are combined again
        metadata_before = metadataMember(text, "metadata before this run");
        if (metadata_before == "null") {
            metadata_before = "";
        }
    }
    // Otherwise the file has changed since, e.g. in a run without metadata files
}

IAEA_I64 PHSPControl::particlesBefore(const string &root, IAEA_I64 n_particles) const {

    const string text = readMetadata(metadataFile(root), "phase space");
    const string before = metadataMember(text, "particles before this run");
    if (metadataMember(text, "particles") != to_string((long long)n_particles) || before.empty() || before == "null") {
        // a job only adds to an earlier file in append mode
        return mode == APPEND ? -1 : 0;
    }
    return atoll(before.c_str());
}

void PHSPControl::outputMetadata(const string &root, const EB_MetadataWriter &metadata_writer) {

    const string name = root.substr(root.find_last_of("/\\") + 1);

    EB_JSONObject phase_space;
    phase_space.add("header file", name + ".IAEAheader");
    phase_space.add("content", "particles that leave the source, in the coordinates of the source");
    phase_space.add("particles", (EGS_I64)num_total);
    phase_space.add("original histories", (EGS_I64)num_orig);
    if (combine_done) {
        phase_space.add("job files combined", n_combined);
    }
    phase_space.add("boundary step / cm", boundary_step);
    phase_space.add("kill after scoring", kill_after_scoring);
    if (num_before >= 0) {
        phase_space.add("particles before this run", (EGS_I64)num_before);
    } else {
        phase_space.addUnknown("particles before this run");
    }
    if (!metadata_before.empty()) {
        phase_space.addJSON("metadata before this run", metadata_before);
    } else if (num_before != 0) {
        phase_space.addUnknown("metadata before this run");
    }
    metadata_writer.writeTo(metadataFile(root), "phase space", name + ".IAEAphsp", phase_space);
}

void PHSPControl::openIfNeeded() {
    if (!is_open && !is_finished) {
        initSource();
    }
}


void PHSPControl::update(EB_Message message, void *particle) {
    if (message == PARTICLE_ESCAPED_SOURCE) {
        EGS_Particle *p = static_cast<EGS_Particle *>(particle);
        writeParticle(p);
    }
}


void PHSPControl::finish(EGS_I64 n_histories) {

    if (is_finished) {
        return;
    }

    // a run that wrote no particle still creates its (empty) file
    openIfNeeded();

    // the histories of the particles that were in the file when it was
    // opened plus those of this run
    IAEA_I64 n_orig = num_orig_at_open + (n_histories > 0 ? n_histories : 0);
    iaea_set_total_original_particles(&id, &n_orig);
    num_orig = n_orig;

    IAEA_I32 particle_type = ALL_TYPES;
    iaea_get_max_particles(&id, &particle_type, &num_total);

    // no more particles are written; the file is closed by outputResults()
    is_finished = true;
}


int PHSPControl::combine(const vector<int> &jobs) {

    combine_done = true;
    n_combined = 0;
    num_total = 0;
    num_orig = 0;
    num_before = 0;
    metadata_before = "";

    // The job files are in the directory given by the user or, once each job
    // has finished and moved its output there, in the output directory of
    // the run (where the .egsdat files of the jobs are)
    string dir = user_dir.size() > 0 ? user_dir : app->getOutputDir();
    string final_name = app->getFinalOutputFile();

    combined_fname = egsJoinPath(dir, final_name) + ".phsp";

    // the combined file is written under a temporary name and only replaces
    // an existing combined file once it is complete
    string tmp_fname = combined_fname + "_combining";

    egsInformation("\n          Combining the following phase space files:\n"
                   "=======================================================================\n");

    // find the job files first: nothing is written if there are none
    vector<string> roots, names;
    for (size_t j = 0; j < jobs.size(); j++) {
        char buf[32];
        sprintf(buf, "_w%d.phsp", jobs[j]);
        string root = egsJoinPath(dir, final_name) + buf;
        if (fileHasData(root + ".IAEAheader") && fileExists(root + ".IAEAphsp")) {
            roots.push_back(root);
            names.push_back(final_name + buf);
        } else {
            egsWarning("PHSPControl::combine: no complete phase space file %s.* for job %d:\n"
                       "    its particles and histories are not in the combined file\n",
                       root.c_str(), jobs[j]);
        }
    }

    if (roots.size() == 0) {
        egsWarning("PHSPControl::combine: no phase space files to combine\n");
        return 0;
    }
    size_t n_job_files = roots.size();

    // When the job files are deleted once combined, an existing combined
    // file is all that is left of the job files of earlier runs: in append
    // mode, keep its particles
    bool keep_existing = delete_job_files && mode == APPEND &&
                         fileHasData(combined_fname + ".IAEAheader") && fileExists(combined_fname + ".IAEAphsp");
    if (keep_existing) {
        roots.insert(roots.begin(), combined_fname);
        names.insert(names.begin(), final_name + ".phsp (existing)");
    }

    // Indices to pass to the IAEA routines for the two sources used here
    // (see openIAEA): the spare index for the combined file, and for the job
    // files the index of the phase space scored by this job, now closed, or
    // failing that the last index the routines hand out.
    IAEA_I32 out_id = IAEA_SPARE_SLOT;
    IAEA_I32 in_id = (id >= 0 && id != IAEA_SPARE_SLOT && !is_open) ? id : MAX_NUM_SOURCES - 2;
    IAEA_I32 result;

    if (openIAEA(&out_id, tmp_fname, WRITE) < 0) {
        // (a source that failed to open must not be destroyed)
        egsWarning("PHSPControl::combine: failed to create %s.*: files not combined\n", tmp_fname.c_str());
        return 0;
    }
    IAEA_I32 n_extra_float = 0, n_extra_int = 0;
    iaea_set_extra_numbers(&out_id, &n_extra_float, &n_extra_int);

    IAEA_I64 n_orig_total = 0;
    IAEA_I64 n_before_total = 0; // particles from earlier runs, or -1 if unknown
    int n_existing_merged = 0;
    string failure;

    for (size_t j = 0; j < roots.size() && failure.size() == 0; j++) {

        if (openIAEA(&in_id, roots[j], READ) < 0) {
            failure = "failed to open " + roots[j] + ".*";
            break;
        }

        // only files without extra floats or integers, like those scored by
        // egs_brachy, can be copied to the combined file
        IAEA_I32 in_extra_float = 0, in_extra_int = 0;
        iaea_get_extra_numbers(&in_id, &in_extra_float, &in_extra_int);

        iaea_check_file_size_byte_order(&in_id, &result);

        IAEA_I64 n_particles = 0, n_orig = 0;
        IAEA_I32 particle_type = ALL_TYPES;
        iaea_get_max_particles(&in_id, &particle_type, &n_particles);
        iaea_get_total_original_particles(&in_id, &n_orig);

        // a job records its histories when it finishes: a file without
        // histories belongs to a job that is still running or did not finish
        bool is_job_file = !(keep_existing && j == 0);
        bool unfinished = is_job_file && n_orig == 0;

        if (result != 0 || n_particles < 0 || n_orig < 0 || unfinished || in_extra_float != 0 || in_extra_int != 0) {
            egsWarning("PHSPControl::combine: %s.* is damaged, incomplete (no histories recorded, or\n"
                       "    the size of the file does not match its header) or was not scored by\n"
                       "    egs_brachy: its particles and histories are not in the combined file\n", roots[j].c_str());
            iaea_destroy_source(&in_id, &result);
            continue;
        }

        IAEA_I64 n_copied = 0;
        for (IAEA_I64 i = 0; i < n_particles; i++) {
            IAEA_I32 n_stat, type, extra_ints = 0;
            IAEA_Float E, wt, x, y, z, u, v, w, extra_floats = 0;
            iaea_get_particle(&in_id, &n_stat, &type, &E, &wt, &x, &y, &z, &u, &v, &w, &extra_floats, &extra_ints);
            if (n_stat < 0) {
                break;
            }
            // the first particle of a job does not belong to the last
            // history of the job before it
            if (i == 0) {
                n_stat = 1;
            }
            iaea_write_particle(&out_id, &n_stat, &type, &E, &wt, &x, &y, &z, &u, &v, &w, &extra_floats, &extra_ints);
            if (n_stat < 0) {
                failure = "failed to write to " + tmp_fname + ".*";
                break;
            }
            n_copied++;
        }

        iaea_destroy_source(&in_id, &result);

        if (failure.size() == 0 && n_copied != n_particles) {
            failure = "failed to read all the particles of " + roots[j] + ".*";
        }
        if (failure.size() > 0) {
            break;
        }

        egsInformation("%2d %-40s particles=%-12lld histories=%-12lld\n",
                       (int)(n_combined + 1), names[j].c_str(),
                       (long long)n_particles, (long long)n_orig);

        n_orig_total += n_orig;
        num_total += n_particles;
        n_combined++;
        if (keep_existing && j == 0) {
            n_existing_merged = 1;
        }

        // the particles that are not from this run
        IAEA_I64 n_before = is_job_file ? particlesBefore(roots[j], n_particles) : n_particles;
        n_before_total = n_before < 0 || n_before_total < 0 ? -1 : n_before_total + n_before;
    }

    // When the combined file accumulates the particles of deleted job files
    // (append mode, job files deleted once combined), it must only ever hold
    // the particles of job files that were then deleted: files left behind
    // would be added to it a second time when the results are next combined.
    // So combine all the job files or none.
    if (failure.size() == 0 && delete_job_files && mode == APPEND &&
            n_combined - n_existing_merged != (int)jobs.size()) {
        failure = "the phase space files of some jobs are missing or incomplete. Combine the\n"
                  "    results again with calculation = combine once all the jobs have ended";
    }

    if (failure.size() > 0 || n_combined - n_existing_merged == 0) {
        // leave an existing combined file as it is
        iaea_destroy_source(&out_id, &result);
        removePhsp(tmp_fname);
        if (failure.size() > 0) {
            egsWarning("PHSPControl::combine: %s:\n    the phase space files were not combined\n", failure.c_str());
        } else {
            egsWarning("PHSPControl::combine: no usable phase space files to combine\n");
        }
        n_combined = 0;
        num_total = 0;
        num_orig = 0;
        return 0;
    }

    iaea_set_total_original_particles(&out_id, &n_orig_total);
    num_orig = n_orig_total;
    readMetadataBefore(combined_fname, n_before_total);

    egsInformation("=======================================================================\n");
    egsInformation("%2s %-40s particles=%-12lld histories=%-12lld\n\n", "", "Total",
                   (long long)num_total, (long long)num_orig);

    if (print_header) {
        iaea_print_header(&out_id, &result);
    }

    iaea_destroy_source(&out_id, &result);

    // replace any existing combined file
    removePhsp(combined_fname);
    if (rename((tmp_fname + ".IAEAphsp").c_str(), (combined_fname + ".IAEAphsp").c_str()) != 0 ||
            rename((tmp_fname + ".IAEAheader").c_str(), (combined_fname + ".IAEAheader").c_str()) != 0) {
        egsWarning("PHSPControl::combine: failed to rename %s.* to %s.*\n", tmp_fname.c_str(), combined_fname.c_str());
        n_combined = 0;
        return 0;
    }

    n_combined -= n_existing_merged; // the existing combined file is not a job file

    if (delete_job_files) {
        // only when the combined file holds the particles of all the jobs
        if (n_combined == (int)jobs.size() && n_combined == (int)n_job_files) {
            bool deleted = true;
            for (size_t j = keep_existing ? 1 : 0; j < roots.size(); j++) {
                deleted = remove((roots[j] + ".IAEAheader").c_str()) == 0 && deleted;
                deleted = remove((roots[j] + ".IAEAphsp").c_str()) == 0 && deleted;
                removeMetadata(roots[j]);
            }
            if (deleted) {
                egsInformation("The phase space files of the jobs were deleted\n\n");
            } else {
                egsWarning("PHSPControl::combine: failed to delete some of the phase space files of the jobs.\n"
                           "    Delete them before combining the results again: their particles would be\n"
                           "    added to the combined file a second time\n");
            }
        } else {
            egsWarning("PHSPControl::combine: the phase space files of the jobs were not deleted because\n"
                       "    the files of some jobs are missing from the combined file\n");
        }
    }

    return n_combined;
}


void PHSPControl::outputResults(const EB_MetadataWriter &metadata_writer) {

    string sep(80, '=');

    egsInformation("\n\nPHSP File Scoring\n%s\n", sep.c_str());

    if (combine_done) {
        if (n_combined == 0) {
            egsInformation("\nNo phase space files of parallel jobs were combined\n");
            return;
        }
        egsInformation("\nOutput file             : %s", (combined_fname+".*").c_str());
        egsInformation("\nJob files combined      : %d", n_combined);
        egsInformation("\nTotal Particles         : %lld", (long long)num_total);
        egsInformation("\nOriginal histories      : %lld", (long long)num_orig);
        egsInformation("\nBoundary Step (cm)      : %.2G\n", boundary_step);
        outputMetadata(combined_fname, metadata_writer);
        return;
    }

    if (!is_finished) {
        // results analyzed or combined without running a simulation
        egsInformation("\nNo phase space was scored in this run\n");
        return;
    }

    egsInformation("\nOutput file             : %s", (fname+".*").c_str());
    egsInformation("\nNew Particles written   : %lld", (long long)num_written);
    egsInformation("\nTotal Particles         : %lld", (long long)num_total);
    egsInformation("\nBoundary Step (cm)      : %.2G", boundary_step);

    // close the file of this run the first time its results are output
    if (is_open) {
        IAEA_I32 result;
        if (print_header) {
            iaea_print_header(&id, &result);
        }
        iaea_destroy_source(&id, &result);
        is_open = false;

        // A parallel job that started once the other jobs had run all the
        // histories has nothing to combine: do not leave its empty file
        if (app->getIparallel() > 0 && num_total == 0 && num_orig == 0) {
            removePhsp(fname);
            removeMetadata(fname);
            egsInformation("\nThe empty phase space file of this job was deleted\n");
            return;
        }
    }
    outputMetadata(fname, metadata_writer);

}
