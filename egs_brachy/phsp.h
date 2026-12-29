/*
################################################################################
#
#  egs_brachy phsp.h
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

/*! \file phsp.h
 *
 * \brief Definition of the PHSPControl object.
 * */

#include "egs_functions.h"
#include "egs_input.h"
#include "egs_advanced_application.h"
#include "egs_transformations.h"
#include "metadata.h"
#include "phsp_combine.h"
#include "pubsub.h"
#include "iaea_phsp.h"

class PHSPControl : public Subscriber {

    enum ACCESS {
        READ = 1, ///< IAEA Read mode
        WRITE = 2, ///< IAEA Write mode
        APPEND = 3 ///< IAEA Append mode
    };

    enum PARTICLE_TYPE {
        ALL_TYPES = -1,
        PHOTON = 1,
        ELECTRON = 2,
        POSITRON = 3,
        NEUTRON = 4,
        PROTON = 5
    };

    IAEA_I32 mode;  ///< Access mode
    string fname;   ///< root name of phsp header
    IAEA_I32 id;    ///< IAEA Source ID

    EGS_AdvancedApplication *app; ///< the application scoring the phase space
    string user_dir; ///< 'phsp output directory' input (empty if not given)

    bool is_open;   ///< the phase space file of this run is open for writing
    bool is_finished; ///< the phase space file of this run is complete: no more particles are written
    bool combine_done; ///< the files of the jobs of a parallel run were combined
    bool delete_job_files; ///< delete the files of the jobs once they are combined
    PhspLock *run_lock; ///< held while a run that is not parallel writes its file

    IAEA_I64 num_written; ///< Number of particles written to phsp file
    IAEA_I64 num_total;   ///< Number of particles in the completed file
    IAEA_I64 num_orig;    ///< Number of original histories of the completed file
    IAEA_I64 num_orig_at_open; ///< Original histories of the particles in the file when it was opened

    IAEA_I64 num_before;   ///< Number of particles in the file before this run, or -1 if unknown
    string metadata_before; ///< the metadata of the file before this run, empty if there are none

    string combined_fname;   ///< root name of the combined file of a parallel run
    int n_combined;          ///< number of jobs whose particles are in the combined file

    EGS_I64 cur_history; ///< History the particles being scored belong to
    EGS_I64 last_written_history; ///< History of the last particle written


    EGS_AffineTransform *transform; /*! transform used to return particle to
                                     * origin before writing to phsp */

    EGS_Float boundary_step; /*! Distance to push particle past source boundary
                              *  before  writing to phase space.
                              *  Defaults to 1E-4 cm*/

    bool kill_after_scoring; ///< Set wt = 0 for particle after scoring if true

    bool print_header; ///< User has requested the phsp header gets printed after run

    /*! \brief create/open new source and set extra numbers  */
    void initSource();

    /*! \brief stop if the existing file cannot be appended to because it
     * does not record which particles belong to the same history */
    void checkAppendable();

    /*! \brief keep what is known of the \a n_particles particles (-1 if
     * unknown) that the file with root name \a root has from earlier runs.
     * If the file can have particles of this run already, \a n_with_run is the
     * number of particles that it has then, else -1. */
    void readMetadataBefore(const string &root, IAEA_I64 n_particles, IAEA_I64 n_with_run);

    /*! \brief how many of the \a n_particles particles of the file of a job
     * are from earlier runs, according to its metadata, or -1 if unknown */
    IAEA_I64 particlesBefore(const string &root, IAEA_I64 n_particles) const;

    /*! \brief read the number of particles and original histories in the header
     * of the phase space with root name \a root. Returns false if the file is
     * damaged or not complete. */
    bool readCounts(const string &root, IAEA_I64 &particles, IAEA_I64 &histories);

    /*! \brief copy the next \a n particles of the source \a from to the source
     * \a to, or skip them if \a to is negative. Returns false if this fails. */
    bool copyParticles(IAEA_I32 from, IAEA_I32 to, IAEA_I64 n);

    /*! \brief write a combined file with root name \a root from the \a blocks
     * of the existing combined file for which \a keep is true, and the
     * \a files for which \a add is true. Returns false if this fails, and what is
     * in the file in \a list. */
    bool writeCombined(const string &root, const vector<PhspBlock> &blocks, const vector<bool> &keep,
                       const vector<PhspJobFile> &files, const vector<bool> &add, PhspList &list);

    /*! \brief root name of the phase space of a job in the directory \a dir */
    string jobFile(const string &dir, int job) const;

    /*! \brief are there results (an egsdat file) of the job? */
    bool hasResults(int job) const;

    /*! \brief write the metadata of the file with root name \a root */
    void outputMetadata(const string &root, const EB_MetadataWriter &metadata_writer);

    /*! \brief open the phase space file of this run if it is not open yet */
    void openIfNeeded();


    /*! \brief write a single particle to the phsp */
    void writeParticle(EGS_Particle *p);


    /*! \brief convert a particle to its IAEA Particle type */
    short getIAEAParticleType(const EGS_Particle *p);



public:

    /*! \brief PHSP Control constructor */
    PHSPControl(EGS_Input *inp, EGS_AffineTransform *trans, EGS_AdvancedApplication *app, Publisher *pub);

    ~PHSPControl() {
        delete run_lock;
    }

    /*! \brief set the history that particles scored from now on belong to.
     *
     * The first particle written from each history is flagged in the phase
     * space as starting a new history, so that particles from the same
     * history (e.g. split bremsstrahlung photons) can be grouped when the
     * file is used as a source. */
    void setHistory(EGS_I64 history) {
        cur_history = history;
    }

    /*! \brief complete the phase space file of this run: add the number of
     * histories \a n_histories simulated in this run to the original
     * histories of the particles that were already in the file, and record
     * the sum in the header. The file is closed by outputResults().
     *
     * Called once at the end of the simulation of this run (or job of a
     * parallel run), before the results of parallel jobs are combined. */
    void finish(EGS_I64 n_histories);

    /*! \brief combine the phase space files of the jobs \a jobs of a
     * parallel run into a single file.
     *
     * The particles of the job files are copied to one file named after the
     * combined run, with the sum of the original histories of the jobs in its
     * header. The first particle of each job file starts a new history. The
     * job files are kept unless their deletion was requested.
     *
     * If there is a combined file already, it can be the only one with the
     * particles of some jobs. A list beside it (see PhspList) tells which jobs
     * are in it. The particles of a job file are only added if they are not in
     * it. In write mode, the particles of a job are replaced if the job has a
     * new file, and those of jobs without results are not kept.
     *
     * Returns the number of these jobs whose particles are in the combined
     * file, or 0 if the files were not combined. */
    int combine(const vector<int> &jobs);

    /*! \brief true if the phase space file of this run still has to be
     * completed with finish() */
    bool needsFinish() const {
        return !is_finished && !combine_done;
    }


    /*! \brief output file name and number of particles written, close the
     * phase space file of this run if it is still open, and write its metadata */
    void outputResults(const EB_MetadataWriter &metadata_writer);

    /*! \brief receive PARTICLE_ESCAPED_SOURCE message */
    void update(EB_Message message, void *particle);

};

