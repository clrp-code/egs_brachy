/*
################################################################################
#
#  egs_brachy ginfo.cpp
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

/*! \file ginfo.cpp
 *
 * \brief implementation of Geometry Info class.
 */
#include "ginfo.h"
#include <limits>
#include <algorithm>
#include <sstream>
#include <cctype>

// simple string join routine
string join(const vector<string> &v, string delim) {

    string s="";

    for (vector<string>::const_iterator p = v.begin(); p != v.end(); ++p) {
        s += *p;
        if (p != v.end() - 1) {
            s += delim;
        }
    }
    return s;
}


bool toRegionNumber(const string &text, int &ir) {
    istringstream in(text);
    in >> ir;
    return !in.fail() && in.peek() == istringstream::traits_type::eof();
}


namespace {

string trimmed(const string &s) {
    size_t b = s.find_first_not_of(" \t\r");
    if (b == string::npos) {
        return "";
    }
    return s.substr(b, s.find_last_not_of(" \t\r") - b + 1);
}

// egs++ compares input keys without spaces and case
string normalizedKey(const string &key) {
    string n;
    for (size_t i=0; i < key.size(); i++) {
        if (!isspace(static_cast<unsigned char>(key[i]))) {
            n += toupper(static_cast<unsigned char>(key[i]));
        }
    }
    return n;
}

// add the names of the egs_glib geometries in a geometry definition, at any
// depth, e.g. inside a CD geometry or as the base of an envelope
void findGlibGeometries(EGS_Input *geometry, set<string> &names) {
    ostringstream text;
    geometry->print(0, text);
    istringstream in(text.str());

    struct Block {
        bool geometry;
        bool has_name, has_library;
        string name, library;
    };
    vector<Block> open;
    string line;
    while (getline(in, line)) {
        line = trimmed(line);
        // EGS_Input prints ':START key:' and ':STOP key:'
        string upper = line;
        for (size_t i=0; i < upper.size(); i++) {
            upper[i] = toupper(static_cast<unsigned char>(upper[i]));
        }
        bool start = upper.compare(0, 7, ":START ") == 0;
        bool stop = upper.compare(0, 6, ":STOP ") == 0;
        if ((start || stop) && line[line.size()-1] == ':') {
            if (start) {
                string key = line.substr(7, line.size() - 8);
                open.push_back(Block{normalizedKey(key) == "GEOMETRY", false, false, "", ""});
            } else if (!open.empty()) {
                const Block &b = open.back();
                if (b.geometry && b.library == "egs_glib" && b.has_name && !b.name.empty()) {
                    names.insert(b.name);
                }
                open.pop_back();
            }
            continue;
        }
        size_t eq = line.find('=');
        if (open.empty() || !open.back().geometry || eq == string::npos) {
            continue;
        }
        // egs++ reads the first input with a key. It loads the library file
        // with the name as written, which succeeds for another capitalization
        // only on a file system that ignores case, and then loads the same
        // library.
        string key = normalizedKey(line.substr(0, eq));
        if (key == "NAME" && !open.back().has_name) {
            open.back().name = trimmed(line.substr(eq + 1));
            open.back().has_name = true;
        } else if (key == "LIBRARY" && !open.back().has_library) {
            string library = trimmed(line.substr(eq + 1));
            for (size_t i=0; i < library.size(); i++) {
                library[i] = tolower(static_cast<unsigned char>(library[i]));
            }
            open.back().library = library;
            open.back().has_library = true;
        }
    }
}

}


namespace {

// is the geometry with this name g, or a part of it at any depth?
bool holds(EGS_BaseGeometry *g, const string &name) {
    if (g->getName() == name) {
        return true;
    }
    set<EGS_BaseGeometry *> seen;
    for (const auto &child : g->getRegionPlacements()) {
        if (seen.insert(child.geometry).second && holds(child.geometry, name)) {
            return true;
        }
    }
    return false;
}

// A lattice lists its base geometry and its subgeometry, which it lists once
// because all copies of it have the same regions. Only the type of the
// geometry tells it from an envelope.
bool isLattice(EGS_BaseGeometry *g, const vector<EGS_BaseGeometry::RegionPlacement> &inside) {
    if (inside.size() != 2) {
        return false;
    }
    const string base = inside[0].geometry->getType();
    return g->getType().find(base + " with a lattice of ") == 0
           || g->getType().find(base + " with a hexagonal lattice of ") == 0;
}

// Are the positions of the parts of g known, see childToParent? A repeater does
// not tell where its copies are.
bool knowsPositions(EGS_BaseGeometry *g) {
    static const set<string> types = {
        "EGS_EnvelopeGeometry", "EGS_SmartEnvelope", "EGS_AEnvelope", "EGS_ASwitchedEnvelope",
        "EGS_UnionGeometry", "EGS_StackGeometry", "egs_cdgeometry"
    };
    return types.count(g->getType()) > 0;
}

// Find a geometry in g that holds the geometry with this name more than once,
// NULL if there is none. With unknown_only, look only for those that do not tell
// the positions. The places in a CD geometry are taken to be parts of the
// geometry at one position, one in each base region: see GeomInfo::positionOf
// for a copy that egs_gtransformed moves to another position in it.
EGS_BaseGeometry *findRepeater(EGS_BaseGeometry *g, const string &name, bool unknown_only) {
    const vector<EGS_BaseGeometry::RegionPlacement> inside = g->getRegionPlacements();
    const bool one_position = g->getType() == "egs_cdgeometry" || (unknown_only && knowsPositions(g));
    set<EGS_BaseGeometry *> seen, holders;
    int places = 0;
    for (const auto &child : inside) {
        if (seen.insert(child.geometry).second && holds(child.geometry, name)) {
            holders.insert(child.geometry);
        }
        places += holders.count(child.geometry);
    }
    if ((places > 1 && !one_position) || (isLattice(g, inside) && holders.count(inside[1].geometry))) {
        return g;
    }
    for (const auto &child : inside) {
        // look once in a child that a CD geometry has in several base regions
        if (holders.erase(child.geometry)) {
            EGS_BaseGeometry *repeater = findRepeater(child.geometry, name, unknown_only);
            if (repeater) {
                return repeater;
            }
        }
    }
    return NULL;
}

// egs_brachy does not sample the motion of dynamic geometries
void stopAtDynamic(EGS_BaseGeometry *g) {
    bool dynamic = false;
    g->containsDynamic(dynamic);
    if (!dynamic) {
        return;
    }
    for (const auto &child : g->getRegionPlacements()) {
        bool inside = false;
        child.geometry->containsDynamic(inside);
        if (inside) {
            return; // reported when the child is reached
        }
    }
    egsFatal("\nGeomInfo: the geometry '%s' is a dynamic geometry, or has one as a part.\n"
             "egs_brachy does not simulate motion: the geometry would not move. Place it at a\n"
             "fixed position, and run a simulation for each position.\n", g->getName().c_str());
}

}


int GeomInfo::initializeFromInput(EGS_Input *input) {

    int err = input->getInput("simulation geometry", sim_geom_name);
    if (err) {
        egsWarning("GeomInfo::initializeFromInput: missing keyword 'simulation geometry'\n");
        return 1;
    }

    input->getInput("source envelope geometry", source_envelope_name);

    err = input->getInput("phantom geometries", phantom_names);
    if (err) {
        egsWarning("GeomInfo::initializeFromInput: missing keyword 'phantom geometries'\n");
        return 1;
    }
    sort(phantom_names.begin(), phantom_names.end());

    err = input->getInput("source geometries", source_names);
    if (err) {
        egsWarning("GeomInfo::initializeFromInput: missing keyword 'source geometries'\n");
        return 1;
    }

    // keep track of the the items we're taking so we can add them back to the input
    // for the actual geometry creation routinte to use
    vector<EGS_Input *> items;

    EGS_Input *ij;
    while ((ij = input->takeInputItem("geometry")) != 0) {

        items.push_back(ij);

        string name("");
        int err = ij->getInput("name", name);
        if (err) {
            egsWarning("GeomInfo::initializeFromInput: Found geometry with no name.  All geometries must be named.\n");
            return 1;
        }

        findGlibGeometries(ij, glib_names);

        findSourceData(ij);

    }

    // now add them back to the geometry input
    for (vector<EGS_Input *>::iterator item = items.begin(); item != items.end(); item++) {
        input->addInputItem(**item);
        delete *item;
    }

    return 0;
}


// Make one entry in source_data for each source geometry, with or without a
// 'source data' block. A geometry can be defined inside another one, e.g. a
// transformed one or a CD geometry; some libraries have it in a block of its
// own, such as 'base geometry'. part_of_source says that the geometry is inside
// a source geometry that has a block: that block holds for its parts as well.
//
// The file of a source model can hold such a block beside its geometry
// definition, which lands in the geometry that loads it. What is inside the
// geometry definition is left out: the geometry that loads it takes the place
// of its simulation geometry, which can have the name of the source too.
void GeomInfo::findSourceData(EGS_Input *block, bool part_of_source) {

    string name;
    if (block->isA("geometry") && !block->getInput("name", name) &&
            find(source_names.begin(), source_names.end(), name) != source_names.end()) {
        EB_SourceData data;
        readSourceData(block, name, data);
        if (data.has_block || !part_of_source) {
            source_data.push_back(data);
        }
        part_of_source = part_of_source || data.has_block;
    }

    const vector<shared_ptr<EGS_Input> > items = block->getInputItems();
    for (size_t i=0; i < items.size(); i++) {
        if (!items[i]->isA("geometry definition")) {
            findSourceData(items[i].get(), part_of_source);
        }
    }
}


// return the index of the geometry name in the the given input vector or -1 if not found
int findGeomInVec(EGS_BaseGeometry *geom, const vector<string> &geoms) {
    for (size_t p=0; p < geoms.size(); p++) {
        if (geoms[p] == geom->getName()) {
            return p;
        }
    }

    return -1;
}


// Each placement has its own offset, even when the same geometry occurs
// more than once. The region numbers are those used by egs++ for transport.
void GeomInfo::getGeomRegs(EGS_BaseGeometry *g, long long start, int limit, const EGS_AffineTransform &to_sim) {
    const string &name = g->getName();
    int nreg = g->regions();
    // Check against the parent before indexing the global arrays. A misplaced
    // child can overlap the next geometry even when it fits in the simulation.
    if (start < 0 || nreg < 1 || start + nreg > limit) {
        egsFatal("GeomInfo::getGeomRegs: invalid region range %lld to %lld for geometry '%s' "
                 "(last allowed region %d, %d simulation regions).\n",
                 start, start + nreg - 1, name.c_str(), limit - 1, nreg_total);
    }

    GeomRegionInfo info = {g, name, g->getType(), {}, nreg,
                           static_cast<int>(start), static_cast<int>(start + nreg - 1), to_sim};
    const size_t index = ordered_geom_data.size();
    ordered_geom_data.push_back(info);
    stopAtDynamic(g);
    // The geometries of an egs_glib definition are part of the egs_glib
    // geometry, which egs_brachy numbers as one. They are noted, so that a
    // geometry placed there is not taken to be placed only where it is listed.
    if (glib_names.count(name)) {
        noteHidden(g, name);
        return;
    }
    const vector<EGS_BaseGeometry::RegionPlacement> placements = g->getRegionPlacements();
    for (size_t i=0; i < placements.size(); i++) {
        const EGS_BaseGeometry::RegionPlacement &child = placements[i];
        if (child.offset < 0) {
            egsFatal("GeomInfo: negative offset for '%s' in '%s'.\n",
                     child.geometry->getName().c_str(), name.c_str());
        }
        ordered_geom_data[index].children.push_back(child.geometry->getName());
        getGeomRegs(child.geometry, start + child.offset, info.end + 1, to_sim*childToParent(g, i));
    }
}


// note the geometries placed inside an egs_glib geometry, at any depth
void GeomInfo::noteHidden(EGS_BaseGeometry *g, const string &glib) {
    for (const auto &child : g->getRegionPlacements()) {
        stopAtDynamic(child.geometry);
        hidden_in_glib.insert(make_pair(child.geometry->getName(), glib));
        noteHidden(child.geometry, glib);
    }
}


// A transformed copy (egs_gtransformed) has the regions of the geometry it
// is a copy of, with the same volumes, but does not report the volumes.
EGS_BaseGeometry *GeomInfo::volumeGeometry(EGS_BaseGeometry *g) {
    while (isTransformedCopy(g)) {
        g = g->getRegionPlacements()[0].geometry;
    }
    return g;
}


// The type of a transformed geometry is that of the geometry it is a copy of,
// followed by a T.
bool GeomInfo::isTransformedCopy(EGS_BaseGeometry *g) {
    const string &type = g->getType();
    if (type.empty() || type[type.size()-1] != 'T') {
        return false;
    }
    vector<EGS_BaseGeometry::RegionPlacement> inside = g->getRegionPlacements();
    return inside.size() == 1 && inside[0].offset == 0
           && inside[0].geometry->regions() == g->regions()
           && inside[0].geometry->getType() + "T" == type;
}


bool GeomInfo::positionOf(EGS_BaseGeometry *g, EGS_AffineTransform &to_sim) {
    const EGS_Float tolerance = 1E-6; // cm, for points 1 cm from the origin
    const EGS_Vector points[] = {EGS_Vector(0, 0, 0), EGS_Vector(1, 0, 0), EGS_Vector(0, 1, 0), EGS_Vector(0, 0, 1)};
    bool found = false;
    for (const auto &info : ordered_geom_data) {
        if (info.geometry != g) {
            continue;
        }
        for (int i=0; i < 4 && found; i++) {
            if ((to_sim*points[i] - info.to_sim*points[i]).length() > tolerance) {
                return false;
            }
        }
        if (!found) {
            to_sim = info.to_sim;
            found = true;
        }
    }
    return true;
}


// set up all arrays required to decide which geometry/phantom a region
// is in and whether or not we are scoring dose in it.
// To do this we loop through all geometries, decide whether it is a phantom
// or not, then loop through each region in the geometry and set the local
// region number phantom index etc
void GeomInfo::setGeometryIndexes(EGS_BaseGeometry *geom) {

    nreg_total = geom->regions();
    getGeomRegs(geom, 0, nreg_total, EGS_AffineTransform());
    ngeom = ordered_geom_data.size();

    for (size_t i=0; i < phantom_names.size(); i++) {
        checkNumbered(phantom_names[i], "phantom");
    }
    checkSources();

    for (int rr = 0; rr < nreg_total; rr++) {
        global_ir_to_geom.push_back(NULL); // region number to parent geometry
        global_ir_to_phant.push_back(-1); // IF is phantom THEN phantom index else -1
        global_ir_to_source.push_back(-1); // IF is phantom THEN phantom index else -1
        global_ir_to_local_ir.push_back(-1); // global region to local region number
        global_ir_to_phant_ir.push_back(-1); // IF is phantom THEN region number in the phantom else -1
    }

    for (int gg=0; gg < ngeom; gg++) {

        const GeomRegionInfo &ginfo = ordered_geom_data[gg];
        EGS_BaseGeometry *geom = ginfo.geometry;

        int phant_idx =  findGeomInVec(geom, phantom_names);
        int source_idx =  findGeomInVec(geom, source_names);

        for (int rr = ginfo.start; rr <= ginfo.end; rr++) {
            global_ir_to_geom[rr] = geom; // region number to parent geometry
            if (global_ir_to_phant[rr] == -1 || phant_idx > -1) {
                global_ir_to_phant[rr] = phant_idx; // IF is phantom THEN phantom index else -1
            }
            if (phant_idx > -1) {
                // Not changed by the children of a composite phantom, which
                // are not phantoms themselves: their regions are regions of
                // the phantom, and are numbered as the phantom numbers them.
                global_ir_to_phant_ir[rr] = rr - ginfo.start;
            }
            if (global_ir_to_source[rr] == -1 || source_idx > -1) {
                global_ir_to_source[rr] = source_idx; // IF is source THEN source index else -1
            }
            global_ir_to_local_ir[rr] = rr - ginfo.start; // global region to local region number
        }
    }
}


GeomRegT GeomInfo::globalToLocal(int ir) {
    if (ir < 0 || ir >= nreg_total) {
        return GeomRegT(0,0);
    }
    return GeomRegT(global_ir_to_geom[ir], global_ir_to_local_ir[ir]);
}


int GeomInfo::localToGlobal(GeomRegT local) {
    checkNumbered(local.first->getName(), "requested", true);
    for (const auto &info : ordered_geom_data) {
        if (info.geometry == local.first) {
            return info.start + local.second;
        }
    }
    return -1;
}


// The documentation says to list all geometries that a source is made of. The
// base of a CD geometry and the dimensions of an N-dimensional geometry are
// parts without regions of their own: the regions are those of the geometry
// they are part of. They are accepted, as is a geometry that is not placed.
void GeomInfo::checkSources() {

    string without;
    for (size_t i=0; i < source_names.size(); i++) {
        bool has_regions = hidden_in_glib.count(source_names[i]) > 0;
        for (const auto &info : ordered_geom_data) {
            if (info.name == source_names[i]) {
                has_regions = true;
            }
        }
        if (has_regions) {
            checkNumbered(source_names[i], "source");
        }
        else {
            without += (without.empty() ? "'" : ", '") + source_names[i] + "'";
        }
    }

    if (!without.empty()) {
        egsWarning("\nGeomInfo: these source geometries have no region numbers of their own in the\n"
                   "simulation geometry '%s': %s.\n"
                   "This is expected for a part of a source, such as the base geometry of a CD\n"
                   "geometry or a dimension of an N-dimensional geometry, when the source that\n"
                   "it is part of is also listed in 'source geometries'.\n",
                   sim_geom_name.c_str(), without.c_str());
    }
}


void GeomInfo::checkNumbered(const string &name, const string &use, bool once) {

    // every place of the geometry counts, also one that is not listed: a
    // place with region numbers does not make up for one without
    map<string, string>::const_iterator hidden = hidden_in_glib.find(name);
    if (hidden != hidden_in_glib.end()) {
        egsFatal("\nGeomInfo: the region numbers of the %s geometry '%s' cannot be determined.\n"
                 "It is inside the egs_glib geometry '%s': egs_brachy does not number\n"
                 "the geometries of an egs_glib definition. Define the geometries that hold it\n"
                 "in the geometry definition of the input instead.\n",
                 use.c_str(), name.c_str(), hidden->second.c_str());
    }

    vector<string> ranges;
    for (const auto &info : ordered_geom_data) {
        if (info.name != name) {
            continue;
        }
        ostringstream range;
        range << info.start;
        if (info.end > info.start) {
            range << " to " << info.end;
        }
        ranges.push_back(range.str());
    }

    if (ranges.empty()) {
        egsFatal("\nGeomInfo: the region numbers of the %s geometry '%s' are not known.\n"
                 "It is not part of the simulation geometry '%s', or it is the base geometry\n"
                 "of a CD geometry or a dimension of an N-dimensional geometry, which have no\n"
                 "region numbers of their own.\n",
                 use.c_str(), name.c_str(), sim_geom_name.c_str());
    }

    if (once && ranges.size() > 1) {
        string all;
        for (size_t i=0; i < ranges.size(); i++) {
            all += (i == 0 ? "" : i + 1 == ranges.size() ? " and " : ", ") + ranges[i];
        }
        egsFatal("\nGeomInfo: the %s geometry '%s' is placed %d times in\n"
                 "the simulation geometry, in regions %s.\n"
                 "Its name does not say which placement is meant. Define a geometry with its\n"
                 "own name for each placement.\n",
                 use.c_str(), name.c_str(), (int)ranges.size(), all.c_str());
    }

    // the copies in a lattice have the same region numbers, once
    const string repeater = once ? repeaterOf(name) : "";
    if (!repeater.empty()) {
        egsFatal("\nGeomInfo: the %s geometry '%s' is in the lattice '%s'.\n"
                 "All copies in a lattice have the same region numbers, so that egs_brachy\n"
                 "cannot tell them apart. Define a separate geometry at one position instead.\n",
                 use.c_str(), name.c_str(), repeater.c_str());
    }
}


string GeomInfo::repeaterOf(const string &name, bool unknown_only) {
    EGS_BaseGeometry *repeater = findRepeater(ordered_geom_data[0].geometry, name, unknown_only);
    return repeater ? repeater->getName() : "";
}


void GeomInfo::printInfo() {

    egsInformation("Total number of geometries               = %d\n", ngeom);
    egsInformation("Total number of regions                  = %d\n", nreg_total);
    egsInformation("Simulation geometry                      = %s\n", sim_geom_name.c_str());
    egsInformation("Envelope containing sources              = %s\n", source_envelope_name.c_str());
    string sgnames = join(source_names, ", ");
    egsInformation("Source geometries                        = %s\n", sgnames.c_str());

    egsInformation("\nName                           | First Reg Idx |  Last Reg Idx | Nreg \n%s\n",string(80,
                   '-').c_str());
    for (int gg=0; gg < ngeom; gg++) {
        GeomRegionInfo gr = ordered_geom_data[gg];
        egsInformation("%-30s | %13d | %13d | %12d \n", gr.name.c_str(), gr.start, gr.end, gr.nreg);
    }
    egsInformation("%s\n",string(80, '-').c_str());
}
