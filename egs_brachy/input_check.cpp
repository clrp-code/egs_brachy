/*
################################################################################
#
#  egs_brachy input_check.cpp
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

/*! \file input_check.cpp
 * \brief implementation of the check for unknown inputs
 */
#include "input_check.h"
#include "egs_functions.h"
#include "egs_shapes.h"

#include <algorithm>
#include <cctype>

typedef shared_ptr<EGS_BlockInput> (*getInputsFunction)();

/* a suggestion is made for names that are at least this similar (0 to 1) */
static const double MIN_SIMILARITY = 0.7;

/* the blocks that a misplaced input belongs in are given if there are at most this many */
static const size_t MAX_LOCATIONS = 2;

/* names are compared like EGS_Input does: without spaces and case */
static string normalize(const string &name) {
    string result;
    for (size_t i=0; i < name.size(); i++) {
        if (!isspace((unsigned char)name[i])) {
            result += (char)tolower((unsigned char)name[i]);
        }
    }
    return result;
}

static bool same(const string &a, const string &b) {
    return normalize(a) == normalize(b);
}

static string trim(const string &s) {
    size_t first = s.find_first_not_of(" \t\r\n");
    if (first == string::npos) {
        return "";
    }
    return s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
}

/* Share of the letters of two names that they have in common, in the same
 * order (longest common subsequence). Unlike the number of edits, this also
 * finds "split brem photons" for "split bremsstrahlung photons". */
static double similarity(const string &name1, const string &name2) {
    string a = normalize(name1), b = normalize(name2);
    if (a.empty() || b.empty()) {
        return 0;
    }
    vector<int> last(b.size()+1, 0), cur(b.size()+1, 0);
    for (size_t i=0; i < a.size(); i++) {
        for (size_t j=0; j < b.size(); j++) {
            cur[j+1] = a[i] == b[j] ? last[j]+1 : std::max(last[j+1], cur[j]);
        }
        last = cur;
    }
    return 2.*last[b.size()]/(a.size() + b.size());
}

static bool hasInput(const vector<shared_ptr<EGS_BlockInput> > &known, const string &name) {
    for (size_t i=0; i < known.size(); i++) {
        vector<shared_ptr<EGS_SingleInput> > inputs = known[i]->getSingleInputs();
        for (size_t j=0; j < inputs.size(); j++) {
            if (inputs[j] && same(inputs[j]->getTag(), name)) {
                return true;
            }
        }
    }
    return false;
}

/* the blocks named title directly inside the known blocks */
static vector<shared_ptr<EGS_BlockInput> > nestedBlocks(const vector<shared_ptr<EGS_BlockInput> > &known,
        const string &title) {
    vector<shared_ptr<EGS_BlockInput> > found;
    for (size_t i=0; i < known.size(); i++) {
        vector<shared_ptr<EGS_BlockInput> > blocks = known[i]->getBlockInputs();
        for (size_t j=0; j < blocks.size(); j++) {
            if (blocks[j] && same(blocks[j]->getTitle(), title)) {
                found.push_back(blocks[j]);
            }
        }
    }
    return found;
}

/* The blocks that define another object inside of an object of these libraries,
 * instead of the name of an object that is already defined. The descriptions of
 * the libraries only have the name. Shapes are not here, since the descriptions
 * do have the shape blocks. */
static const struct {
    const char *library, *title;
} INLINE_DEFINITIONS[] = {
    {"egs_cdgeometry", "geometry"},
    {"egs_dynamic_geometry", "geometry"},
    {"egs_gtransformed", "geometry"},
    {"egs_ndgeometry", "geometry"},
    {"egs_glib", "geometry definition"},
    {"egs_angular_spread_source", "source"},
    {"egs_dynamic_source", "source"},
    {"egs_source_collection", "source"},
    {"egs_transformed_source", "source"},
};

/* These libraries read geometries that are defined inline from a block of their own */
static const struct {
    const char *library, *title;
} GEOMETRY_HOLDERS[] = {
    {"egs_genvelope", "base geometry"},
    {"egs_genvelope", "inscribed geometries"},
    {"egs_lattice", "base geometry"},
    {"egs_lattice", "subgeometry"},
    {"egs_smart_envelope", "base geometry"},
};

/* whether a block with this title holds geometries, for one library or for any */
static bool holdsGeometries(const string &title, const string *library = 0) {
    for (size_t i=0; i < sizeof(GEOMETRY_HOLDERS)/sizeof(GEOMETRY_HOLDERS[0]); i++) {
        if (same(title, GEOMETRY_HOLDERS[i].title) && (!library || same(*library, GEOMETRY_HOLDERS[i].library))) {
            return true;
        }
    }
    return false;
}

static bool isInlineDefinition(const string &title, const EGS_Input *parent) {
    string library;
    if (parent->getInput("library", library)) {
        return false;
    }
    if (holdsGeometries(title, &library)) {
        return true;
    }
    for (size_t i=0; i < sizeof(INLINE_DEFINITIONS)/sizeof(INLINE_DEFINITIONS[0]); i++) {
        if (same(library, INLINE_DEFINITIONS[i].library) && same(title, INLINE_DEFINITIONS[i].title)) {
            return true;
        }
    }
    return false;
}

/* the locations of the blocks that have an input or an input block of this name */
static void findLocations(const shared_ptr<EGS_BlockInput> &block, const string &location,
                          const string &name, bool is_block, vector<string> &locations) {

    vector<shared_ptr<EGS_BlockInput> > self(1, block);
    if (is_block ? !nestedBlocks(self, name).empty() : hasInput(self, name)) {
        locations.push_back(location);
    }
    vector<shared_ptr<EGS_BlockInput> > blocks = block->getBlockInputs();
    for (size_t i=0; i < blocks.size(); i++) {
        findLocations(blocks[i], location + " > '" + blocks[i]->getTitle() + "'", name, is_block, locations);
    }
}

string EB_UnknownInput::message() const {
    string msg = is_block ? "input block '" + name + "'" : "'" + name + "'";
    msg += location.empty() ? " outside of the known input blocks" : " in " + location;
    if (!valid_in.empty()) {
        msg += " (valid in " + valid_in + ")";
    }
    else if (!suggestion.empty()) {
        msg += " (closest known name: '" + suggestion + "')";
    }
    return msg;
}

EB_InputChecker::EB_InputChecker(const vector<shared_ptr<EGS_BlockInput> > &known, const string &dso_directory):
    dso_dir(dso_directory) {

    // a block that holds the top level blocks, so that they are found like any other
    root = make_shared<EGS_BlockInput>("");
    for (size_t i=0; i < known.size(); i++) {
        // not a block of its own: egs_brachy describes here what it adds to all shapes
        if (same(known[i]->getTitle(), "shape")) {
            shape_additions.push_back(known[i]);
            continue;
        }
        top_level.push_back(known[i]);
        root->addBlockInput(known[i]);
    }

    shape = make_shared<EGS_BlockInput>("shape");
    setShapeInputs(shape);

    source_data = make_shared<EGS_BlockInput>("source data");
    source_data->addSingleInput("nuclide", false, "The radionuclide of the source model, e.g. Ir-192.");
    source_data->addSingleInput("air kerma per history", false, "The air-kerma strength per history of the source model, in Gy cm^2.");
    source_data->addSingleInput("air kerma spectrum", false, "The spectrum file that the air kerma per history was calculated with.");

    // egs_brachy does not use these: they are kept with the model for the
    // tools that calculate its TG-43 parameters
    tg43_data = make_shared<EGS_BlockInput>("tg43 data");
    tg43_data->addSingleInput("source type", false, "The geometry function of the TG-43 formalism for the source model.", {"line", "point"});
    tg43_data->addSingleInput("active length", false, "The active length of the source model, in cm, for the line-source geometry function.");
    tg43_data->addSingleInput("source radius", false, "The outer radius of the source model, in cm.");
    tg43_data->addSingleInput("source zmin", false, "The lowest z of the source model, in cm.");
    tg43_data->addSingleInput("source zmax", false, "The highest z of the source model, in cm.");
    tg43_data->addSingleInput("orientation", false, "Whether the polar angle of the TG-43 formalism is measured from the positive or from the negative z axis.", {"positive", "negative"});
    tg43_data->addSingleInput("energy range", false, "Whether the TG-43 parameters are calculated with the set-up for low-energy or for high-energy sources.", {"low", "high"});
    tg43_data->addSingleInput("electron transport", false, "Whether the TG-43 parameters are calculated with electron transport and energy deposition scoring, as for Co-60 sources. Defaults to no.", {"yes", "no"});
    tg43_data->addSingleInput("reference angle", false, "The polar angle of the reference point, in degrees. Defaults to 90.");
    tg43_data->addSingleInput("reference radius", false, "The distance of the reference point, in cm. Defaults to 1.");
}

vector<EB_UnknownInput> EB_InputChecker::check(const EGS_Input *input) {
    unknown.clear();
    reported.clear();

    checkItems(input, Blocks(1, root), "");
    return unknown;
}

void EB_InputChecker::checkItems(const EGS_Input *parent, const Blocks &known, const string &location) {

    vector<shared_ptr<EGS_Input> > items = parent->getInputItems();

    for (size_t i=0; i < items.size(); i++) {

        const EGS_Input *item = items[i].get();
        string name = trim(item->name());

        if (item->getInputItems().empty()) {
            // an input, or a block without anything in it
            if (!hasInput(known, name)) {
                string value;
                bool empty = item->getInput(item->name(), value) != 0;
                Blocks found;
                if (!empty || !findBlock(item, parent, known, found)) {
                    report(name, location, false, known);
                }
            }
            continue;
        }

        // only egs_view reads this block, but files that are included in a
        // geometry can have it, to look at the file by itself
        if (same(name, "view control")) {
            continue;
        }

        Blocks found;
        if (!findBlock(item, parent, known, found)) {
            report(name, location, true, known);
            continue;
        }
        if (found.empty()) {
            continue;
        }

        string label = "'" + name + "'", item_name;
        if (!item->getInput("name", item_name)) {
            label += " (" + item_name + ")";
        }
        checkItems(item, found, location.empty() ? label : location + " > " + label);
    }
}

bool EB_InputChecker::findBlock(const EGS_Input *block, const EGS_Input *parent, const Blocks &known, Blocks &found) {

    string title = trim(block->name());
    found = nestedBlocks(known, title);

    // the medium of a material is the title of its block
    if (found.empty()) {
        found = nestedBlocks(known, "myMediumName");
        if (!found.empty()) {
            return true;
        }
    }

    // the data of a source model, see absolute_dose.h: directly in the block
    // of any geometry, which is where an included .geom file ends up
    if (found.empty() && same(title, "source data") && same(trim(parent->name()), "geometry")) {
        found.push_back(source_data);
        return true;
    }
    if (found.empty() && same(title, "tg43 data") && same(trim(parent->name()), "geometry")) {
        found.push_back(tg43_data);
        return true;
    }

    // does the block belong here?
    if (found.empty() && !isInlineDefinition(title, parent)) {
        return false;
    }

    // it does: find the description of what is in it
    if (found.empty() && holdsGeometries(title)) {
        found.push_back(make_shared<EGS_BlockInput>(title));
        found[0]->addBlockInput("geometry");
        return true;
    }
    if (same(title, "geometry definition")) {
        if (found.empty()) {
            found = nestedBlocks(Blocks(1, root), title);
        }
        return true;
    }

    bool is_shape = title.size() >= 5 && same(title.substr(title.size()-5), "shape");
    if (!is_shape && !same(title, "geometry") && !same(title, "source") && !same(title, "ausgab object")) {
        return true;
    }

    string library;
    if (!block->getInput("library", library)) {
        shared_ptr<EGS_BlockInput> library_block = getLibraryBlock(library);
        if (!library_block) {
            found.clear();
            return true;
        }
        found.push_back(library_block);
    }
    else if (is_shape) {
        found.push_back(shape);
    }

    if (is_shape) {
        found.insert(found.end(), shape_additions.begin(), shape_additions.end());
    }
    return true;
}

shared_ptr<EGS_BlockInput> EB_InputChecker::getLibraryBlock(const string &library) {

    map<string, shared_ptr<EGS_BlockInput> >::iterator it = library_blocks.find(library);
    if (it != library_blocks.end()) {
        return it->second;
    }

    shared_ptr<EGS_BlockInput> block;
    shared_ptr<EGS_Library> lib = make_shared<EGS_Library>(library.c_str(), dso_dir.c_str());
    if (lib->load()) {
        lib->setUnload(false); // the run needs it as well
        getInputsFunction getInputs = (getInputsFunction)lib->resolve("getInputs");
        if (getInputs) {
            block = getInputs();
        }
        libraries.push_back(lib);
    }
    library_blocks[library] = block;
    return block;
}

void EB_InputChecker::report(const string &name, const string &location, bool is_block, const Blocks &known) {

    if (!reported.insert(location + "\n" + normalize(name)).second) {
        return;
    }

    EB_UnknownInput u;
    u.name = name;
    u.location = location;
    u.is_block = is_block;

    // the right name in the wrong block: names like "type" are in too many blocks to say
    vector<string> locations;
    for (size_t i=0; i < top_level.size(); i++) {
        if (same(top_level[i]->getTitle(), "transport parameter")) {
            continue; // older name of MC transport parameter
        }
        findLocations(top_level[i], "'" + top_level[i]->getTitle() + "'", name, is_block, locations);
    }
    std::sort(locations.begin(), locations.end());
    locations.erase(std::unique(locations.begin(), locations.end()), locations.end());
    if (!locations.empty() && locations.size() <= MAX_LOCATIONS) {
        for (size_t i=0; i < locations.size(); i++) {
            u.valid_in += (i ? " and " : "") + locations[i];
        }
    }

    double best = MIN_SIMILARITY;
    for (size_t i=0; i < known.size(); i++) {
        vector<string> names;
        if (is_block) {
            vector<shared_ptr<EGS_BlockInput> > blocks = known[i]->getBlockInputs();
            for (size_t j=0; j < blocks.size(); j++) {
                names.push_back(blocks[j]->getTitle());
            }
        }
        else {
            vector<shared_ptr<EGS_SingleInput> > inputs = known[i]->getSingleInputs();
            for (size_t j=0; j < inputs.size(); j++) {
                if (inputs[j]) {
                    names.push_back(inputs[j]->getTag());
                }
            }
        }
        for (size_t j=0; j < names.size(); j++) {
            double s = similarity(name, names[j]);
            if (s >= best && names[j] != "myMediumName") {
                best = s;
                u.suggestion = names[j];
            }
        }
    }
    unknown.push_back(u);
}
