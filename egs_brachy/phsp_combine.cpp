/*
################################################################################
#
#  egs_brachy phsp_combine.cpp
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

/*! \file phsp_combine.cpp
 *
 * \brief Implementation of what is needed to combine phase spaces.
 * */

#include "phsp_combine.h"
#include "egs_functions.h"
#include "metadata.h"

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <sys/stat.h>
#include <sys/types.h>

#ifdef _WIN32
    #define NOMINMAX
    #include <fcntl.h>
    #include <io.h>
    #include <windows.h>
#else
    #include <fcntl.h>
    #include <unistd.h>
#endif

/* size of the file in bytes, or -1 if it does not exist */
static long long fileSize(const string &path) {
#ifdef _WIN32
    struct _stat64 info; // stat() fails for files of more than 2 GB
    return _stat64(path.c_str(), &info) == 0 ? (long long)info.st_size : -1;
#else
    struct stat info;
    return stat(path.c_str(), &info) == 0 ? (long long)info.st_size : -1;
#endif
}

bool fileExists(const string &path) {
    return fileSize(path) >= 0;
}

bool fileHasData(const string &path) {
    return fileSize(path) > 0;
}

string namesOfJobs(const vector<int> &jobs) {
    ostringstream numbers;
    numbers << (jobs.size() > 1 ? "jobs " : "job ");
    for (size_t j=0; j < jobs.size(); j++) {
        numbers << (j > 0 ? ", " : "") << jobs[j];
    }
    return numbers.str();
}


// --- PhspRecords -----------------------------------------------------------

/* particles that are read at once */
static const IAEA_I64 N_READ = 10000;

PhspRecords::PhspRecords(const string &root, IAEA_I64 n):
    file((root + ".IAEAphsp").c_str(), ios::binary), n_particles(n), record_length(0) {

    if (file && n > 0) {
        file.seekg(0, ios::end);
        record_length = (size_t)((IAEA_I64)file.tellg()/n);
    }
}

/* bytes of a particle in the files that egs_brachy writes: the type, with the
 * sign of w, then the energy, with the flag of a new history as its sign, x, y,
 * z, u, v and the weight */
static const size_t RECORD_LENGTH = 1 + 7*sizeof(float);

/* The w of a direction is 0 once it is read if u^2+v^2 is rounded to 1, so if it
 * is above 1 - 6e-8 */
static const float MAX_UV_SQUARED = 1 - 1e-6f;

void PhspRecords::normalize(string &records) const {

    if (record_length != RECORD_LENGTH) {
        return;
    }
    for (size_t i=0; i + RECORD_LENGTH <= records.size(); i += RECORD_LENGTH) {
        char *type = &records[i], *values = type + 1;
        float energy, uv[2];
        memcpy(&energy, values, sizeof(energy));
        energy = fabs(energy);
        memcpy(values, &energy, sizeof(energy));
        memcpy(uv, values + 4*sizeof(float), sizeof(uv));
        if (!(uv[0]*uv[0] + uv[1]*uv[1] < MAX_UV_SQUARED)) {
            *type = (char)abs((signed char)*type);
            memset(values + 4*sizeof(float), 0, sizeof(uv));
        }
    }
}

string PhspRecords::read(IAEA_I64 first, IAEA_I64 n) {

    n = min(n, n_particles - first);
    if (n <= 0 || record_length == 0) {
        return "";
    }
    string records((size_t)n*record_length, '\0');
    file.clear();
    file.seekg((streamoff)first*(streamoff)record_length);
    file.read(&records[0], records.size());
    records.resize((size_t)max((streamsize)0, file.gcount()));
    normalize(records);
    return records;
}

IAEA_I64 PhspRecords::matching(IAEA_I64 first, IAEA_I64 n, PhspRecords &other) {

    n = min(n, min(n_particles - first, other.n_particles));
    if (record_length != other.record_length || record_length == 0) {
        return 0;
    }
    for (IAEA_I64 done=0; done < n; done += N_READ) {
        const IAEA_I64 n_read = min(N_READ, n - done);
        const string a = read(first + done, n_read), b = other.read(done, n_read);
        if (a != b || a.size() != (size_t)n_read*record_length) {
            size_t same = 0;
            while (same < min(a.size(), b.size()) && a[same] == b[same]) {
                same++;
            }
            return done + (IAEA_I64)(same/record_length);
        }
    }
    return n;
}

string PhspRecords::checksum(IAEA_I64 n) {
    const IAEA_I64 n_end = min(n, (IAEA_I64)1000);
    return sha256(read(0, n_end) + read(n - n_end, n_end));
}


// --- PhspList --------------------------------------------------------------

static const string LIST_TITLE = "egs_brachy list of the jobs in a combined phase space";
static const string LIST_COLUMNS = "job particles histories particles_before_the_run file_deleted";
static const string LIST_END = "end";

PhspList::Status PhspList::read(const string &root) {

    blocks.clear();
    checksum = "";
    if (!fileExists(fileName(root))) {
        return NONE;
    }
    if (!fileHasData(fileName(root))) {
        return DAMAGED; // for example because the computer stopped
    }
    ifstream in(fileName(root).c_str());
    string line, name;
    if (!getline(in, line) || line != LIST_TITLE) {
        return FOREIGN;
    }
    if (!getline(in, line) || !(istringstream(line) >> name >> checksum) || !getline(in, line) || line != LIST_COLUMNS) {
        return DAMAGED;
    }
    while (getline(in, line) && line != LIST_END) {
        PhspBlock block;
        istringstream values(line);
        if (!(values >> block.job >> block.particles >> block.histories >> block.before >> block.file_deleted)) {
            return DAMAGED;
        }
        block.first = particles();
        blocks.push_back(block);
    }
    return line == LIST_END ? COMPLETE : DAMAGED;
}

bool PhspList::write(const string &root) {

    PhspRecords phsp(root, particles());
    checksum = phsp.checksum(particles());

    // a list that is read while it is written would not be complete
    const string name = fileName(root), new_name = name + "_new";
    ofstream out(new_name.c_str());
    out << LIST_TITLE << "\nchecksum " << checksum << "\n" << LIST_COLUMNS << "\n";
    for (size_t i=0; i < blocks.size(); i++) {
        const PhspBlock &b = blocks[i];
        out << b.job << " " << b.particles << " " << b.histories << " " << b.before << " " << b.file_deleted << "\n";
    }
    out << LIST_END << "\n";
    out.close();
    if (!out || !flushToDisk(new_name)) {
        remove(new_name.c_str());
        return false;
    }
#ifdef _WIN32
    remove(name.c_str());
#endif
    return rename(new_name.c_str(), name.c_str()) == 0;
}

bool PhspList::isAbout(PhspRecords &phsp, IAEA_I64 n_histories) const {
    return particles() <= phsp.size() && histories() <= n_histories && phsp.checksum(particles()) == checksum;
}

IAEA_I64 PhspList::particles() const {
    IAEA_I64 n = 0;
    for (size_t i=0; i < blocks.size(); i++) {
        n += blocks[i].particles;
    }
    return n;
}

IAEA_I64 PhspList::histories() const {
    IAEA_I64 n = 0;
    for (size_t i=0; i < blocks.size(); i++) {
        n += blocks[i].histories;
    }
    return n;
}


// --- a combined file without a list ----------------------------------------

/* Particles at the start of a job file that are compared first. A part of a job
 * file is only recognized if it has as many: some particles can be identical,
 * e.g. those of a parallel beam. */
static const IAEA_I64 N_START = 100;

/* the start of a particle, to find candidates */
static unsigned long long recordKey(const char *record, size_t length) {
    unsigned long long key = 0;
    memcpy(&key, record, min(length, sizeof(key)));
    return key;
}

vector<PhspBlock> findJobs(const string &root, IAEA_I64 particles, IAEA_I64 histories, const vector<PhspJobFile> &files) {

    PhspRecords combined(root, particles), compared(root, particles);
    const size_t length = combined.recordLength();

    vector<string> starts(files.size());
    multimap<unsigned long long, size_t> files_by_key;
    for (size_t f=0; f < files.size(); f++) {
        PhspRecords job_file(files[f].root, files[f].particles);
        if (length > 0 && job_file.recordLength() == length) {
            starts[f] = job_file.read(0, N_START);
            files_by_key.insert(make_pair(recordKey(&starts[f][0], length), f));
        }
    }

    // the particles in the combined file that are those of a job file
    struct Match {
        size_t file;
        IAEA_I64 first, n;
    };
    vector<Match> matches;
    vector<bool> matched(files.size(), false);

    string records;
    IAEA_I64 records_first = 0; // index of the first of these
    IAEA_I64 i = 0;
    while (i < particles && !files_by_key.empty()) {

        // the next N_START particles are needed
        const IAEA_I64 n_read = (IAEA_I64)(records.size()/length);
        if (min(i + N_START, particles) > records_first + n_read) {
            records_first = i;
            records = combined.read(i, N_READ);
            if (records.size() < length) {
                break;
            }
        }
        const char *record = &records[(size_t)(i - records_first)*length];
        const size_t n_left = records.size() - (size_t)(i - records_first)*length;

        typedef multimap<unsigned long long, size_t>::const_iterator Iterator;
        const pair<Iterator, Iterator> range = files_by_key.equal_range(recordKey(record, length));
        IAEA_I64 n_found = 0;
        size_t found = 0;
        for (Iterator candidate = range.first; candidate != range.second; ++candidate) {
            const size_t f = candidate->second;
            if (starts[f].size() > n_left || memcmp(&starts[f][0], record, starts[f].size()) != 0) {
                continue;
            }
            PhspRecords job_file(files[f].root, files[f].particles);
            const IAEA_I64 n = compared.matching(i, files[f].particles, job_file);
            // if all particles are identical, each file is taken once
            if (n > n_found || (n == n_found && n > 0 && matched[found] && !matched[f])) {
                n_found = n;
                found = f;
            }
        }
        if (n_found == 0) {
            i++;
            continue;
        }

        const Match match = {found, i, n_found};
        matches.push_back(match);
        matched[found] = true;
        i += n_found;
    }

    // Job files that were combined follow each other. Otherwise the particles
    // are from another run with the same random numbers: those of job 1 are often
    // those at the start of a run that is not parallel.
    vector<PhspBlock> blocks;
    IAEA_I64 n_listed = 0; // particles before the current ones that are in a block
    IAEA_I64 other_histories = histories; // those that are not from the job files
    bool known = true, others = false;
    for (size_t m=0; m < matches.size(); m++) {
        const Match &match = matches[m];
        const IAEA_I64 end = match.first + match.n;
        const bool after_another = m > 0 && matches[m-1].first + matches[m-1].n == match.first;
        const bool before_another = end == (m + 1 < matches.size() ? matches[m+1].first : particles);
        if (!after_another && !before_another) {
            continue;
        }
        if (match.first > n_listed) {
            const IAEA_I64 n = match.first - n_listed;
            blocks.push_back(PhspBlock(0, n, 0, n));
            others = true;
        }
        const PhspJobFile &file = files[match.file];
        const bool all = match.n == file.particles;
        blocks.push_back(PhspBlock(file.job, match.n, all ? file.histories : -1, file.before));
        known = known && all;
        other_histories -= file.histories;
        n_listed = end;
    }
    // Histories without particles are from jobs that wrote none if there are
    // as many, or else from a run that is not parallel
    IAEA_I64 empty_histories = 0;
    for (size_t f=0; f < files.size(); f++) {
        empty_histories += files[f].particles == 0 ? files[f].histories : 0;
    }
    if (known && particles == n_listed && other_histories > 0 && other_histories == empty_histories) {
        for (size_t f=0; f < files.size(); f++) {
            if (files[f].particles == 0) {
                blocks.push_back(PhspBlock(files[f].job, 0, files[f].histories, files[f].before));
            }
        }
        other_histories = 0;
    }
    if (particles > n_listed || blocks.empty() || (!others && known && other_histories > 0)) {
        blocks.push_back(PhspBlock(0, particles - n_listed, 0, particles - n_listed));
    }

    // the histories of the particles between the blocks of the jobs are only
    // known together
    bool first_other = true;
    IAEA_I64 first = 0;
    for (size_t b=0; b < blocks.size(); b++) {
        blocks[b].first = first;
        first += blocks[b].particles;
        if (blocks[b].job == 0) {
            blocks[b].histories = !known || other_histories < 0 ? -1 : first_other ? other_histories : 0;
            first_other = false;
        }
    }
    return blocks;
}


// --- PhspLock --------------------------------------------------------------

static const char *WAITING = "Waiting for another run that writes to the combined phase space file ...\n";

#ifdef _WIN32

PhspLock::PhspLock(const string &file): file_name(file), handle(INVALID_HANDLE_VALUE) {
    bool waiting = false;
    int n_denied = 0;
    while (true) {
        handle = CreateFileA(file.c_str(), GENERIC_WRITE, 0, NULL, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
        const DWORD error = GetLastError();
        // access is also denied for a short time while the file is deleted
        if (handle != INVALID_HANDLE_VALUE ||
                (error != ERROR_SHARING_VIOLATION && !(error == ERROR_ACCESS_DENIED && n_denied++ < 10))) {
            return;
        }
        if (!waiting) {
            egsInformation("%s", WAITING);
            waiting = true;
        }
        Sleep(500);
    }
}

PhspLock::~PhspLock() {
    if (handle != INVALID_HANDLE_VALUE) {
        CloseHandle(handle); // deletes the file
    }
}

bool PhspLock::isLocked() const {
    return handle != INVALID_HANDLE_VALUE;
}

#else

PhspLock::PhspLock(const string &file): file_name(file), descriptor(-1) {

    while (true) {
        descriptor = open(file.c_str(), O_RDWR | O_CREAT, 0666);
        if (descriptor < 0) {
            return;
        }

        struct flock lock;
        memset(&lock, 0, sizeof(lock));
        lock.l_type = F_WRLCK;
        lock.l_whence = SEEK_SET;
        int result = fcntl(descriptor, F_SETLK, &lock);
        if (result != 0 && (errno == EACCES || errno == EAGAIN)) {
            egsInformation("%s", WAITING);
            do {
                result = fcntl(descriptor, F_SETLKW, &lock);
            } while (result != 0 && errno == EINTR);
        }
        if (result != 0) {
            close(descriptor);
            descriptor = -1;
            remove(file.c_str());
            return;
        }

        // the process that had the lock deleted this file: lock the new one
        struct stat locked, current;
        if (fstat(descriptor, &locked) == 0 && stat(file.c_str(), &current) == 0 &&
                locked.st_ino == current.st_ino && locked.st_dev == current.st_dev) {
            return;
        }
        close(descriptor);
    }
}

PhspLock::~PhspLock() {
    if (descriptor >= 0) {
        remove(file_name.c_str());
        close(descriptor);
    }
}

bool PhspLock::isLocked() const {
    return descriptor >= 0;
}

#endif


// --- replacing the combined file -------------------------------------------

bool flushToDisk(const string &path) {
#ifdef _WIN32
    const int file = _open(path.c_str(), _O_RDWR | _O_BINARY);
    if (file < 0) {
        return false;
    }
    const bool flushed = _commit(file) == 0;
    return _close(file) == 0 && flushed;
#else
    const int file = open(path.c_str(), O_RDONLY);
    if (file < 0) {
        return false;
    }
    // some file systems do not support this
    const bool flushed = fsync(file) == 0 || errno == EINVAL || errno == ENOTSUP || errno == ENOSYS;
    return close(file) == 0 && flushed;
#endif
}

string newPhspName(const string &root) {
    return root + "_combining";
}

bool finishReplacement(const string &root) {

    const string new_root = newPhspName(root);

    // An earlier version of egs_brachy deleted the combined file before it
    // renamed the new one, and wrote no list. The routines that write phase
    // spaces write the header last.
    const bool complete = PhspList().read(new_root) == PhspList::COMPLETE ||
                          (!fileExists(root + ".IAEAheader") && fileHasData(new_root + ".IAEAheader") &&
                           fileExists(new_root + ".IAEAphsp"));
    if (!complete) {
        return true;
    }

    const string extensions[] = {".IAEAphsp", ".IAEAheader", ".jobs"};
    for (int i=0; i < 3; i++) {
        const string from = new_root + extensions[i], to = root + extensions[i];
        if (!fileExists(from)) {
            continue; // done before the replacement was interrupted
        }
#ifdef _WIN32
        remove(to.c_str());
#endif
        if (rename(from.c_str(), to.c_str()) != 0) {
            egsWarning("PHSPControl::combine: failed to rename %s to %s (%s)\n", from.c_str(), to.c_str(), strerror(errno));
            return false;
        }
    }
#ifndef _WIN32
    // the new names; the files of the jobs can be deleted after this
    const size_t slash = root.find_last_of('/');
    flushToDisk(slash == string::npos ? "." : root.substr(0, slash + 1));
#endif
    return true;
}
