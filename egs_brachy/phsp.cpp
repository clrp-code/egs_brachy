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
#include "phsp_combine.h"
#include <algorithm>
#include <map>
#include <set>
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


/*! \brief open the IAEA phase space with root name \a root, returning the
 * result of iaea_new_source (negative on failure).
 *
 * \a source_id is set to the id of the source, or to -1 on failure. */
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

/* delete the list of the jobs in a combined phase space that was replaced */
static void removeList(const string &root) {
    const PhspList::Status status = PhspList().read(root);
    if (status != PhspList::NONE && status != PhspList::FOREIGN) {
        remove(PhspList::fileName(root).c_str());
    }
}


PHSPControl::PHSPControl(EGS_Input *inp, EGS_AffineTransform *trans, EGS_AdvancedApplication *the_app, Publisher *pub):
    id(-1), app(the_app), is_open(false), is_finished(false), combine_done(false),
    delete_job_files(false), run_lock(0),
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

    // The file of a run that is not parallel can be the combined file of a
    // parallel run. It must not be replaced while this run writes to it.
    if (app->getIparallel() == 0) {
        run_lock = new PhspLock(newPhspName(fname) + ".lock");
        if (!finishReplacement(fname)) {
            egsFatal("PHSPControl:: failed to replace %s.* by the combined file that was written before\n", fname.c_str());
        }
    }

    char *hname = new char[fname.size()+1];
    copy(fname.begin(), fname.end(), hname);
    hname[fname.size()] =  '\0';

    // append to an existing file, or start a new one if there is none
    IAEA_I32 open_mode = mode;
    if (mode == APPEND) {
        if (fileHasData(fname + ".IAEAheader") && fileExists(fname + ".IAEAphsp")) {
            checkAppendable();
        } else {
            // A run that was stopped leaves an empty header. The particles of a
            // combined file, which has a list, are not from such a run.
            if (fileHasData(fname + ".IAEAphsp") && fileExists(PhspList::fileName(fname))) {
                egsFatal("PHSPControl:: cannot append to the phase space %s.*:\n"
                         "its header is missing or empty. The file has the combined particles of a parallel\n"
                         "run. To score a new phase space, move it to another place.\n", fname.c_str());
            }
            open_mode = WRITE;
        }
    }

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
        readMetadataBefore(fname, n_particles, -1);
    }
    if (num_before == 0) {
        // of a file that this run replaces, also if the run does not finish
        removeMetadata(fname);
    }
    if (open_mode == WRITE) {
        removeList(fname);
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
    IAEA_I32 check_id = -1, result;
    if (openIAEA(&check_id, fname, READ) < 0) {
        egsFatal("PHSPControl:: failed to read the existing phase space %s.* to append to it\n", fname.c_str());
    }

    IAEA_I64 n_particles = 0;
    IAEA_I32 particle_type = ALL_TYPES;
    iaea_get_max_particles(&check_id, &particle_type, &n_particles);
    const IAEA_I64 n_check = n_particles < 100000 ? n_particles : 100000;

    // the new particles would be after those that are not in the header
    IAEA_I32 size_result;
    iaea_check_file_size_byte_order(&check_id, &size_result);
    if (size_result != 0) {
        egsFatal("PHSPControl:: cannot append to the phase space %s.*:\n"
                 "the size of the .IAEAphsp file does not match its header, for example because a run\n"
                 "that wrote to it was stopped. The header has %lld particles, which are the first %lld\n"
                 "bytes of the file. To append to these, cut the file to this size.\n", fname.c_str(),
                 (long long)n_particles, (long long)n_particles*(long long)PhspRecords::RECORD_LENGTH);
    }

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

void PHSPControl::readMetadataBefore(const string &root, IAEA_I64 n_particles, IAEA_I64 n_with_run) {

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
    } else if (particles == to_string((long long)n_with_run) &&
               metadataMember(text, "particles before this run") == before) {
        // the results of the run are combined again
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


bool PHSPControl::readCounts(const string &root, IAEA_I64 &particles, IAEA_I64 &histories) {

    particles = histories = 0;
    IAEA_I32 file_id = -1, result, size_result;
    if (openIAEA(&file_id, root, READ) < 0) {
        return false;
    }

    // only files without extra floats or integers, like those scored by
    // egs_brachy, can be copied to a combined file
    IAEA_I32 extra_float = 0, extra_int = 0, particle_type = ALL_TYPES;
    iaea_get_extra_numbers(&file_id, &extra_float, &extra_int);
    iaea_check_file_size_byte_order(&file_id, &size_result);
    iaea_get_max_particles(&file_id, &particle_type, &particles);
    iaea_get_total_original_particles(&file_id, &histories);
    iaea_destroy_source(&file_id, &result);

    return size_result == 0 && particles >= 0 && histories >= 0 && extra_float == 0 && extra_int == 0;
}

bool PHSPControl::copyParticles(IAEA_I32 from, IAEA_I32 to, IAEA_I64 n) {

    for (IAEA_I64 i = 0; i < n; i++) {
        IAEA_I32 n_stat, type, extra_ints = 0;
        IAEA_Float E, wt, x, y, z, u, v, w, extra_floats = 0;
        iaea_get_particle(&from, &n_stat, &type, &E, &wt, &x, &y, &z, &u, &v, &w, &extra_floats, &extra_ints);
        if (n_stat < 0) {
            return false;
        }
        if (to < 0) {
            continue; // only skip them
        }
        // the first particle of a job does not belong to the last history of
        // the job before it
        if (i == 0) {
            n_stat = 1;
        }
        iaea_write_particle(&to, &n_stat, &type, &E, &wt, &x, &y, &z, &u, &v, &w, &extra_floats, &extra_ints);
        if (n_stat < 0) {
            return false;
        }
    }
    return true;
}

bool PHSPControl::writeCombined(const string &root, const vector<PhspBlock> &blocks, const vector<bool> &keep,
                                const vector<PhspJobFile> &files, const vector<bool> &add, PhspList &list) {

    remove(PhspList::fileName(root).c_str());

    IAEA_I32 out_id = -1, in_id = -1, result;
    if (openIAEA(&out_id, root, WRITE) < 0) {
        egsWarning("PHSPControl::combine: failed to create %s.*\n", root.c_str());
        return false;
    }
    IAEA_I32 n_extra_float = 0, n_extra_int = 0;
    iaea_set_extra_numbers(&out_id, &n_extra_float, &n_extra_int);

    string failure;
    int n_listed = 0;

    // the particles that are kept from the existing file
    IAEA_I64 kept_particles = 0, kept_histories = 0;
    vector<int> kept_jobs;
    for (size_t b = 0; b < blocks.size(); b++) {
        if (keep[b]) {
            list.blocks.push_back(blocks[b]);
            kept_particles += blocks[b].particles;
            kept_histories += blocks[b].histories;
            if (blocks[b].job > 0) {
                kept_jobs.push_back(blocks[b].job);
            }
        }
    }
    if (!list.blocks.empty()) {
        if (openIAEA(&in_id, combined_fname, READ) < 0) {
            failure = "failed to open " + combined_fname + ".*";
        } else {
            for (size_t b = 0; b < blocks.size() && failure.empty(); b++) {
                if (!copyParticles(in_id, keep[b] ? out_id : -1, blocks[b].particles)) {
                    failure = "failed to copy the particles of " + combined_fname + ".*";
                }
            }
            iaea_destroy_source(&in_id, &result);
            egsInformation("%2d %-40s particles=%-12lld histories=%-12lld\n", ++n_listed,
                           (app->getFinalOutputFile() + ".phsp (existing)").c_str(),
                           (long long)kept_particles, (long long)kept_histories);
            if (!kept_jobs.empty()) {
                egsInformation("   (from %s)\n", namesOfJobs(kept_jobs).c_str());
            }
        }
    }

    for (size_t f = 0; f < files.size() && failure.empty(); f++) {
        if (!add[f]) {
            continue;
        }
        if (openIAEA(&in_id, files[f].root, READ) < 0) {
            failure = "failed to open " + files[f].root + ".*";
            break;
        }
        if (!copyParticles(in_id, out_id, files[f].particles)) {
            failure = "failed to copy the particles of " + files[f].root + ".*";
        }
        iaea_destroy_source(&in_id, &result);
        egsInformation("%2d %-40s particles=%-12lld histories=%-12lld\n", ++n_listed, files[f].name.c_str(),
                       (long long)files[f].particles, (long long)files[f].histories);
        list.blocks.push_back(PhspBlock(files[f].job, files[f].particles, files[f].histories, files[f].before));
    }

    IAEA_I64 n_histories = list.histories();
    iaea_set_total_original_particles(&out_id, &n_histories);
    if (print_header && failure.empty()) {
        iaea_print_header(&out_id, &result);
    }
    iaea_destroy_source(&out_id, &result);

    // Some errors are only known once the file is closed, e.g. if the disk is
    // full, and the routines do not report them
    IAEA_I64 particles_written, histories_written;
    if (failure.empty() && (!readCounts(root, particles_written, histories_written) ||
                            particles_written != list.particles() || histories_written != n_histories)) {
        failure = "failed to write all the particles to " + root + ".*";
    }
    if (failure.empty() && (!flushToDisk(root + ".IAEAphsp") || !flushToDisk(root + ".IAEAheader"))) {
        failure = "failed to write " + root + ".*";
    }
    // the list tells finishReplacement() that the file is complete
    if (failure.empty() && !list.write(root)) {
        failure = "failed to write " + PhspList::fileName(root);
    }
    if (!failure.empty()) {
        egsWarning("PHSPControl::combine: %s\n", failure.c_str());
        removePhsp(root);
        remove(PhspList::fileName(root).c_str());
        return false;
    }
    return true;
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
    const string dir = user_dir.size() > 0 ? user_dir : app->getOutputDir();
    const string final_name = app->getFinalOutputFile();

    combined_fname = egsJoinPath(dir, final_name) + ".phsp";
    const string combined = combined_fname + ".*"; // for messages

    egsInformation("\n          Combining the following phase space files:\n"
                   "=======================================================================\n");

    // the combined file is written under a temporary name and only replaces
    // an existing combined file once it is complete
    const string lock_file = newPhspName(combined_fname) + ".lock";
    PhspLock lock(lock_file);
    const bool delete_files = delete_job_files && lock.isLocked();
    if (!lock.isLocked()) {
        egsWarning("PHSPControl::combine: the file %s cannot be locked. No other run must write to\n"
                   "    the combined file at the same time.%s\n", lock_file.c_str(),
                   delete_job_files ? " The files of the jobs are not deleted." : "");
    }
    if (!finishReplacement(combined_fname)) {
        return 0;
    }

    // The files of the jobs
    vector<PhspJobFile> files;
    vector<int> without_file, not_complete;
    for (size_t j = 0; j < jobs.size(); j++) {
        PhspJobFile file;
        file.job = jobs[j];
        file.root = jobFile(dir, jobs[j]);
        file.name = egsStripPath(file.root);
        if (!fileExists(file.root + ".IAEAheader") && !fileExists(file.root + ".IAEAphsp")) {
            without_file.push_back(jobs[j]);
        } else if (!fileHasData(file.root + ".IAEAheader") || !fileExists(file.root + ".IAEAphsp") ||
                   !readCounts(file.root, file.particles, file.histories) || file.histories == 0) {
            // a job records its histories when it finishes: a file without
            // histories is that of a job that is still running or did not finish
            not_complete.push_back(jobs[j]);
        } else {
            file.before = particlesBefore(file.root, file.particles);
            files.push_back(file);
        }
    }

    // What is in the existing combined file. The list has the particles that
    // egs_brachy combined. A run that is not parallel can have added others
    // since: they are only in this file, and are taken as a block without a job.
    // If one of its two files is missing or empty, the other one is still there
    // to repair it.
    const bool exists = fileHasData(combined_fname + ".IAEAheader") || fileHasData(combined_fname + ".IAEAphsp");
    IAEA_I64 n_existing = 0, n_existing_orig = 0;
    const bool readable = exists && readCounts(combined_fname, n_existing, n_existing_orig);

    PhspList existing;
    const PhspList::Status status = existing.read(combined_fname);
    if (status == PhspList::FOREIGN) {
        egsWarning("PHSPControl::combine: the phase space files were not combined. egs_brachy writes a list of\n"
                   "    the jobs to %s, and there is another kind of file with this name.\n",
                   PhspList::fileName(combined_fname).c_str());
        return 0;
    }

    // It can be the only file with some of the particles
    if (exists && !readable && (mode == APPEND || !without_file.empty() || !not_complete.empty())) {
        egsWarning("PHSPControl::combine: the phase space files were not combined. %s cannot be read,\n"
                   "    or its size does not match its header, and it can be the only file with the particles\n"
                   "    of some jobs. To combine the files of the jobs without it, move it to another place.\n",
                   combined.c_str());
        return 0;
    }

    vector<PhspBlock> blocks;
    bool listed = false;
    if (readable) {
        PhspRecords records(combined_fname, n_existing);
        listed = status == PhspList::COMPLETE && existing.isAbout(records, n_existing_orig);
        if (listed) {
            blocks = existing.blocks;
            const IAEA_I64 n = n_existing - existing.particles();
            const IAEA_I64 n_orig = n_existing_orig - existing.histories();
            if (n > 0 || n_orig > 0) {
                blocks.push_back(PhspBlock(0, n, n_orig, n));
                blocks.back().first = existing.particles();
            }
        } else {
            blocks = findJobs(combined_fname, n_existing, n_existing_orig, files);
        }
    }

    // The process that deleted the files of a job can have been stopped after the
    // first one, the header
    for (size_t j = not_complete.size(); j-- > 0 && listed;) {
        const string root = jobFile(dir, not_complete[j]);
        for (size_t b = 0; b < blocks.size() && !fileExists(root + ".IAEAheader"); b++) {
            if (blocks[b].job != not_complete[j]) {
                continue;
            }
            bool combined_before = blocks[b].particles == 0 && !fileHasData(root + ".IAEAphsp");
            if (blocks[b].particles > 0) {
                PhspRecords records(combined_fname, n_existing), job_file(root, blocks[b].particles);
                combined_before = records.matching(blocks[b].first, blocks[b].particles, job_file) == blocks[b].particles;
            }
            if (combined_before) {
                if (delete_files) {
                    removePhsp(root);
                }
                without_file.push_back(not_complete[j]);
                not_complete.erase(not_complete.begin() + j);
                break;
            }
        }
    }

    // Compare the file of each job with the particles of this job in the
    // combined file. They are the same if the job files are kept, if the file
    // was not deleted because the process that combined it was interrupted, or
    // if the job was run again with the same random numbers. A job file to which
    // a later run added particles starts with those in the combined file.
    // The file of a run with the same random numbers and fewer histories is only
    // a part of them.
    vector<int> block_of_file(files.size(), -1); // the particles in the combined file that are the same
    vector<bool> equal(files.size(), false); // the job file has all of these
    vector<bool> replaced(blocks.size(), false); // by a job file that has these particles and more
    map<int, size_t> last_block;
    for (size_t b = 0; b < blocks.size(); b++) {
        last_block[blocks[b].job] = b;
    }
    for (size_t f = 0; f < files.size(); f++) {
        for (size_t b = 0; b < blocks.size(); b++) {
            if (blocks[b].job != files[f].job || (mode != APPEND && last_block[files[f].job] != b)) {
                continue;
            }
            const PhspBlock &block = blocks[b];
            const PhspJobFile &file = files[f];
            const bool more = file.particles >= block.particles && file.histories >= block.histories;
            const bool less = file.particles <= block.particles && file.histories <= block.histories;
            bool same = more || (less && mode == APPEND);
            if (block.particles > 0) {
                const IAEA_I64 n = min(block.particles, file.particles);
                PhspRecords records(combined_fname, n_existing), job_file(file.root, file.particles);
                same = same && n > 0 && records.matching(block.first, n, job_file) == n;
            } else {
                // nothing to compare: it is only the same file if it was kept
                same = same && !block.file_deleted;
            }
            if (same && !less) {
                replaced[b] = true;
            } else if (same) {
                block_of_file[f] = (int)b;
                equal[f] = more;
            }
        }
    }

    // The files of the jobs to add, and the particles of the existing file to
    // keep. In append mode, these are all those that are not in a job file. In
    // write mode, the combined file is that of the results that are combined:
    // keep the last particles of each job with results, unless it has a new
    // file.
    vector<bool> add(files.size(), false), keep(blocks.size(), false);
    set<int> new_jobs;
    for (size_t f = 0; f < files.size(); f++) {
        if (block_of_file[f] < 0) {
            add[f] = true;
            new_jobs.insert(files[f].job);
        }
    }
    bool changed = !new_jobs.empty();
    IAEA_I64 n_dropped = 0;
    for (size_t b = 0; b < blocks.size(); b++) {
        const int job = blocks[b].job;
        if (replaced[b]) {
            continue;
        }
        keep[b] = mode == APPEND || (job > 0 && last_block[job] == b && new_jobs.count(job) == 0 && hasResults(job));
        if (!keep[b]) {
            changed = true;
            n_dropped += blocks[b].particles;
        }
    }
    changed = changed && !files.empty();

    if (changed && !listed && n_dropped > 0 && !(without_file.empty() && not_complete.empty())) {
        vector<int> unknown(without_file);
        unknown.insert(unknown.end(), not_complete.begin(), not_complete.end());
        sort(unknown.begin(), unknown.end());
        egsWarning("PHSPControl::combine: the phase space files were not combined. There is no complete phase\n"
                   "    space file of %s, and %s can be the only file\n"
                   "    with these particles: there is no list of the jobs in this file. To combine the files of the\n"
                   "    other jobs without it, move it to another place.\n", namesOfJobs(unknown).c_str(), combined.c_str());
        return 0;
    }

    if (changed) {
        vector<int> replaced_jobs;
        for (size_t b = 0; b < blocks.size(); b++) {
            if (replaced[b]) {
                replaced_jobs.push_back(blocks[b].job);
            }
        }
        if (delete_files && !replaced_jobs.empty()) {
            egsInformation("   (the particles of %s in the existing file are also at the start of the job file)\n",
                           namesOfJobs(replaced_jobs).c_str());
        }
        for (size_t f = 0; f < files.size(); f++) {
            if (block_of_file[f] < 0) {
                continue;
            }
            if (delete_files || !equal[f]) {
                egsInformation("   %-40s is in the existing file already\n", files[f].name.c_str());
            } else {
                // copy the job files that are kept in the order of the jobs,
                // whatever the order in which they were combined before
                keep[block_of_file[f]] = false;
                add[f] = true;
            }
        }
    }

    // Jobs whose particles are missing
    vector<int> missing;
    for (size_t j = 0; j < without_file.size(); j++) {
        const map<int, size_t>::const_iterator block = last_block.find(without_file[j]);
        if (block == last_block.end() || (changed && !keep[block->second])) {
            missing.push_back(without_file[j]);
        }
    }
    if (!missing.empty()) {
        egsWarning("PHSPControl::combine: there is no phase space file of %s, and %s\n", namesOfJobs(missing).c_str(),
                   readable && !listed ? "it is not known if the particles\n"
                   "    are in the combined file: there is no list of the jobs in this file" :
                   "the particles and histories\n    are not in the combined file");
    }
    if (!not_complete.empty()) {
        egsWarning("PHSPControl::combine: the phase space file of %s is not complete: the job is still\n"
                   "    running or did not finish, or the size of the file does not match its header. The\n"
                   "    particles and histories of this file are not in the combined file.\n",
                   namesOfJobs(not_complete).c_str());
    }

    PhspList list;
    if (changed) {
        for (size_t b = 0; b < blocks.size(); b++) {
            if (blocks[b].histories < 0 && keep[b]) {
                egsWarning("PHSPControl::combine: the phase space files were not combined. %s has a part of\n"
                           "    the particles in the file of a job, and particles that are not from these jobs. The\n"
                           "    number of histories of each is not known. To combine the files of the jobs without\n"
                           "    it, move it to another place.\n", combined.c_str());
                return 0;
            }
            blocks[b].file_deleted = find(block_of_file.begin(), block_of_file.end(), (int)b) == block_of_file.end();
        }
        if (!writeCombined(newPhspName(combined_fname), blocks, keep, files, add, list)) {
            egsWarning("    The phase space files were not combined\n");
            return 0;
        }
    } else {
        list.blocks = blocks;
    }

    // The particles from before this run are all those that are not the last
    // ones of a job, and those that were in the file of the job before it ran
    IAEA_I64 n_before = 0;
    set<int> combined_jobs;
    for (size_t b = list.blocks.size(); b-- > 0;) {
        const PhspBlock &block = list.blocks[b];
        const bool of_this_run = find(jobs.begin(), jobs.end(), block.job) != jobs.end() &&
                                 combined_jobs.insert(block.job).second;
        const IAEA_I64 n = of_this_run ? block.before : block.particles;
        n_before = n < 0 || n_before < 0 ? -1 : n_before + n;
    }
    if (combined_jobs.empty()) {
        egsWarning("PHSPControl::combine: no phase space files to combine\n");
        return 0;
    }
    readMetadataBefore(combined_fname, n_before, n_existing);

    if (changed) {
        if (n_dropped > 0) {
            egsInformation("   (%lld particles of earlier results in %s.phsp.* are not kept)\n",
                           (long long)n_dropped, final_name.c_str());
        }
        // a run that does not use the lock can have written to it
        IAEA_I64 n_now = 0, n_now_orig = 0;
        const bool exists_now = fileHasData(combined_fname + ".IAEAheader") || fileHasData(combined_fname + ".IAEAphsp");
        const bool readable_now = exists_now && readCounts(combined_fname, n_now, n_now_orig);
        if (exists_now != exists || readable_now != readable || n_now != n_existing || n_now_orig != n_existing_orig) {
            remove(PhspList::fileName(newPhspName(combined_fname)).c_str());
            removePhsp(newPhspName(combined_fname));
            egsWarning("PHSPControl::combine: the phase space files were not combined. Another run wrote to\n"
                       "    %s at the same time. Combine the results again.\n", combined.c_str());
            return 0;
        }
        if (!finishReplacement(combined_fname)) {
            return 0;
        }
        num_total = list.particles();
        num_orig = list.histories();
        egsInformation("=======================================================================\n");
        egsInformation("%2s %-40s particles=%-12lld histories=%-12lld\n\n", "", "Total",
                       (long long)num_total, (long long)num_orig);
    } else {
        num_total = n_existing;
        num_orig = n_existing_orig;
        n_combined = (int)combined_jobs.size();
        egsInformation("%s has the particles of these jobs already: it is not changed\n\n", combined.c_str());
        if (list.particles() == n_existing && list.histories() == n_existing_orig && !list.write(combined_fname)) {
            egsWarning("PHSPControl::combine: failed to write %s\n", PhspList::fileName(combined_fname).c_str());
            return n_combined; // do not delete the files of the jobs
        }
    }
    n_combined = (int)combined_jobs.size();

    // the combined file has the particles of all the complete files
    if (delete_files && !files.empty()) {
        bool deleted = true;
        for (size_t f = 0; f < files.size(); f++) {
            deleted = remove((files[f].root + ".IAEAheader").c_str()) == 0 && deleted;
            deleted = remove((files[f].root + ".IAEAphsp").c_str()) == 0 && deleted;
            removeMetadata(files[f].root);
        }
        if (deleted) {
            // a new file of one of these jobs is then from another run
            for (size_t b = 0; b < list.blocks.size(); b++) {
                list.blocks[b].file_deleted = true;
            }
            if (list.particles() == num_total && list.histories() == num_orig) {
                list.write(combined_fname);
            }
            egsInformation("The phase space files of the jobs were deleted\n\n");
        } else {
            egsWarning("PHSPControl::combine: failed to delete some of the phase space files of the jobs\n");
        }
    }

    return n_combined;
}

string PHSPControl::jobFile(const string &dir, int job) const {
    char buf[32];
    sprintf(buf, "_w%d.phsp", job);
    return egsJoinPath(dir, app->getFinalOutputFile() + buf);
}

bool PHSPControl::hasResults(int job) const {
    char buf[32];
    sprintf(buf, "_w%d.egsdat", job);
    const string file = egsJoinPath(app->getOutputDir(), app->getFinalOutputFile() + buf);
    return fileExists(file) || fileExists(file + ".gz");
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

    delete run_lock;
    run_lock = 0;

}
