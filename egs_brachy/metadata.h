/*
################################################################################
#
#  egs_brachy metadata.h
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

/*! \file metadata.h
 *  \brief Metadata of the output files, written as JSON
 * */

#ifndef EB_METADATA_
#define EB_METADATA_

#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "egs_functions.h"
#include "egs_rndm.h"

class EGS_Application;

/*! \brief Builds the text of a JSON object, one member per line */
class EB_JSONObject {

public:

    /*! \brief Significant digits of calculated values. Inputs and numbers of
     * histories are written with the default of add(). */
    enum Digits {UNCERTAINTY_DIGITS = 4, RESULT_DIGITS = 6};

    EB_JSONObject(): n_members(0) {}

    /*! \brief Add a text */
    void add(const string &name, const string &value);
    void add(const string &name, const char *value) {
        add(name, string(value));
    }

    /*! \brief Add a number, with at most this number of significant digits.
     * JSON has no NaN and infinity: these are written as null */
    void add(const string &name, double value, int digits=12);
    void add(const string &name, EGS_I64 value);
    void add(const string &name, int value) {
        add(name, (EGS_I64)value);
    }

    void add(const string &name, bool value) {
        addRaw(name, value ? "true" : "false");
    }

    /*! \brief Add a value from its text: as a number if it is one, else as a text */
    void addValue(const string &name, const string &text);

    /*! \brief Add a list of numbers */
    void add(const string &name, const vector<EGS_Float> &values);

    /*! \brief Add another object */
    void add(const string &name, const EB_JSONObject &object);

    /*! \brief Add a list of objects */
    void add(const string &name, const vector<EB_JSONObject> &objects);

    /*! \brief Add an object from its JSON text, e.g. from readMetadata() */
    void addJSON(const string &name, const string &text) {
        addRaw(name, text);
    }

    /*! \brief Add a value that is not known, written as null */
    void addUnknown(const string &name) {
        addRaw(name, "null");
    }

    /*! \brief Add all the members of another object to this one */
    void merge(const EB_JSONObject &object);

    /*! \brief The text of the object */
    string str() const;

    bool empty() const {
        return n_members == 0;
    }

private:

    void addRaw(const string &name, const string &text);

    string members; ///< the text between the braces
    int n_members;

};

/*! \brief Writes a metadata file beside each output file of a run, except the
 * egsdat file, which holds the origin of its results itself.
 *
 * The format is "egs_brachy KIND metadata", and the object named KIND
 * describes the output file, e.g. "spectrum". The rest is the same for all the
 * files of a run (setSimulation()), except for the phantom. */
class EB_MetadataWriter {

public:

    explicit EB_MetadataWriter(const EGS_Application *application): app(application), enabled(true) {}

    /*! \brief Turn the metadata files on or off. When they are off, an earlier
     * metadata file is deleted when its output file is written: it does not
     * describe the new one. */
    void setEnabled(bool on) {
        enabled = on;
    }
    bool isEnabled() const {
        return enabled;
    }

    /*! \brief Set what is the same for all the output files of the run */
    void setSimulation(const EB_JSONObject &metadata) {
        simulation = metadata;
    }

    /*! \brief Write the metadata of an output file.
     *
     * \param extension what follows the output name of the run in the name of the file
     * \param kind what the file is
     * \param description the members of the object KIND, after the name of the file
     * \param phantom the metadata of the phantom, if the file is about one */
    void write(const string &extension, const string &kind, const EB_JSONObject &description,
               const EB_JSONObject &phantom = EB_JSONObject()) const;

    /*! \brief As write(), for an output file that is not in the directory of
     * the run: the metadata of the file with the name \a file, without its
     * directory, are written to \a json_file */
    void writeTo(const string &json_file, const string &kind, const string &file, const EB_JSONObject &description,
                 const EB_JSONObject &phantom = EB_JSONObject()) const;

private:

    const EGS_Application *app;
    bool enabled;
    EB_JSONObject simulation;

};

/*! \brief Read a metadata file of this kind that egs_brachy wrote. Returns an
 * empty text if there is none, or if it is not complete. */
string readMetadata(const string &json_file, const string &kind);

/*! \brief The JSON text of a member of the object that describes the file, from
 * the text that readMetadata() returns. Empty if there is no such member. */
string metadataMember(const string &metadata, const string &name);

/*! \brief Metadata on the release and the commits that egs_brachy was compiled from */
EB_JSONObject codeMetadata();

/*! \brief The input and the code that results come from.
 *
 * It is stored in the egsdat file with the results, since they can be read by
 * a run with another input or another version of the code: when parallel jobs
 * are combined, or when a run is restarted or analyzed. */
struct EB_Origin {

    string input_sha256;          ///< checksum of the input file
    string resolved_input_sha256; ///< see resolvedInputSHA256()
    string release, egs_brachy_commit, egsnrc_commit; ///< empty where not known

    /*! \brief Use the release and the commits that this egs_brachy was compiled from */
    void setCode();

    /*! \brief False for results of an older version, which did not store it */
    bool known() const {
        return !resolved_input_sha256.empty();
    }
    bool codeKnown() const {
        return !egs_brachy_commit.empty() && !egsnrc_commit.empty();
    }
    bool sameCode(const EB_Origin &o) const {
        return release == o.release && egs_brachy_commit == o.egs_brachy_commit && egsnrc_commit == o.egsnrc_commit;
    }
    bool operator==(const EB_Origin &o) const {
        return input_sha256 == o.input_sha256 && resolved_input_sha256 == o.resolved_input_sha256 && sameCode(o);
    }

    /*! \brief Write it as one line */
    void write(std::ostream &out) const;

    /*! \brief Read a line from write(). Returns false if there is none. */
    bool read(std::istream &in);

    EB_JSONObject metadata() const;
};

/*! \brief Path of the input file given on the command line, or an empty text
 * if there is none. It is found in the same way as EGS_Application does: in the
 * current directory or at the given path, else in the application directory. */
string inputFilePath(int argc, char **argv, const string &app_dir);

/*! \brief Checksum of an input with the contents of its included files, and
 * without comments and the run control block. The run control block does not
 * change what is simulated, and has to change to combine or restart a run. */
string resolvedInputSHA256(const string &file_name);

/*! \brief The settings that a random number generator prints about itself,
 * e.g. its type and initial seeds */
EB_JSONObject rngMetadata(const EGS_RandomGenerator *rndm);

/*! \brief Start recording what is written with egsInformation. It is still written. */
void startRecordingInformation();

/*! \brief Stop recording and return the recorded text */
string stopRecordingInformation();

/*! \brief The transport parameters in the table that EGSnrc prints when it
 * initializes the cross sections, i.e. the values it uses, with its defaults */
EB_JSONObject transportMetadata(const string &log);

/*! \brief The SHA-256 checksum of a text, in hexadecimal */
string sha256(const string &text);

/*! \brief The SHA-256 checksum of a file, or an empty text if it cannot be read */
string sha256File(const string &file_name);

/*! \brief The current date and time in UTC, e.g. 2026-12-16T20:43:08Z */
string currentTimeUTC();

#endif
