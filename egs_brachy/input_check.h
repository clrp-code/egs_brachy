/*
################################################################################
#
#  egs_brachy input_check.h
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

/*! \file input_check.h
 *
 * \brief Look for inputs that nothing reads, such as misspelled ones.
 *
 * egs++ ignores an input that it does not know, so a misspelled input has no
 * effect and the run uses the default value instead. The inputs of an input
 * file are compared here with the descriptions that egs_brachy and the egs++
 * libraries provide for the editor of egs_view.
 * */
#ifndef INPUT_CHECK_H
#define INPUT_CHECK_H
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "egs_input.h"
#include "egs_input_struct.h"
#include "egs_library.h"

using std::map;
using std::set;
using std::shared_ptr;
using std::string;
using std::vector;

/*! \brief An input or input block that is not known where it was found */
struct EB_UnknownInput {
    string name;       //!< name of the input or input block
    string location;   //!< the blocks it is in, from the outermost
    bool is_block;     //!< true for an input block
    string suggestion; //!< the known name that is closest, empty if none is close
    string valid_in;   //!< the blocks that do have an input of this name, empty if none or too many

    /*! \brief the message to show to the user */
    string message() const;
};

/*! \brief Compares an input with the descriptions of the known inputs.
 *
 * Only the names are checked, not the values. A block is skipped if there is no
 * description for it, e.g. because its library does not provide one, so that
 * an input is only reported if the description of its block does not have it.
 * */
class EB_InputChecker {

public:

    /*! \param known the inputs that egs_brachy describes
     *  \param dso_dir the directory of the egs++ libraries */
    EB_InputChecker(const vector<shared_ptr<EGS_BlockInput> > &known, const string &dso_dir);

    /*! \brief Check a complete input. The input is not modified. */
    vector<EB_UnknownInput> check(const EGS_Input *input);

private:

    typedef vector<shared_ptr<EGS_BlockInput> > Blocks;

    void checkItems(const EGS_Input *parent, const Blocks &known, const string &location);

    /*! \brief Find the descriptions of a block. Returns false if a block with
     * this title does not belong in \a parent; \a found is empty if it does but
     * has no description.
     *
     * Where a block can be does not depend on what it contains: the library of
     * a geometry describes the inputs in it, not where it can be. */
    bool findBlock(const EGS_Input *block, const EGS_Input *parent, const Blocks &known, Blocks &found);

    /*! \brief Get the description from an egs++ library, null if there is none */
    shared_ptr<EGS_BlockInput> getLibraryBlock(const string &library);

    void report(const string &name, const string &location, bool is_block, const Blocks &known);

    // the libraries have to outlive the descriptions that they create
    vector<shared_ptr<EGS_Library> > libraries;
    map<string, shared_ptr<EGS_BlockInput> > library_blocks;

    string dso_dir;
    Blocks top_level;
    Blocks shape_additions; // what egs_brachy adds to all shapes
    shared_ptr<EGS_BlockInput> root;
    shared_ptr<EGS_BlockInput> shape;
    shared_ptr<EGS_BlockInput> source_data; // the source data block of a source geometry
    shared_ptr<EGS_BlockInput> tg43_data;   // the tg43 data block of a source geometry

    vector<EB_UnknownInput> unknown;
    set<string> reported;

};

#endif
