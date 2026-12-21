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
#include <set>
#include <sstream>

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


// build up our geometry tree based from composite geometries
Node GeomInfo::build_tree(string root, vector<Node> &children) {

    for (size_t i =0; i < gmap[root].children.size(); i++) {
        string child = gmap[root].children[i];
        vector<Node> empty;
        children.push_back(build_tree(child, empty));
    }

    return Node(root, children);
}


namespace {

string trim(const string &s) {
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == string::npos) {
        return "";
    }
    size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

// keys as egs++ compares them: without spaces, in upper case
string normalizeKey(const string &key) {
    string n;
    for (size_t i=0; i < key.size(); i++) {
        if (!isspace((unsigned char)key[i])) {
            n += (char)toupper((unsigned char)key[i]);
        }
    }
    return n;
}

// values as egs++ splits them
vector<string> splitValues(const string &value) {
    string copy = value;
    replace(copy.begin(), copy.end(), ',', ' ');
    istringstream in(copy);
    vector<string> values;
    string v;
    while (in >> v) {
        values.push_back(v);
    }
    return values;
}

// read the blocks and items of an input from what EGS_Input prints for it
void parseInput(EGS_Input *input, InputItem &root) {
    ostringstream out;
    input->print(0, out);
    istringstream in(out.str());
    root.block = true;
    vector<InputItem *> open;
    open.push_back(&root);
    string line;
    while (getline(in, line)) {
        string t = trim(line);
        if (t.empty()) {
            continue;
        }
        bool start = t.compare(0, 7, ":START ") == 0;
        bool stop = t.compare(0, 6, ":STOP ") == 0;
        if ((start || stop) && t[t.size()-1] == ':') {
            if (stop) {
                if (open.size() > 1) {
                    open.pop_back();
                }
                continue;
            }
            InputItem block;
            block.key = trim(t.substr(7, t.size() - 8));
            block.nkey = normalizeKey(block.key);
            block.block = true;
            open.back()->items.push_back(block);
            open.push_back(&open.back()->items.back());
            continue;
        }
        size_t eq = t.find('=');
        InputItem item;
        item.key = trim(eq == string::npos ? t : t.substr(0, eq));
        item.nkey = normalizeKey(item.key);
        item.value = eq == string::npos ? "" : trim(t.substr(eq + 1));
        open.back()->items.push_back(item);
    }
}

// the 'new indexing style' of a CD geometry or an envelope: egs++ numbers
// the regions of the children consecutively for any nonzero value
bool usesNewIndexing(const InputItem &item) {
    string v;
    return item.getValue("new indexing style", v) && atoi(v.c_str()) != 0;
}

// return the geometries of a union input by rank: element j is the index in
// 'geometries' of the geometry of rank j, highest priority first and the
// earlier geometry first for equal priorities, as in EGS_UnionGeometry.
// Empty without priorities, or with priorities that egs++ ignores because
// they do not match the geometries in number.
vector<int> getUnionRanks(const InputItem &item) {
    vector<string> geometries = item.getValues("geometries");
    vector<string> values = item.getValues("priorities");
    vector<int> order;
    if (values.empty() || values.size() != geometries.size()) {
        return order;
    }
    vector<int> priorities;
    for (size_t i=0; i < values.size(); i++) {
        priorities.push_back(atoi(values[i].c_str()));
    }
    size_t n = priorities.size();
    vector<bool> used(n, false);
    for (size_t j=0; j < n; j++) {
        int imax = -1;
        for (size_t i=0; i < n; i++) {
            if (!used[i] && (imax < 0 || priorities[i] > priorities[imax])) {
                imax = i;
            }
        }
        order.push_back(imax);
        used[imax] = true;
    }
    return order;
}

// does EGS_UnionGeometry in this version apply the priorities of this union
// input in the wrong order? It stores geometry j of 'geometries' as its
// geometry number order[j], which is the order of rank only when the
// permutation is its own inverse.
bool unionPrioritiesMisapplied(const InputItem &item) {
    vector<int> order = getUnionRanks(item);
    for (size_t j=0; j < order.size(); j++) {
        if (order[order[j]] != (int)j) {
            return true;
        }
    }
    return false;
}

int regionsOf(const string &name) {
    EGS_BaseGeometry *g = name.empty() ? 0 : EGS_BaseGeometry::getGeometry(name);
    return g ? g->regions() : 0;
}

// the geometry in each base region of a CD geometry, as egs++ reads the
// 'set geometry' inputs: a later input replaces an earlier one, a single
// base region outside the base geometry is ignored, and a range i j is the
// base regions from i up to but not including j, limited to the base
// geometry
vector<string> cdGeometries(const InputItem &item, int nbase) {
    vector<string> in_region(nbase > 0 ? nbase : 0);
    for (size_t k=0; k < item.items.size(); k++) {
        const InputItem &set = item.items[k];
        if (set.block || set.nkey != "SETGEOMETRY") {
            continue;
        }
        vector<string> aux = splitValues(set.value);
        int istart, iend;
        string name;
        if (aux.size() == 2) {
            istart = atoi(aux[0].c_str());
            iend = istart + 1;
            name = aux[1];
            if (istart < 0 || istart > nbase - 1) {
                continue;
            }
        } else if (aux.size() == 3) {
            istart = max(atoi(aux[0].c_str()), 0);
            iend = min(atoi(aux[1].c_str()), nbase);
            name = aux[2];
        } else {
            continue;
        }
        for (int j=istart; j < iend; j++) {
            in_region[j] = name;
        }
    }
    return in_region;
}

}


const InputItem *InputItem::get(const string &key) const {
    string n = normalizeKey(key);
    for (size_t i=0; i < items.size(); i++) {
        if (items[i].nkey == n) {
            return &items[i];
        }
    }
    return 0;
}


bool InputItem::getValue(const string &key, string &v) const {
    const InputItem *item = get(key);
    if (!item || item->block) {
        return false;
    }
    v = item->value;
    return true;
}


vector<string> InputItem::getValues(const string &key) const {
    string v;
    return getValue(key, v) ? splitValues(v) : vector<string>();
}


// find the geometry blocks of a geometry definition at any depth: geometries
// can be defined inside other geometries, e.g. before a CD geometry assigns
// them to base regions, or as the geometry of a transformation. The
// definition of an egs_glib geometry is read as well.
void GeomInfo::collectBlocks(const InputItem &container, const string &glib, const string &parent) {
    for (size_t i=0; i < container.items.size(); i++) {
        const InputItem &item = container.items[i];
        if (!item.block) {
            continue;
        }
        if (item.nkey == "GEOMETRYDEFINITION" && !parent.empty() && blocks[parent].library == "egs_glib") {
            item.getValue("simulation geometry", blocks[parent].glib_sim);
            collectBlocks(item, parent, "");
            continue;
        }
        if (item.nkey != "GEOMETRY") {
            // e.g. 'base geometry' or 'inscribed geometries' of an envelope
            collectBlocks(item, glib, parent);
            continue;
        }

        GeomBlock b;
        b.item = &item;
        b.glib = glib;
        b.parent = parent;
        b.named = item.getValue("name", b.name) && !b.name.empty();
        if (!b.named) {
            ostringstream desc;
            desc << "(geometry without a name, number " << blocks.size() + 1;
            if (!parent.empty()) {
                desc << ", inside '" << parent << "'";
            }
            desc << ")";
            b.name = desc.str();
        }
        item.getValue("library", b.library);
        if (blocks.count(b.name)) {
            // egs++ stops for a repeated name
            continue;
        }
        if (!parent.empty()) {
            blocks[parent].inline_blocks.push_back(b.name);
        }
        blocks[b.name] = b;
        collectBlocks(item, glib, b.name);
    }
}


string GeomInfo::blockName(const InputItem *item) const {
    for (map<string, GeomBlock>::const_iterator b = blocks.begin(); b != blocks.end(); ++b) {
        if (b->second.item == item) {
            return b->first;
        }
    }
    return "";
}


// mark the geometries that the named one can contain: the geometries it
// names, those defined inside it that it uses, and for an egs_glib geometry
// the simulation geometry of its definition
void GeomInfo::markReachable(const string &name) {
    if (reachable.count(name) || !blocks.count(name)) {
        return;
    }
    reachable.insert(name);
    const GeomBlock &b = blocks[name];

    // every value of the block, outside the geometry blocks inside it, that
    // is the name of a geometry
    vector<const InputItem *> todo(1, b.item);
    while (!todo.empty()) {
        const InputItem *item = todo.back();
        todo.pop_back();
        for (size_t i=0; i < item->items.size(); i++) {
            const InputItem &sub = item->items[i];
            if (sub.block) {
                if (sub.nkey != "GEOMETRY" && sub.nkey != "GEOMETRYDEFINITION") {
                    todo.push_back(&sub);
                }
                continue;
            }
            if (item == b.item && sub.nkey == "NAME") {
                continue;
            }
            vector<string> values = splitValues(sub.value);
            for (size_t v=0; v < values.size(); v++) {
                if (blocks.count(values[v])) {
                    markReachable(values[v]);
                }
            }
        }
    }

    // a CD geometry only defines the geometries inside it, and uses those
    // named in 'set geometry'; the others use the geometries defined inside
    if (b.library != "egs_cdgeometry") {
        for (size_t i=0; i < b.inline_blocks.size(); i++) {
            markReachable(b.inline_blocks[i]);
        }
    }
    if (!b.glib_sim.empty()) {
        markReachable(b.glib_sim);
    }
}


// parse the input geometry definition and figures out which geometries are inscribed in others
// and then builds up a tree of nodes that can be used for figuring out the egs++ region
// numbers assigned to each geometry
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

    // read the definition without changing it: egs++ creates the geometries
    // from it next
    parseInput(input, definition);
    const InputItem *def = &definition;
    if (definition.items.size() == 1 && definition.items[0].block) {
        def = &definition.items[0];
    }
    collectBlocks(*def, "", "");
    for (map<string, GeomBlock>::iterator b = blocks.begin(); b != blocks.end(); ++b) {
        if (!b->second.named && b->second.parent.empty() && b->second.glib.empty()) {
            egsWarning("GeomInfo::initializeFromInput: Found geometry with no name.  All geometries must be named.\n");
            return 1;
        }
    }
    markReachable(sim_geom_name);

    // Stop for a geometry that egs++ in this version transports incorrectly.
    // Only the geometries that the simulation geometry can contain are
    // checked: egs++ creates the others, but no particle enters them.
    for (set<string>::iterator name = reachable.begin(); name != reachable.end(); ++name) {
        const GeomBlock &b = blocks[*name];
        if (b.library == "egs_gunion" && unionPrioritiesMisapplied(*b.item)) {
            string where = b.glib.empty() ? "" : " in the egs_glib geometry '" + b.glib + "'";
            egsFatal("\nGeomInfo: the union geometry '%s'%s\n"
                     "has 'priorities' that egs++ in this version applies in the wrong order. Where\n"
                     "its geometries overlap, particles would be transported through the wrong one.\n"
                     "List the geometries from highest to lowest priority in 'geometries' and remove\n"
                     "'priorities'.\n",
                     b.name.c_str(), where.c_str());
        }
    }

    return 0;

}


// set the children of a geometry and the first region of each, relative to
// the first region of the geometry, as egs++ numbers them. The children of an
// N-dimensional geometry are its dimensions, which cannot be numbered.
void GeomInfo::setChildren(GeomRegionInfo &gri) {

    gri.children.clear();
    gri.child_offsets.clear();
    if (!blocks.count(gri.name)) {
        return;
    }
    const GeomBlock &b = blocks[gri.name];
    const InputItem &item = *b.item;
    vector<string> &children = gri.children;
    vector<int> &offsets = gri.child_offsets;

    if (b.library == "egs_cdgeometry") {
        string base;
        item.getValue("base geometry", base);
        int nbase = regionsOf(base);
        vector<string> in_region = cdGeometries(item, nbase);
        int nmax = 0;
        for (int j=0; j < nbase; j++) {
            nmax = max(nmax, regionsOf(in_region[j]));
        }
        if (!nmax) {
            nmax = 1;
        }
        // regions are base region j times the most regions of any geometry,
        // plus the local region; with the new indexing style the regions
        // follow each other, with one region for a base region without a
        // geometry
        bool compact = usesNewIndexing(item);
        int next = 0;
        for (int j=0; j < nbase; j++) {
            int first = compact ? next : j*nmax;
            int n = regionsOf(in_region[j]);
            if (!in_region[j].empty()) {
                children.push_back(in_region[j]);
                offsets.push_back(first);
            }
            next += in_region[j].empty() ? 1 : n;
        }

    } else if (b.library == "egs_genvelope") {
        string base;
        const InputItem *base_item = item.get("base geometry");
        if (base_item && base_item->block) {
            const InputItem *inline_base = base_item->get("geometry");
            base = inline_base ? blockName(inline_base) : "";
        } else if (base_item) {
            base = base_item->value;
        }
        children.push_back(base);
        offsets.push_back(0);
        // with 'inscribe in regions' egs++ makes an EGS_FastEnvelope, whose
        // inscribed geometries egs_brachy does not number
        if (!item.get("inscribe in regions")) {
            vector<string> inscribed;
            const InputItem *in_item = item.get("inscribed geometries");
            if (in_item && in_item->block) {
                for (size_t i=0; i < in_item->items.size(); i++) {
                    if (in_item->items[i].block && in_item->items[i].nkey == "GEOMETRY") {
                        inscribed.push_back(blockName(&in_item->items[i]));
                    }
                }
            } else if (in_item) {
                // egs++ leaves out a name that is not a geometry
                vector<string> names = splitValues(in_item->value);
                for (size_t i=0; i < names.size(); i++) {
                    if (EGS_BaseGeometry::getGeometry(names[i])) {
                        inscribed.push_back(names[i]);
                    }
                }
            }
            int nbase = regionsOf(base);
            int nmax = 0;
            for (size_t j=0; j < inscribed.size(); j++) {
                nmax = max(nmax, regionsOf(inscribed[j]));
            }
            bool compact = usesNewIndexing(item);
            int next = nbase;
            for (size_t j=0; j < inscribed.size(); j++) {
                children.push_back(inscribed[j]);
                offsets.push_back(compact ? next : nbase + (int)j*nmax);
                next += regionsOf(inscribed[j]);
            }
        }

    } else if (b.library == "egs_autoenvelope") {
        string base;
        item.getValue("base geometry", base);
        children.push_back(base);
        offsets.push_back(0);
        const InputItem *in_item = item.get("inscribed geometry");
        if (in_item && in_item->block) {
            string inscribed;
            in_item->getValue("inscribed geometry name", inscribed);
            size_t ninscribed = 1;
            const InputItem *transforms = in_item->get("transformations");
            if (transforms) {
                ninscribed = 0;
                for (size_t i=0; i < transforms->items.size(); i++) {
                    if (transforms->items[i].block && transforms->items[i].nkey == "TRANSFORMATION") {
                        ninscribed++;
                    }
                }
            }
            int nbase = regionsOf(base);
            int n = regionsOf(inscribed);
            for (size_t j=0; j < ninscribed; j++) {
                children.push_back(inscribed);
                offsets.push_back(nbase + (int)j*n);
            }
        }

    } else if (b.library == "egs_ndgeometry") {
        string type;
        item.getValue("type", type);
        if (type != "EGS_XYZGeometry") {
            for (size_t i=0; i < item.items.size(); i++) {
                if (item.items[i].block && item.items[i].nkey == "GEOMETRY") {
                    children.push_back(blockName(&item.items[i]));
                    offsets.push_back(0);
                }
            }
            vector<string> dims = item.getValues("dimensions");
            for (size_t i=0; i < dims.size(); i++) {
                children.push_back(dims[i]);
                offsets.push_back(0);
            }
            if (!children.empty()) {
                // A region of the geometry is one region of each dimension:
                // the regions of a dimension are not a block of its regions.
                gri.layout_problem = "is N-dimensional: each of its regions combines one region\n"
                                     "of every dimension, so a dimension has no region numbers of its own.\n"
                                     "Use the N-dimensional geometry itself";
            }
        }

    } else if (b.library == "egs_gunion" || b.library == "egs_gstack") {
        vector<string> geometries = item.getValues("geometries");
        int nmax = 0;
        for (size_t j=0; j < geometries.size(); j++) {
            nmax = max(nmax, regionsOf(geometries[j]));
        }
        // a union numbers its geometries in the order it stores them:
        // geometry j of 'geometries' is its geometry number order[j]
        vector<int> order = b.library == "egs_gunion" ? getUnionRanks(item) : vector<int>();
        for (size_t j=0; j < geometries.size(); j++) {
            children.push_back(geometries[j]);
            offsets.push_back((order.empty() ? (int)j : order[j])*nmax);
        }

    } else if (b.library == "egs_gtransformed") {
        const InputItem *inline_geom = item.get("geometry");
        string child;
        if (inline_geom && inline_geom->block) {
            child = blockName(inline_geom);
        } else {
            item.getValue("my geometry", child);
        }
        children.push_back(child);
        offsets.push_back(0);
    }

    // the regions of a geometry that egs++ does not find by name, e.g. one
    // defined inside another without a name, cannot be numbered, nor those of
    // the geometries after it
    for (size_t i=0; i < children.size(); i++) {
        if (!EGS_BaseGeometry::getGeometry(children[i])) {
            if (gri.layout_problem.empty()) {
                gri.layout_problem = "contains a geometry that egs_brachy cannot find by name,\n"
                                     "e.g. one defined inside another geometry without a name. Give it a name";
            }
            children.erase(children.begin() + i, children.end());
            offsets.erase(offsets.begin() + i, offsets.end());
            break;
        }
    }
}


// traverse tree and set geometry start/end regions  for a given geometry
void GeomInfo::getGeomRegs(Node root, vector<GeomRegionInfo> &ordered, long long start, int limit,
                           const string &inside) {

    EGS_BaseGeometry *g = EGS_BaseGeometry::getGeometry(root.name);
    int nreg = g->regions();
    // Check against the parent before indexing the global arrays. A misplaced
    // child can overlap the next geometry even when it fits in the simulation.
    // A geometry inside one whose children cannot be numbered is not checked:
    // its start and end are not region numbers, and are not used.
    if (inside.empty() && (start < 0 || nreg < 1 || start + nreg > limit)) {
        egsFatal("GeomInfo::getGeomRegs: invalid region range %lld to %lld for geometry '%s' "
                 "(last allowed region %d, %d simulation regions).\n",
                 start, start + nreg - 1, root.name.c_str(), limit - 1, nreg_total);
    }
    gmap[root.name].name = root.name;
    gmap[root.name].type = g->getType();
    gmap[root.name].start = start;
    gmap[root.name].end = start + nreg - 1;
    gmap[root.name].nreg = nreg;
    gmap[root.name].unnumbered_inside = inside;

    ordered.push_back(gmap[root.name]);
    // a geometry inside one whose children cannot be numbered cannot be
    // numbered either
    string children_inside = inside;
    if (children_inside.empty() && !gmap[root.name].layout_problem.empty()) {
        children_inside = root.name;
    }
    long long end = start + nreg;
    for (size_t i=0; i < root.children.size(); i++) {
        getGeomRegs(root.children[i], ordered, start + gmap[root.name].child_offsets[i], end,
                    children_inside);
    }

}


// return the index of the geometry name in the the given input vector or -1 if not found
int findGeomInVec(EGS_BaseGeometry *geom, vector<string> geoms) {
    for (size_t p=0; p < geoms.size(); p++) {
        if (geoms[p] == geom->getName()) {
            return p;
        }
    }

    return -1;
}



// set up all arrays required to decide which geometry/phantom a region
// is in and whether or not we are scoring dose in it.
// To do this we loop through all geometries, decide whether it is a phantom
// or not, then loop through each region in the geometry and set the local
// region number phantom index etc
void GeomInfo::setGeometryIndexes(EGS_BaseGeometry *geom) {

    // the children of the geometries, now that egs++ has created them
    for (map<string, GeomBlock>::iterator b = blocks.begin(); b != blocks.end(); ++b) {
        gmap[b->first].name = b->first;
        setChildren(gmap[b->first]);
    }
    vector<Node> empty; // need a default empty vector
    geom_tree = new Node(build_tree(sim_geom_name, empty));

    nreg_total = geom->regions();
    getGeomRegs(*geom_tree, ordered_geom_data, 0, nreg_total);
    ngeom = ordered_geom_data.size();

    // every phantom and source must have region numbers
    for (size_t i=0; i < phantom_names.size(); i++) {
        checkNumbered(phantom_names[i], "phantom");
    }
    for (size_t i=0; i < source_names.size(); i++) {
        checkNumbered(source_names[i], "source");
    }

    for (int rr = 0; rr < nreg_total; rr++) {
        global_ir_to_geom.push_back(NULL); // region number to parent geometry
        global_ir_to_phant.push_back(-1); // IF is phantom THEN phantom index else -1
        global_ir_to_source.push_back(-1); // IF is phantom THEN phantom index else -1
        global_ir_to_local_ir.push_back(-1); // global region to local region number
        global_ir_to_phant_ir.push_back(-1); // IF is phantom THEN region number in the phantom else -1
    }

    for (int gg=0; gg < ngeom; gg++) {

        GeomRegionInfo ginfo = ordered_geom_data[gg];
        EGS_BaseGeometry *geom = EGS_BaseGeometry::getGeometry(ginfo.name);

        // the regions of a geometry that cannot be numbered stay those of the
        // enclosing geometry
        if (!ginfo.unnumbered_inside.empty()) {
            continue;
        }

        geom_to_regioninfo[geom] = ginfo;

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
    if (ir < 0) {
        return GeomRegT(0,0);
    }
    return GeomRegT(global_ir_to_geom[ir], global_ir_to_local_ir[ir]);
}


int GeomInfo::globalToLocalReg(int ir) {
    return ir >= 0 && ir < nreg_total ? global_ir_to_local_ir[ir] : -1;
}


int GeomInfo::localToGlobal(GeomRegT local) {
    map<EGS_BaseGeometry *, GeomRegionInfo>::iterator gri = geom_to_regioninfo.find(local.first);
    if (gri == geom_to_regioninfo.end()) {
        egsFatal("\nGeomInfo::localToGlobal: the region numbers of the geometry '%s' are not known.\n",
                 local.first ? local.first->getName().c_str() : "");
    }
    return gri->second.start + local.second;
}


void GeomInfo::checkNumbered(const string &name, const string &use, bool once) {

    int placements = 0;
    vector<string> ranges;
    for (int gg=0; gg < ngeom; gg++) {
        const GeomRegionInfo &gri = ordered_geom_data[gg];
        if (gri.name != name) {
            continue;
        }
        if (!gri.unnumbered_inside.empty()) {
            const string &inside = gri.unnumbered_inside;
            egsFatal("\nGeomInfo: the region numbers of the %s geometry '%s' cannot be determined.\n"
                     "It is inside the geometry '%s'.\nThat geometry %s.\n",
                     use.c_str(), name.c_str(), inside.c_str(), gmap[inside].layout_problem.c_str());
        }
        ostringstream range;
        range << gri.start;
        if (gri.end > gri.start) {
            range << " to " << gri.end;
        }
        ranges.push_back(range.str());
        placements++;
    }

    if (!placements) {
        egsFatal("\nGeomInfo: the region numbers of the %s geometry '%s' are not known.\n"
                 "It is not part of the simulation geometry '%s', or it is inside a geometry\n"
                 "whose children egs_brachy does not number, such as an egs_glib geometry.\n",
                 use.c_str(), name.c_str(), sim_geom_name.c_str());
    }

    if (once && placements > 1) {
        string all;
        for (size_t i=0; i < ranges.size(); i++) {
            all += (i == 0 ? "" : i + 1 == ranges.size() ? " and " : ", ") + ranges[i];
        }
        egsFatal("\nGeomInfo: the %s geometry '%s' is placed %d times in\n"
                 "the simulation geometry, in regions %s.\n"
                 "Its name does not say which placement is meant. Place it once, e.g. with a\n"
                 "copy (egs_gtransformed) for each other placement.\n",
                 use.c_str(), name.c_str(), placements, all.c_str());
    }
}


namespace {

// stop if the relative density or the field scaling that egs++ gives a
// region of a geometry differs from that of the region it is
void checkRegionProperties(EGS_BaseGeometry *g, int ireg, EGS_BaseGeometry *in, int local,
                           const string &name) {
    EGS_Float rho = in ? in->getRelativeRho(local) : 1, got_rho = g->getRelativeRho(ireg);
    EGS_Float b = in ? in->getBScaling(local) : 1, got_b = g->getBScaling(ireg);
    if (rho == got_rho && b == got_b) {
        return;
    }
    bool density = rho != got_rho;
    egsFatal("\nGeomInfo: the geometry '%s' uses 'new indexing style'. With this indexing\n"
             "style, egs++ in this version gives its region %d the %s %g\n"
             "of another region, instead of %g. Particles would be transported with the\n"
             "wrong %s. Remove 'new indexing style' from '%s'. This changes\n"
             "the region numbers of the geometries in it and around it: change the region\n"
             "numbers that the input gives for them as well, e.g. in volume inputs, spectrum\n"
             "scoring and volume correction files.\n",
             name.c_str(), ireg, density ? "relative density" : "magnetic field scaling",
             density ? got_rho : got_b, density ? rho : b,
             density ? "density" : "field", name.c_str());
}

}


void GeomInfo::checkProperties() {

    for (set<string>::iterator name = reachable.begin(); name != reachable.end(); ++name) {
        const GeomBlock &b = blocks[*name];
        bool cd = b.library == "egs_cdgeometry";
        bool envelope = b.library == "egs_genvelope" && !b.item->get("inscribe in regions");
        if (!(cd || envelope) || !usesNewIndexing(*b.item)) {
            continue;
        }
        // egs_glib gives its own name to the simulation geometry of its
        // definition
        bool renamed = !b.glib.empty() && blocks[b.glib].glib_sim == b.name;
        EGS_BaseGeometry *g = EGS_BaseGeometry::getGeometry(renamed ? b.glib : b.name);
        if (!g) {
            continue;
        }
        GeomRegionInfo gri;
        gri.name = b.name;
        setChildren(gri);
        if (!gri.layout_problem.empty()) {
            // the geometries inside are not all known: stop if any region
            // has a property egs++ could take from another region
            if (g->hasRhoScaling() || g->hasBScaling()) {
                egsFatal("\nGeomInfo: the geometry '%s' uses 'new indexing style' and relative\n"
                         "densities or magnetic field scaling. With this indexing style, egs++ in\n"
                         "this version can apply those of another region. Remove 'new indexing\n"
                         "style'. This changes the region numbers of the geometries in it and\n"
                         "around it: change the region numbers that the input gives for them as well.\n",
                         b.name.c_str());
            }
            continue;
        }
        if (cd) {
            string base;
            b.item->getValue("base geometry", base);
            EGS_BaseGeometry *bg = EGS_BaseGeometry::getGeometry(base);
            vector<string> in_region = cdGeometries(*b.item, bg ? bg->regions() : 0);
            int ireg = 0;
            for (size_t j=0; j < in_region.size(); j++) {
                EGS_BaseGeometry *in = in_region[j].empty() ? 0 : EGS_BaseGeometry::getGeometry(in_region[j]);
                if (!in) {
                    // a base region without a geometry is one region
                    checkRegionProperties(g, ireg++, bg, j, b.name);
                    continue;
                }
                for (int i=0; i < in->regions(); i++) {
                    checkRegionProperties(g, ireg++, in, i, b.name);
                }
            }
        } else {
            // the base regions come first, and are right
            for (size_t j=1; j < gri.children.size(); j++) {
                EGS_BaseGeometry *in = EGS_BaseGeometry::getGeometry(gri.children[j]);
                for (int i=0; i < in->regions(); i++) {
                    checkRegionProperties(g, gri.child_offsets[j] + i, in, i, b.name);
                }
            }
        }
    }
}


bool GeomInfo::isPhantom(int ir) {
    return ir >= 0 && ir < nreg_total && global_ir_to_phant[ir] >= 0;
}


bool GeomInfo::isSource(int ir) {
    return ir >= 0 && ir < nreg_total && global_ir_to_source[ir] >= 0;
}


int GeomInfo::phantomFromRegion(int ir) {
    return ir >= 0 && ir < nreg_total ? global_ir_to_phant[ir] : -1;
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
    bool unnumbered = false;
    for (int gg=0; gg < ngeom; gg++) {
        GeomRegionInfo gr = ordered_geom_data[gg];
        if (gr.unnumbered_inside.empty()) {
            egsInformation("%-30s | %13d | %13d | %12d \n", gr.name.c_str(), gr.start, gr.end, gr.nreg);
        } else {
            egsInformation("%-30s | %13s | %13s | %12d \n", gr.name.c_str(), "-", "-", gr.nreg);
            unnumbered = true;
        }
    }
    egsInformation("%s\n",string(80, '-').c_str());
    if (unnumbered) {
        egsInformation("Geometries without region numbers (-) are inside a geometry whose children\n"
                       "egs_brachy cannot number. Their regions are counted as regions of that geometry.\n");
    }
}
