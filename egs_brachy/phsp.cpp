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


PHSPControl::PHSPControl(EGS_Input *inp, EGS_AffineTransform *trans, EGS_AdvancedApplication *the_app, Publisher *pub):
    id(-1), app(the_app), is_open(false), is_finished(false), combine_done(false),
    num_written(0), num_total(0), num_orig(0), n_combined(0),
    cur_history(0), last_written_history(-1), transform(trans), boundary_step(1E-4) {

    string dir;
    int err = inp->getInput("phsp output directory", dir);
    if (err) {
        // with the other output files of the run: in the temporary directory
        // of the run, which is moved to the output directory when it ends
        dir = egsJoinPath(app->getOutputDir(), app->getWorkDir());
    } else {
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
    const IAEA_Float E = (IAEA_Float)p->E,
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

    // iaea_new_source does not set the id when it reuses the slot of a
    // source that was destroyed, but stores the source at the index it is
    // passed: pass it an index that no source uses
    id = MAX_NUM_SOURCES - 1;
    IAEA_I32 iaea_idx;
    iaea_new_source(&id, hname, &mode, &iaea_idx, fname.size());

    if (iaea_idx < 0 || id < 0) {
        egsFatal("PHSPControl:: failed to initialize source with IAEA error %d\n", iaea_idx);
    }

    // we're not currently writing any extra parameters
    IAEA_I32 n_extra_float=0, n_extra_int=0;
    iaea_set_extra_numbers(&id, &n_extra_float, &n_extra_int);

    delete[] hname;

    is_open = true;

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


void PHSPControl::finish(EGS_I64 n_orig_particles) {

    if (is_finished) {
        return;
    }

    // a run that wrote no particle still creates its (empty) file
    openIfNeeded();

    IAEA_I64 n_orig = n_orig_particles;
    iaea_set_total_original_particles(&id, &n_orig);
    num_orig = n_orig;

    IAEA_I32 particle_type = ALL_TYPES;
    iaea_get_max_particles(&id, &particle_type, &num_total);

    // no more particles are written; the file is closed by outputResults()
    is_finished = true;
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

static void removePhsp(const string &root) {
    remove((root + ".IAEAheader").c_str());
    remove((root + ".IAEAphsp").c_str());
}


int PHSPControl::combine(const vector<int> &jobs) {

    combine_done = true;
    n_combined = 0;
    num_total = 0;
    num_orig = 0;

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

        if (result != 0 || n_particles < 0 || n_orig < 0 || in_extra_float != 0 || in_extra_int != 0) {
            egsWarning("PHSPControl::combine: %s.* is damaged, incomplete (the size of the file does\n"
                       "    not match its header) or was not scored by egs_brachy: its particles and\n"
                       "    histories are not in the combined file\n", roots[j].c_str());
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
    }

    if (failure.size() > 0 || n_combined == 0) {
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

    return n_combined;
}


void PHSPControl::outputResults() {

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
    }

}
