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

// A library name in lower case. egs++ loads the library file with the name as
// written, which succeeds for another capitalization only on a file system
// that ignores case, and then loads the same library.
string libraryName(const string &library) {
    string n = trim(library);
    for (size_t i=0; i < n.size(); i++) {
        n[i] = (char)tolower((unsigned char)n[i]);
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

// the integers of a value as EGS_Input::getInput reads a list of them: it
// stops at the first token that is not an integer, and keeps a leading
// integer part of that token
vector<int> integerValues(const string &value) {
    vector<int> values;
    istringstream in(value);
    while (true) {
        int tmp;
        in >> tmp;
        if (!in.fail()) {
            values.push_back(tmp);
        }
        if (in.eof() || !in.good()) {
            break;
        }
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
    if (!item.getValue("new indexing style", v)) {
        return false;
    }
    vector<int> values = integerValues(v);
    return !values.empty() && values[0] != 0;
}

// the first geometry block directly inside a block
const InputItem *firstGeometryBlock(const InputItem &item) {
    for (size_t i=0; i < item.items.size(); i++) {
        if (item.items[i].block && item.items[i].nkey == "GEOMETRY") {
            return &item.items[i];
        }
    }
    return 0;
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


// the geometry that has the name when egs++ creates the geometry being
// defined, or -1
int GeomInfo::lookup(const string &name) const {
    map<string, int>::const_iterator it = names.find(name);
    return it == names.end() ? -1 : it->second;
}


// Follow what egs++ does with the geometry blocks directly inside a geometry
// definition, in input order, and return the geometry that its 'simulation
// geometry' names, or -1.
int GeomInfo::defineGeometries(const InputItem &definition, const string &glib) {
    for (size_t i=0; i < definition.items.size(); i++) {
        if (definition.items[i].block && definition.items[i].nkey == "GEOMETRY") {
            defineGeometry(definition.items[i], glib);
        }
    }
    string sim;
    if (!definition.getValue("simulation geometry", sim)) {
        return -1;
    }
    return lookup(sim);
}


// Follow what egs++ does with one geometry block: the geometries it creates
// from the blocks inside, the geometries it finds by name at that point, the
// name it registers and the replicas it makes. Return the geometry, or -1.
int GeomInfo::defineGeometry(const InputItem &item, const string &glib) {

    string library;
    item.getValue("library", library);
    library = libraryName(library);
    string name;
    bool named = item.getValue("name", name) && !name.empty();

    if (library == "egs_glib") {
        string type;
        bool egsphant = item.getValue("type", type) && normalizeKey(type) == "EGSPHANT";
        if (!egsphant) {
            // The geometry is the simulation geometry of the definition,
            // which egs_glib gives the name of its own block. The name it
            // had no longer finds it.
            const InputItem *definition = item.get("geometry definition");
            if (!definition || !definition->block) {
                return -1;
            }
            int id = defineGeometries(*definition, named ? name : "(egs_glib geometry without a name)");
            if (id < 0) {
                return -1;
            }
            map<string, int>::iterator old = names.find(objects[id].name);
            if (old != names.end() && old->second == id) {
                names.erase(old);
            }
            objects[id].named = named;
            objects[id].name = named ? name : "(egs_glib geometry without a name)";
            objects[id].glib = objects[id].name;
            if (named) {
                names[name] = id;
            }
            defineReplicas(item, id);
            return id;
        }
    }

    GeomObject o;
    o.item = &item;
    o.library = library;
    o.in_glib = glib;

    if (library == "egs_cdgeometry") {
        // the geometries defined inside are created first; only those of the
        // 'set geometry' inputs are used
        for (size_t i=0; i < item.items.size(); i++) {
            if (item.items[i].block && item.items[i].nkey == "GEOMETRY") {
                defineGeometry(item.items[i], glib);
            }
        }
        string base;
        item.getValue("base geometry", base);
        o.base = lookup(base);
        for (size_t i=0; i < item.items.size(); i++) {
            const InputItem &set = item.items[i];
            if (set.block || set.nkey != "SETGEOMETRY") {
                continue;
            }
            // read as egs++ reads them: a base region or a range of base
            // regions, then the rest of the token as the start of the name
            vector<string> aux = splitValues(set.value);
            if (aux.size() != 2 && aux.size() != 3) {
                continue;
            }
            string joined;
            for (size_t k=0; k < aux.size(); k++) {
                joined += aux[k] + ' ';
            }
            istringstream in(joined);
            CDAssignment a;
            a.range = aux.size() == 3;
            string child;
            if (a.range) {
                in >> a.istart >> a.iend >> child;
            }
            else {
                in >> a.istart >> child;
            }
            if (in.fail() || !in.good()) {
                continue;
            }
            a.geom = lookup(child);
            o.cd_assignments.push_back(a);
        }

    }
    else if (library == "egs_gtransformed") {
        const InputItem *inside = firstGeometryBlock(item);
        if (inside) {
            o.refs.push_back(defineGeometry(*inside, glib));
        }
        else {
            // one name, which can contain spaces
            string child;
            item.getValue("my geometry", child);
            o.refs.push_back(lookup(child));
        }

    }
    else if (library == "egs_genvelope") {
        const InputItem *base = item.get("base geometry");
        if (base && base->block) {
            const InputItem *inside = firstGeometryBlock(*base);
            o.base = inside ? defineGeometry(*inside, glib) : -1;
        }
        else if (base) {
            o.base = lookup(base->value);
        }
        // with 'inscribe in regions' egs++ makes an EGS_FastEnvelope, whose
        // inscribed geometries egs_brachy does not number
        for (size_t i=0; i < item.items.size(); i++) {
            if (!item.items[i].block && item.items[i].nkey == "INSCRIBEINREGIONS") {
                o.fast_envelope = true;
                vector<string> values = splitValues(item.items[i].value);
                if (!values.empty() && lookup(values[0]) >= 0) {
                    o.refs.push_back(lookup(values[0]));
                }
            }
        }
        const InputItem *inscribed = item.get("inscribed geometries");
        if (inscribed && inscribed->block) {
            for (size_t i=0; i < inscribed->items.size(); i++) {
                if (inscribed->items[i].block && inscribed->items[i].nkey == "GEOMETRY") {
                    o.refs.push_back(defineGeometry(inscribed->items[i], glib));
                }
            }
        }
        else if (inscribed) {
            // egs++ leaves out a name that is not a geometry
            vector<string> values = splitValues(inscribed->value);
            for (size_t i=0; i < values.size(); i++) {
                if (lookup(values[i]) >= 0) {
                    o.refs.push_back(lookup(values[i]));
                }
            }
        }

    }
    else if (library == "egs_autoenvelope") {
        string base;
        item.getValue("base geometry", base);
        o.base = lookup(base);
        const InputItem *inscribed = item.get("inscribed geometry");
        if (inscribed && inscribed->block) {
            string child;
            inscribed->getValue("inscribed geometry name", child);
            size_t ncopies = 1;
            const InputItem *transforms = inscribed->get("transformations");
            if (transforms) {
                ncopies = 0;
                for (size_t i=0; i < transforms->items.size(); i++) {
                    // egs++ also makes a copy for an empty transformation
                    // block, which its printout shows as an input without a value
                    if (transforms->items[i].nkey == "TRANSFORMATION") {
                        ncopies++;
                    }
                }
                if (ncopies == 0) {
                    // egs++ places one copy, not moved, when the list of
                    // transformations is empty
                    ncopies = 1;
                }
            }
            for (size_t j=0; j < ncopies; j++) {
                o.refs.push_back(lookup(child));
            }
        }

    }
    else if (library == "egs_gunion" || library == "egs_gstack") {
        // egs++ leaves out a name that is not a geometry, before it compares
        // the number of priorities with the number of geometries
        vector<string> values = item.getValues("geometries");
        for (size_t i=0; i < values.size(); i++) {
            if (lookup(values[i]) >= 0) {
                o.refs.push_back(lookup(values[i]));
            }
        }
        string priorities;
        if (library == "egs_gunion" && item.getValue("priorities", priorities)) {
            o.priorities = integerValues(priorities);
            if (o.priorities.size() != o.refs.size()) {
                o.priorities.clear();
            }
        }

    }
    else {
        string type;
        item.getValue("type", type);
        string ntype = normalizeKey(type);
        if (library == "egs_ndgeometry" && ntype == "EGS_XYZGEOMETRY") {
            // has no geometries inside
        }
        else if (library == "egs_ndgeometry" && ntype != "EGS_XYZREPEATER") {
            // the dimensions: the geometries defined inside, then those named
            for (size_t i=0; i < item.items.size(); i++) {
                if (item.items[i].block && item.items[i].nkey == "GEOMETRY") {
                    o.refs.push_back(defineGeometry(item.items[i], glib));
                }
            }
            vector<string> values = item.getValues("dimensions");
            for (size_t i=0; i < values.size(); i++) {
                o.refs.push_back(lookup(values[i]));
            }
            o.nd = !o.refs.empty();
        }
        else {
            // Any other kind of geometry: the geometries defined inside it at
            // any depth, and those named by an input whose key says it is a
            // geometry, e.g. 'my geometry' or 'inscribe geometry'.
            o.other = true;
            vector<const InputItem *> todo(1, &item);
            while (!todo.empty()) {
                const InputItem *block = todo.back();
                todo.pop_back();
                for (size_t i=0; i < block->items.size(); i++) {
                    const InputItem &sub = block->items[i];
                    if (sub.block && sub.nkey == "GEOMETRY") {
                        o.refs.push_back(defineGeometry(sub, glib));
                    }
                    else if (sub.block) {
                        todo.push_back(&sub);
                    }
                    else if (sub.nkey.find("GEOMETR") != string::npos) {
                        if (lookup(sub.value) >= 0) {
                            o.refs.push_back(lookup(sub.value));
                            continue;
                        }
                        vector<string> values = splitValues(sub.value);
                        for (size_t v=0; v < values.size(); v++) {
                            if (lookup(values[v]) >= 0) {
                                o.refs.push_back(lookup(values[v]));
                            }
                        }
                    }
                }
            }
        }
    }

    int id = (int)objects.size();
    o.named = named;
    if (named) {
        o.name = name;
        o.defined_name = name;
        // egs++ stops for two geometries with the same name
        if (!names.count(name)) {
            names[name] = id;
        }
    }
    else {
        ostringstream desc;
        desc << "(geometry without a name, number " << id + 1 << ")";
        o.name = desc.str();
        o.defined_name = o.name;
    }
    objects.push_back(o);
    defineReplicas(item, id);
    return id;
}


// The copies egs++ makes for the 'replica' inputs of a geometry block: copy
// number c of replica input number r is a transformed geometry with the name
// <name>_rep<r>_<c>. egs++ leaves out a replica input it cannot use, so look
// for the copies it made.
void GeomInfo::defineReplicas(const InputItem &item, int id) {
    if (!item.get("replica") || !objects[id].named) {
        return;
    }
    string name = objects[id].name;
    for (int irep=1; ; irep++) {
        int icopy = 1;
        for (; ; icopy++) {
            ostringstream copy;
            copy << name << "_rep" << irep << "_" << icopy;
            if (names.count(copy.str()) || !EGS_BaseGeometry::getGeometry(copy.str())) {
                break;
            }
            GeomObject o;
            o.library = "egs_gtransformed";
            o.name = copy.str();
            o.defined_name = o.name;
            o.named = true;
            o.in_glib = objects[id].in_glib;
            o.refs.push_back(id);
            names[o.name] = (int)objects.size();
            objects.push_back(o);
        }
        if (icopy == 1) {
            break;
        }
    }
}


int GeomInfo::regionsOf(int id) const {
    return id >= 0 && objects[id].g ? objects[id].g->regions() : 0;
}


// the geometry in each base region of a CD geometry, as egs++ applies the
// 'set geometry' inputs: a later input replaces an earlier one, a single
// base region outside the base geometry is ignored, and a range i j is the
// base regions from i up to but not including j, limited to the base
// geometry
vector<int> GeomInfo::cdGeometries(const GeomObject &o) const {
    int nbase = regionsOf(o.base);
    vector<int> in_region(nbase > 0 ? nbase : 0, -1);
    for (size_t k=0; k < o.cd_assignments.size(); k++) {
        const CDAssignment &a = o.cd_assignments[k];
        int istart = a.istart, iend = a.iend;
        if (!a.range) {
            if (istart < 0 || istart > nbase - 1) {
                continue;
            }
            iend = istart + 1;
        }
        else {
            istart = max(istart, 0);
            iend = min(iend, nbase);
        }
        for (int j=istart; j < iend; j++) {
            in_region[j] = a.geom;
        }
    }
    return in_region;
}


// the geometries of a union by rank: element j is the index in the list of
// its geometries of the one of rank j, highest priority first and the earlier
// geometry first for equal priorities, as in EGS_UnionGeometry. Empty
// without priorities, or with priorities that egs++ ignores because they do
// not match the geometries in number.
vector<int> GeomInfo::unionRanks(const GeomObject &o) const {
    vector<int> order;
    size_t n = o.priorities.size();
    vector<bool> used(n, false);
    for (size_t j=0; j < n; j++) {
        int imax = -1;
        for (size_t i=0; i < n; i++) {
            if (!used[i] && (imax < 0 || o.priorities[i] > o.priorities[imax])) {
                imax = i;
            }
        }
        order.push_back(imax);
        used[imax] = true;
    }
    return order;
}


// does EGS_UnionGeometry in this version apply the priorities of this union
// in the wrong order? It stores geometry j of 'geometries' as its geometry
// number order[j], which is the order of rank only when the permutation is
// its own inverse.
bool GeomInfo::unionPrioritiesMisapplied(const GeomObject &o) const {
    vector<int> order = unionRanks(o);
    for (size_t j=0; j < order.size(); j++) {
        if (order[order[j]] != (int)j) {
            return true;
        }
    }
    return false;
}


// Set the geometries a geometry holds: those whose regions are a block of
// its own regions, with the first region of each relative to its own first
// region, as egs++ numbers them; those whose regions cannot be numbered, with
// the reason; and those it uses without giving them regions.
void GeomInfo::setChildren(GeomObject &o) {

    o.children.clear();
    o.offsets.clear();
    o.unnumbered.clear();
    o.uses.clear();
    o.layout_problem = "";

    vector<int> children, offsets;

    if (o.library == "egs_cdgeometry" && o.item) {
        // the base geometry says which base region a particle is in; its
        // regions are not regions of the CD geometry
        if (o.base >= 0) {
            o.uses.push_back(o.base);
        }
        vector<int> in_region = cdGeometries(o);
        int nbase = (int)in_region.size();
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
        bool compact = usesNewIndexing(*o.item);
        int next = 0;
        for (int j=0; j < nbase; j++) {
            if (in_region[j] >= 0) {
                children.push_back(in_region[j]);
                offsets.push_back(compact ? next : j*nmax);
            }
            next += in_region[j] < 0 ? 1 : regionsOf(in_region[j]);
        }

    }
    else if (o.library == "egs_genvelope" && o.item) {
        // the base geometry has the first regions
        children.push_back(o.base);
        offsets.push_back(0);
        if (o.fast_envelope) {
            o.unnumbered = o.refs;
            o.layout_problem = "has 'inscribe in regions' inputs, for which egs++ makes a fast\n"
                               "envelope: egs_brachy does not number the geometries inscribed in one";
        }
        else {
            int nbase = regionsOf(o.base);
            int nmax = 0;
            for (size_t j=0; j < o.refs.size(); j++) {
                nmax = max(nmax, regionsOf(o.refs[j]));
            }
            bool compact = usesNewIndexing(*o.item);
            int next = nbase;
            for (size_t j=0; j < o.refs.size(); j++) {
                children.push_back(o.refs[j]);
                offsets.push_back(compact ? next : nbase + (int)j*nmax);
                next += regionsOf(o.refs[j]);
            }
        }

    }
    else if (o.library == "egs_autoenvelope" && o.item) {
        children.push_back(o.base);
        offsets.push_back(0);
        int nbase = regionsOf(o.base);
        for (size_t j=0; j < o.refs.size(); j++) {
            children.push_back(o.refs[j]);
            offsets.push_back(nbase + (int)j*regionsOf(o.refs[j]));
        }

    }
    else if (o.library == "egs_gunion" || o.library == "egs_gstack") {
        int nmax = 0;
        for (size_t j=0; j < o.refs.size(); j++) {
            nmax = max(nmax, regionsOf(o.refs[j]));
        }
        // a union numbers its geometries in the order it stores them:
        // geometry j of 'geometries' is its geometry number order[j]
        vector<int> order = unionRanks(o);
        for (size_t j=0; j < o.refs.size(); j++) {
            children.push_back(o.refs[j]);
            offsets.push_back((order.empty() ? (int)j : order[j])*nmax);
        }

    }
    else if (o.library == "egs_gtransformed") {
        children = o.refs;
        offsets.assign(children.size(), 0);

    }
    else if (o.nd) {
        // A region of the geometry is one region of each dimension: the
        // regions of a dimension are not a block of its regions.
        o.unnumbered = o.refs;
        o.layout_problem = "is N-dimensional: each of its regions combines one region\n"
                           "of every dimension, so a dimension has no region numbers of its own.\n"
                           "Use the N-dimensional geometry itself";

    }
    else if (!o.refs.empty()) {
        o.unnumbered = o.refs;
        o.layout_problem = "is of a kind (library " + o.library + ") in which egs_brachy does\n"
                           "not number the geometries";
    }

    // The regions of a geometry that egs_brachy cannot identify, e.g. one
    // defined inside another without a name, cannot be numbered, nor those of
    // the other geometries: their first regions can depend on its regions.
    bool unknown = false;
    for (size_t i=0; i < children.size(); i++) {
        if (children[i] < 0 || !objects[children[i]].g) {
            unknown = true;
        }
    }
    if (unknown) {
        for (size_t i=0; i < children.size(); i++) {
            o.unnumbered.push_back(children[i]);
        }
        o.layout_problem = "contains a geometry that egs_brachy cannot find by name,\n"
                           "e.g. one defined inside another geometry without a name. Give it a name";
    }
    else {
        o.children = children;
        o.offsets = offsets;
    }
    // leave out what could not be identified at all
    vector<int> known;
    for (size_t i=0; i < o.unnumbered.size(); i++) {
        if (o.unnumbered[i] >= 0) {
            known.push_back(o.unnumbered[i]);
        }
    }
    o.unnumbered = known;
}


// mark the geometries that the given one holds or uses, at any depth
void GeomInfo::markReachable(int id) {
    if (id < 0 || reachable.count(id)) {
        return;
    }
    reachable.insert(id);
    const GeomObject &o = objects[id];
    for (size_t i=0; i < o.children.size(); i++) {
        markReachable(o.children[i]);
    }
    for (size_t i=0; i < o.unnumbered.size(); i++) {
        markReachable(o.unnumbered[i]);
    }
    for (size_t i=0; i < o.uses.size(); i++) {
        markReachable(o.uses[i]);
    }
}


// read the geometry definition and the names of the phantom and source
// geometries. The geometries are numbered once egs++ has created them.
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
    for (size_t i=0; i < def->items.size(); i++) {
        const InputItem &item = def->items[i];
        string name;
        if (item.block && item.nkey == "GEOMETRY" && !(item.getValue("name", name) && !name.empty())) {
            egsWarning("GeomInfo::initializeFromInput: Found geometry with no name.  All geometries must be named.\n");
            return 1;
        }
    }

    return 0;

}


// record where a geometry is in the simulation geometry, and the geometries
// it holds
void GeomInfo::getGeomRegs(int id, long long start, int limit, const string &inside, bool hidden) {

    const GeomObject &o = objects[id];
    int nreg = regionsOf(id);
    // Check against the parent before indexing the global arrays. A misplaced
    // child can overlap the next geometry even when it fits in the simulation.
    // A geometry inside one whose children cannot be numbered is not checked:
    // its start and end are not region numbers, and are not used.
    if (inside.empty() && (start < 0 || nreg < 1 || start + nreg > limit)) {
        egsFatal("GeomInfo::getGeomRegs: invalid region range %lld to %lld for geometry '%s' "
                 "(last allowed region %d, %d simulation regions).\n",
                 start, start + nreg - 1, o.name.c_str(), limit - 1, nreg_total);
    }

    GeomRegionInfo gri;
    gri.name = o.name;
    gri.type = o.g ? o.g->getType() : "";
    gri.start = start;
    gri.end = start + nreg - 1;
    gri.nreg = nreg;
    gri.unnumbered_inside = inside;
    gri.hidden = hidden;
    gri.layout_problem = o.layout_problem;
    if (o.glib.empty()) {
        for (size_t i=0; i < o.children.size(); i++) {
            gri.children.push_back(objects[o.children[i]].name);
        }
        for (size_t i=0; i < o.unnumbered.size(); i++) {
            gri.children.push_back(objects[o.unnumbered[i]].name);
        }
        gri.child_offsets = o.offsets;
    }
    if (o.named) {
        placements[o.name].push_back(gri);
    }
    if (!hidden && o.g) {
        ordered_geom_data.push_back(gri);
    }

    // The geometries of an egs_glib definition are not numbered, and are not
    // listed. A geometry inside one whose children cannot be numbered cannot
    // be numbered either.
    string children_inside = inside;
    bool children_hidden = hidden;
    if (children_inside.empty() && !o.glib.empty()) {
        children_inside = o.name;
        children_hidden = true;
    }
    long long end = start + nreg;
    for (size_t i=0; i < o.children.size(); i++) {
        getGeomRegs(o.children[i], start + o.offsets[i], end, children_inside, children_hidden);
    }
    if (children_inside.empty()) {
        children_inside = o.name;
    }
    for (size_t i=0; i < o.unnumbered.size(); i++) {
        getGeomRegs(o.unnumbered[i], start, end, children_inside, children_hidden);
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

    // the geometries egs++ created from the definition, and what each holds
    const InputItem *def = &definition;
    if (definition.items.size() == 1 && definition.items[0].block) {
        def = &definition.items[0];
    }
    int sim = defineGeometries(*def, "");
    for (size_t i=0; i < objects.size(); i++) {
        objects[i].g = objects[i].named ? EGS_BaseGeometry::getGeometry(objects[i].name) : 0;
    }
    if (sim < 0 || objects[sim].g != geom) {
        egsFatal("\nGeomInfo: could not find the definition of the simulation geometry '%s'.\n",
                 sim_geom_name.c_str());
    }
    for (size_t i=0; i < objects.size(); i++) {
        setChildren(objects[i]);
    }
    markReachable(sim);

    // Stop for a geometry that egs++ in this version transports incorrectly.
    // Only the geometries that the simulation geometry holds or uses are
    // checked: egs++ creates the others, but no particle enters them.
    for (set<int>::iterator id = reachable.begin(); id != reachable.end(); ++id) {
        const GeomObject &o = objects[*id];
        if (o.library == "egs_gunion" && unionPrioritiesMisapplied(o)) {
            string where = o.in_glib.empty() ? "" : " in the egs_glib geometry '" + o.in_glib + "'";
            egsFatal("\nGeomInfo: the union geometry '%s'%s\n"
                     "has 'priorities' that egs++ in this version applies in the wrong order. Where\n"
                     "its geometries overlap, particles would be transported through the wrong one.\n"
                     "List the geometries from highest to lowest priority in 'geometries' and remove\n"
                     "'priorities'.\n",
                     o.defined_name.c_str(), where.c_str());
        }
    }

    nreg_total = geom->regions();
    getGeomRegs(sim, 0, nreg_total, "", false);
    ngeom = ordered_geom_data.size();

    // every phantom and source must have region numbers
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


EGS_BaseGeometry *GeomInfo::volumeGeometry(const string &name) {
    for (size_t i=0; i < objects.size(); i++) {
        if (!objects[i].named || objects[i].name != name) {
            continue;
        }
        int id = (int)i;
        while (objects[id].library == "egs_gtransformed" && objects[id].refs.size() == 1 && objects[id].refs[0] >= 0) {
            id = objects[id].refs[0];
        }
        return objects[id].g;
    }
    return 0;
}


// The documentation says to list all geometries that a source is made of. The
// base of a CD geometry and the dimensions of an N-dimensional geometry are
// parts without regions of their own: the regions are those of the geometry
// they are part of. They are accepted, as is a geometry that is not placed.
void GeomInfo::checkSources() {

    string without;
    for (size_t i=0; i < source_names.size(); i++) {
        // a place that is a dimension of an N-dimensional geometry does not count
        bool has_regions = false;
        map<string, vector<GeomRegionInfo> >::const_iterator found = placements.find(source_names[i]);
        for (size_t j=0; found != placements.end() && j < found->second.size(); j++) {
            bool dimension = false;
            for (size_t k=0; k < objects.size(); k++) {
                if (objects[k].nd && objects[k].name == found->second[j].unnumbered_inside) {
                    dimension = true;
                }
            }
            if (!dimension) {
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
    map<string, vector<GeomRegionInfo> >::const_iterator found = placements.find(name);
    if (found == placements.end()) {
        egsFatal("\nGeomInfo: the region numbers of the %s geometry '%s' are not known.\n"
                 "It is not part of the simulation geometry '%s'.\n",
                 use.c_str(), name.c_str(), sim_geom_name.c_str());
    }

    vector<string> ranges;
    for (size_t i=0; i < found->second.size(); i++) {
        const GeomRegionInfo &gri = found->second[i];
        const string &inside = gri.unnumbered_inside;
        if (gri.hidden) {
            egsFatal("\nGeomInfo: the region numbers of the %s geometry '%s' cannot be determined.\n"
                     "It is inside the egs_glib geometry '%s': egs_brachy does not number\n"
                     "the geometries of an egs_glib definition. Define the geometries that hold it\n"
                     "in the geometry definition of the input instead.\n",
                     use.c_str(), name.c_str(), inside.c_str());
        }
        if (!inside.empty()) {
            string problem;
            for (size_t k=0; k < objects.size(); k++) {
                if (objects[k].name == inside) {
                    problem = objects[k].layout_problem;
                }
            }
            egsFatal("\nGeomInfo: the region numbers of the %s geometry '%s' cannot be determined.\n"
                     "It is inside the geometry '%s'.\nThat geometry %s.\n",
                     use.c_str(), name.c_str(), inside.c_str(), problem.c_str());
        }
        ostringstream range;
        range << gri.start;
        if (gri.end > gri.start) {
            range << " to " << gri.end;
        }
        ranges.push_back(range.str());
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

    for (set<int>::iterator id = reachable.begin(); id != reachable.end(); ++id) {
        const GeomObject &o = objects[*id];
        bool cd = o.library == "egs_cdgeometry";
        bool envelope = o.library == "egs_genvelope" && !o.fast_envelope;
        if (!(cd || envelope) || !o.item || !usesNewIndexing(*o.item)) {
            continue;
        }
        EGS_BaseGeometry *g = o.g;
        if (!g || !o.layout_problem.empty()) {
            // the geometries inside are not all known: stop if any region
            // has a property egs++ could take from another region
            if (!g || g->hasRhoScaling() || g->hasBScaling()) {
                egsFatal("\nGeomInfo: the geometry '%s' uses 'new indexing style' and relative\n"
                         "densities or magnetic field scaling. With this indexing style, egs++ in\n"
                         "this version can apply those of another region. Remove 'new indexing\n"
                         "style'. This changes the region numbers of the geometries in it and\n"
                         "around it: change the region numbers that the input gives for them as well.\n",
                         o.defined_name.c_str());
            }
            continue;
        }
        if (cd) {
            EGS_BaseGeometry *bg = o.base >= 0 ? objects[o.base].g : 0;
            vector<int> in_region = cdGeometries(o);
            int ireg = 0;
            for (size_t j=0; j < in_region.size(); j++) {
                EGS_BaseGeometry *in = in_region[j] >= 0 ? objects[in_region[j]].g : 0;
                if (!in) {
                    // a base region without a geometry is one region
                    checkRegionProperties(g, ireg++, bg, j, o.defined_name);
                    continue;
                }
                for (int i=0; i < in->regions(); i++) {
                    checkRegionProperties(g, ireg++, in, i, o.defined_name);
                }
            }
        }
        else {
            // the base regions come first, and are right
            for (size_t j=1; j < o.children.size(); j++) {
                EGS_BaseGeometry *in = objects[o.children[j]].g;
                for (int i=0; i < in->regions(); i++) {
                    checkRegionProperties(g, o.offsets[j] + i, in, i, o.defined_name);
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
