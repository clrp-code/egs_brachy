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
 *  \brief Metadata of the dose files, written as JSON
 * */

#ifndef EB_METADATA_
#define EB_METADATA_

#include <sstream>
#include <string>
#include <vector>

#include "egs_functions.h"
#include "egs_rndm.h"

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

/*! \brief Metadata on the release and the commits that egs_brachy was compiled from */
EB_JSONObject codeMetadata();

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
