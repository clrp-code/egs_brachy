/*
################################################################################
#
#  egs_brachy phsp_combine.h
#  Copyright (C) 2026 Rowan Thomson, Dave Rogers, Randle Taylor, and Marc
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
#  Author:        Marc Chamberland, 2026
#
################################################################################
*/

/*! \file phsp_combine.h
 *
 * \brief What is needed to combine the phase spaces of parallel jobs without
 * losing particles or adding them twice.
 *
 * When the files of the jobs are deleted once they are combined, the combined
 * file is the only one with their particles. PHSPControl::combine() therefore
 * has to know which particles are in it, to replace it in one step, and to be
 * the only one that does this at a time.
 * */

#ifndef EB_PHSP_COMBINE_H
#define EB_PHSP_COMBINE_H

#include <fstream>
#include <string>
#include <vector>

#include "iaea_config.h"

using namespace std;

/*! \brief does the file exist? */
bool fileExists(const string &path);

/*! \brief does the file exist, and is it not empty? */
bool fileHasData(const string &path);

/*! \brief "job 2" or "jobs 1, 3", for a message */
string namesOfJobs(const vector<int> &jobs);

/*! \brief Particles that follow each other in a combined phase space and are
 * from the file of one job. */
struct PhspBlock {
    int job;            ///< number of the job, or 0 if the particles are not known to be from a job
    IAEA_I64 particles;
    IAEA_I64 histories; ///< original histories, or -1 if unknown
    IAEA_I64 before;    ///< the particles from runs before the one that wrote the file of the job, or -1 if unknown
    bool file_deleted;  ///< the file of the job was deleted once it was combined
    IAEA_I64 first;     ///< index of the first particle in the combined file

    PhspBlock(int j=0, IAEA_I64 p=0, IAEA_I64 h=0, IAEA_I64 b=0, bool deleted=false):
        job(j), particles(p), histories(h), before(b), file_deleted(deleted), first(0) {}
};

/*! \brief The particles of an IAEA phase space, to compare those of two files.
 *
 * A particle that was copied with the IAEA routines is not always the same in
 * each byte. The file has u, v and the sign of w. If the direction is nearly
 * perpendicular to the z axis, w is 0 once it is read, and its sign is lost. The
 * routines also change u and v if u^2+v^2 is above 1. The direction of these
 * particles is left out here. The flag of a new history is left out too: it is
 * set for the first particle of each job. */
class PhspRecords {

    ifstream file;
    IAEA_I64 n_particles;
    size_t record_length; ///< in bytes

    /*! \brief leave out what is not the same in a copy */
    void normalize(string &records) const;

public:

    /*! \brief bytes of a particle in the files that egs_brachy writes: the
     * type, with the sign of w, then the energy, with the flag of a new history
     * as its sign, x, y, z, u, v and the weight */
    static const size_t RECORD_LENGTH = 1 + 7*sizeof(float);

    /*! \brief open the phase space with root name \a root, which has \a n particles */
    PhspRecords(const string &root, IAEA_I64 n);

    IAEA_I64 size() const {
        return n_particles;
    }

    size_t recordLength() const {
        return record_length;
    }

    /*! \brief read \a n particles from index \a first on, as they are compared.
     * The string is shorter if there are not as many. */
    string read(IAEA_I64 first, IAEA_I64 n);

    /*! \brief how many particles from index \a first on, up to \a n, are those
     * at the start of \a other? */
    IAEA_I64 matching(IAEA_I64 first, IAEA_I64 n, PhspRecords &other);

    /*! \brief a checksum of the particles at both ends of the first \a n */
    string checksum(IAEA_I64 n);
};

/*! \brief The list of what is in a combined phase space.
 *
 * It is a text file beside the combined file. Without it, nothing would tell
 * which jobs are in the combined file once their files are deleted. */
class PhspList {

    string checksum; ///< of the particles, to recognize the file that the list is about

public:

    enum Status {
        NONE,    ///< there is no list
        FOREIGN, ///< the file with the name of the list is another kind of file
        DAMAGED, ///< the list is not complete
        COMPLETE
    };

    vector<PhspBlock> blocks; ///< in the order of the combined file

    static string fileName(const string &root) {
        return root + ".jobs";
    }

    /*! \brief read the list of the phase space with root name \a root */
    Status read(const string &root);

    /*! \brief write the list of the phase space with root name \a root, which
     * must be complete. Returns false if this fails. */
    bool write(const string &root);

    /*! \brief does the file \a phsp, with \a histories histories, start with
     * the particles of this list? More can have been added since. */
    bool isAbout(PhspRecords &phsp, IAEA_I64 histories) const;

    IAEA_I64 particles() const;
    IAEA_I64 histories() const;
};

/*! \brief A phase space file of a job that is complete. */
struct PhspJobFile {
    int job;
    string root; ///< root name
    string name; ///< for the log
    IAEA_I64 particles;
    IAEA_I64 histories;
    IAEA_I64 before; ///< the particles from earlier runs, or -1 if unknown
};

/*! \brief Find the particles of the job files in a combined phase space
 * without a list, such as one written by an earlier version of egs_brachy.
 *
 * Only job files that follow each other in the combined file are recognized. If
 * the file of a job has more particles than the combined file has of it, because
 * a later run added them, the histories of this block are not known. */
vector<PhspBlock> findJobs(const string &root, IAEA_I64 particles, IAEA_I64 histories, const vector<PhspJobFile> &files);

/*! \brief Keeps other processes from writing to the same combined phase space
 * at the same time. Waits until it can. The system frees the lock if a process
 * ends without doing so. */
class PhspLock {

    string file_name;
#ifdef _WIN32
    void *handle;
#else
    int descriptor;
#endif

    PhspLock(const PhspLock &);
    PhspLock &operator=(const PhspLock &);

public:

    PhspLock(const string &file);
    ~PhspLock();

    /*! \brief false if the file system does not support locks */
    bool isLocked() const;
};

/*! \brief Wait until the content of the file is on the disk, so that it is not
 * lost if the computer stops. Returns false if it cannot be written. */
bool flushToDisk(const string &path);

/*! \brief root name of the new combined file until it replaces the one with
 * root name \a root */
string newPhspName(const string &root);

/*! \brief Replace the combined phase space with root name \a root, and its
 * list, by the new ones, if these are complete.
 *
 * The list is the last file of the new ones to be written: a new file with a
 * list is complete. So if a process ends between two of the steps of the
 * replacement, the next one can finish it. Returns false if this fails. */
bool finishReplacement(const string &root);

#endif
