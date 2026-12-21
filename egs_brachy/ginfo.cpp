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

    checkTransport(input);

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

        gmap[name].children = getChildren(name, ij);

    }

    // now add them back to the geometry input
    for (vector<EGS_Input *>::iterator item = items.begin(); item != items.end(); item++) {
        input->addInputItem(**item);
        delete *item;
    }


    // we've got all geometries in the input. Now we need build up a tree of geometries with
    // the simulation geometry as the root node. This allows the setGeometryIndexes method
    // to figure out the order of geometries and starting/ending regions in egs++
    // by traversing the tree
    vector<Node> empty; // need a default empty vector
    geom_tree = new Node(build_tree(sim_geom_name, empty));

    return 0;

}


/* counts the number of transformation blocks for an auto envelope geometry
 * and hence counts the number of inscribed geometries in an envelope
 */
size_t countAutoEnvelopeInscribed(EGS_Input *input) {

    EGS_Input *inscribedInp = input->getInputItem("inscribed geometry");
    if (!inscribedInp) {
        return 0;
    }

    EGS_Input *transformInp = inscribedInp->getInputItem("transformations");
    if (!transformInp) {
        return 1;
    }

    vector<EGS_Input *> items;
    EGS_Input *ij;
    size_t count = 0;

    while ((ij = transformInp->takeInputItem("transformation")) != 0) {
        count++;
        items.push_back(ij);
    }

    // now add them back to the geometry input
    for (vector<EGS_Input *>::iterator item = items.begin(); item != items.end(); item++) {
        transformInp->addInputItem(**item);
        delete *item;
    }

    return count;
}


// does a CD geometry or an envelope number the regions of its children
// consecutively? egs++ does for any nonzero 'new indexing style'.
bool usesNewIndexing(EGS_Input *input) {
    int new_indexing = 0;
    return !input->getInput("new indexing style", new_indexing) && new_indexing != 0;
}


// return base geometrty name for egs_genvelope or egs_autoenvelope geometry
string getGeomBaseName(EGS_Input *input) {
    string base;
    input->getInput("base geometry", base);
    return base;
}


// return a vector of all the names of the inscribed geometries in an EGS_AutoEnvelope input
vector<string> getAutoEnvelopeChildren(EGS_Input *input) {

    vector<string> children;
    children.push_back(getGeomBaseName(input));

    EGS_Input *inscribed_inp = input->getInputItem("inscribed geometry");
    if (!inscribed_inp) {
        return children;
    }

    string inscribed_name;
    inscribed_inp->getInput("inscribed geometry name", inscribed_name);

    size_t ninscribed = countAutoEnvelopeInscribed(input);
    for (size_t i=0; i < ninscribed; i++) {
        children.push_back(inscribed_name);
    }

    return children;
}


// return a vector of all the names of the inscribedd geometries in an egs_genvelope input
vector<string> getGEnvelopeChildren(EGS_Input *input, string &problem) {
    vector<string> children;
    input->getInput("inscribed geometries", children);
    children.insert(children.begin(), getGeomBaseName(input));
    if (usesNewIndexing(input)) {
        problem = "uses 'new indexing style'";
    }
    return children;
}


// return a vector of all the names of the inscribed geometries in an egs_cdgeometry input
vector<string> getCDChildren(EGS_Input *input, string &problem) {
    vector<string> children;

    vector<EGS_Input *> items;
    EGS_Input *ij;

    // The children are numbered as consecutive blocks, one per base region
    // in order. That is the egs++ numbering only when each 'set geometry'
    // input names one base region, no base region is named twice and base
    // regions 0, 1, 2, ... are used without a gap, with the original indexing
    // style. Record the first input that breaks this: the children are then
    // not numbered, and the list only says which geometries are inside.
    if (usesNewIndexing(input)) {
        problem = "uses 'new indexing style'";
    }

    // the geometry in each base region: as in egs++, a later 'set geometry'
    // input replaces an earlier one, and a negative base region is ignored
    map<int, string> by_base_region;
    // the geometries given for a range of base regions, once each: egs++
    // limits a range to the regions of the base geometry, which are not
    // known here
    vector<string> in_ranges;

    while ((ij = input->takeInputItem("set geometry")) != 0) {
        items.push_back(ij);

        vector<string> aux;
        ij->getInput("set geometry", aux);

        if (aux.size() == 2) {
            int reg = atoi(aux[0].c_str());
            if (reg < 0) {
                continue;
            }
            if (by_base_region.count(reg) && problem.empty()) {
                problem = "places a geometry in base region " + aux[0] + " more than once";
            }
            by_base_region[reg] = aux[1];
        } else if (aux.size() == 3) {
            if (problem.empty()) {
                problem = "places a geometry in a range of base regions ('set geometry = " +
                          aux[0] + " " + aux[1] + " " + aux[2] + "')";
            }
            if (find(in_ranges.begin(), in_ranges.end(), aux[2]) == in_ranges.end()) {
                in_ranges.push_back(aux[2]);
            }
        }
    }

    // now add them back to the geometry input
    for (vector<EGS_Input *>::iterator item = items.begin(); item != items.end(); item++) {
        input->addInputItem(**item);
        delete *item;
    }

    int next = 0;
    for (map<int, string>::iterator reg = by_base_region.begin(); reg != by_base_region.end(); ++reg, ++next) {
        if (reg->first != next && problem.empty()) {
            ostringstream gap;
            gap << "has no geometry in base region " << next << " but has one in base region " << reg->first;
            problem = gap.str();
        }
        children.push_back(reg->second);
    }
    for (size_t i=0; i < in_ranges.size(); i++) {
        if (find(children.begin(), children.end(), in_ranges[i]) == children.end()) {
            children.push_back(in_ranges[i]);
        }
    }

    return children;
}


// return a vector of all the names of the inscribedd geometries in an egs_genvelope input
vector<string> getNDChildren(EGS_Input *input) {

    vector<string> children;

    string type;
    input->getInput("type", type);

    if (type == "EGS_XYZGeometry") {
        return children;
    }

    input->getInput("dimensions", children);
    return children;
}


// return a vector of all the names of the inscribedd geometries in an egs_genvelope input
// return the geometries of a union input by rank: element j is the index in
// 'geometries' of the geometry of rank j, highest priority first and the
// earlier geometry first for equal priorities, as in EGS_UnionGeometry.
// Empty without priorities, or with priorities that egs++ ignores because
// they do not match the geometries in number.
vector<int> getUnionRanks(EGS_Input *input) {
    vector<string> geometries;
    input->getInput("geometries", geometries);
    vector<int> priorities;
    vector<int> order;
    if (input->getInput("priorities", priorities) || priorities.size() != geometries.size()) {
        return order;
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
// input in the wrong order? It stores the geometries in the inverse order of
// rank, which is the order of rank only when the permutation is its own
// inverse.
bool unionPrioritiesMisapplied(EGS_Input *input) {
    vector<int> order = getUnionRanks(input);
    for (size_t j=0; j < order.size(); j++) {
        if (order[order[j]] != (int)j) {
            return true;
        }
    }
    return false;
}


vector<string> getUnionChildren(EGS_Input *input, string &problem) {
    vector<string> children;
    input->getInput("geometries", children);

    // the regions of the children are numbered in the order of 'geometries',
    // but egs++ numbers them by rank
    vector<int> order = getUnionRanks(input);
    for (size_t j=0; j < order.size(); j++) {
        if (order[j] != (int)j) {
            problem = "has 'priorities' that change the order of its geometries";
            break;
        }
    }
    return children;
}


// return a vector of all the names of the inscribedd geometries in an egs_genvelope input
vector<string> getGStackChildren(EGS_Input *input) {
    vector<string> children;
    input->getInput("geometries", children);
    return children;
}

// return a vector of all the names of the inscribedd geometries in an egs_gtransformed input
vector<string> getGTransformedChildren(EGS_Input *input) {
    vector<string> children;
    input->getInput("my geometry", children);
    return children;
}



/* return a vector of the names of all the direct children for a given geometry input
 * currently works for:
 *      egs_autoenvelope
 *      egs_genvelope
 *      egs_cdgeometry
 *      egs_ndgeometry
 *      egs_gunion
 *      egs_gstack
 *      egs_gtransformed
 *
 * */
vector<string> GeomInfo::getChildren(string name, EGS_Input *input) {

    string library;
    int err = input->getInput("library", library);

    vector<string> children;
    if (err) {
        return children;
    }

    if (library == "egs_autoenvelope") {
        children = getAutoEnvelopeChildren(input);
    } else if (library == "egs_genvelope") {
        children = getGEnvelopeChildren(input, gmap[name].layout_problem);
    } else if (library == "egs_cdgeometry") {
        children = getCDChildren(input, gmap[name].layout_problem);
    } else if (library == "egs_ndgeometry") {
        children = getNDChildren(input);
    } else if (library == "egs_gunion") {
        children = getUnionChildren(input, gmap[name].layout_problem);
    } else if (library == "egs_gstack") {
        children = getGStackChildren(input);
    } else if (library == "egs_gtransformed") {
        children = getGTransformedChildren(input);
    }

    return children;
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


// return the maximum number of regions for the input geometry names
int maxNRegOfGeoms(vector<string> gnames, int start) {
    int max = 0;
    for (size_t i = start; i < gnames.size(); i++) {
        int nreg = EGS_BaseGeometry::getGeometry(gnames[i])->regions();
        max =  nreg > max ? nreg : max;
    }
    return max;
}


// return the number of regions in the subdivision at index idx of a composite geometry
int nregForSubDiv(GeomRegionInfo gri, int idx) {

    EGS_BaseGeometry *geom = EGS_BaseGeometry::getGeometry(gri.name);

    if (gri.type == "EGS_AEnvelope" ||
            gri.type == "EGS_ASwitchedEnvelope" ||
            gri.type == "EGS_EnvelopeGeometry" ||
            gri.type == "EGS_FastEnvelope") {

        if (idx == 0) {
            EGS_BaseGeometry *base = EGS_BaseGeometry::getGeometry(gri.children[idx]);
            return base->regions();
        }

        return maxNRegOfGeoms(gri.children, 1);

    } else if (gri.type == "EGS_CDGeometry" || gri.type == "egs_cdgeometry") {
        // EGSnrc v2026 changed the type string to the library name.
        return maxNRegOfGeoms(gri.children, 0);
    } else if (gri.type == "EGS_NDGeometry") {
        // The children of an N-dimensional geometry are its dimensions. Its
        // regions are the product of theirs, not one block per dimension, so
        // every dimension starts at the first region of the geometry.
        return 0;
    } else if (gri.type == "EGS_UnionGeometry") {
        return maxNRegOfGeoms(gri.children, 0);
    } else if (gri.type == "EGS_StackGeometry") {
        return maxNRegOfGeoms(gri.children, 0);
    }

    return geom->regions();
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
    // the base geometry of an envelope, its first child, starts at region 0
    // with either indexing style
    bool is_envelope = gmap[root.name].type == "EGS_EnvelopeGeometry" ||
                       gmap[root.name].type == "EGS_FastEnvelope";
    for (size_t i=0; i < gmap[root.name].children.size(); i++) {
        getGeomRegs(root.children[i], ordered, start, gmap[root.name].end + 1,
                    is_envelope && i == 0 ? inside : children_inside);
        start += nregForSubDiv(gmap[root.name], i);
    }

}


// set up all arrays required to decide which geometry/phantom a region
// is in and whether or not we are scoring dose in it.
// To do this we loop through all geometries, decide whether it is a phantom
// or not, then loop through each region in the geometry and set the local
// region number phantom index etc
void GeomInfo::setGeometryIndexes(EGS_BaseGeometry *geom) {

    for (size_t i=0; i < new_indexing_geometries.size(); i++) {
        EGS_BaseGeometry *g = EGS_BaseGeometry::getGeometry(new_indexing_geometries[i]);
        if (g && g->hasRhoScaling()) {
            egsFatal("\nGeomInfo: the geometry '%s' uses 'new indexing style' and relative\n"
                     "densities. With this indexing style, egs++ in this version can apply the\n"
                     "relative density of another region. Remove 'new indexing style'.\n",
                     new_indexing_geometries[i].c_str());
        }
    }

    nreg_total = geom->regions();
    getGeomRegs(*geom_tree, ordered_geom_data, 0, nreg_total);
    ngeom = ordered_geom_data.size();

    // A phantom or source that is not in the simulation geometry stops later,
    // when its regions are looked for
    for (int gg=0; gg < ngeom; gg++) {
        const GeomRegionInfo &gri = ordered_geom_data[gg];
        if (find(phantom_names.begin(), phantom_names.end(), gri.name) != phantom_names.end()) {
            checkNumbered(gri.name, "phantom");
        }
        if (find(source_names.begin(), source_names.end(), gri.name) != source_names.end()) {
            checkNumbered(gri.name, "source");
        }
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


void GeomInfo::checkNumbered(const string &name, const string &use) {

    bool placed = false;
    for (int gg=0; gg < ngeom; gg++) {
        const GeomRegionInfo &gri = ordered_geom_data[gg];
        if (gri.name != name) {
            continue;
        }
        placed = true;
        if (gri.unnumbered_inside.empty()) {
            continue;
        }
        const string &inside = gri.unnumbered_inside;
        egsFatal("\nGeomInfo: the region numbers of the %s geometry '%s' cannot be determined.\n"
                 "It is inside the geometry '%s', which %s.\n"
                 "This version of egs_brachy can number the regions of a geometry inside\n"
                 "  - a CD geometry only if base regions 0, 1, 2, ... have a geometry without a\n"
                 "    gap, each 'set geometry' input names one base region and no base region is\n"
                 "    named twice,\n"
                 "  - a CD geometry, or an envelope other than as its base geometry, only without\n"
                 "    'new indexing style',\n"
                 "  - a union only if 'priorities' keep the order of 'geometries' (list the\n"
                 "    geometries from highest to lowest priority and remove 'priorities').\n",
                 use.c_str(), name.c_str(), inside.c_str(), gmap[inside].layout_problem.c_str());
    }

    if (!placed) {
        egsFatal("\nGeomInfo: the region numbers of the %s geometry '%s' are not known.\n"
                 "It is not part of the simulation geometry '%s', or it is inside a geometry\n"
                 "whose children egs_brachy does not number, such as an egs_glib geometry.\n",
                 use.c_str(), name.c_str(), sim_geom_name.c_str());
    }
}


void GeomInfo::checkTransport(EGS_Input *definition, const string &glib) {

    vector<EGS_Input *> items;
    EGS_Input *ij;
    while ((ij = definition->takeInputItem("geometry")) != 0) {
        items.push_back(ij);

        string name, library;
        ij->getInput("name", name);
        ij->getInput("library", library);

        // Every geometry in the definition is checked, whether or not the
        // simulation geometry contains it: the geometries egs_brachy numbers
        // do not include, e.g., the base geometry of a CD geometry.
        if (library == "egs_gunion" && unionPrioritiesMisapplied(ij)) {
            string where = glib.empty() ? "" : " in the egs_glib geometry '" + glib + "'";
            egsFatal("\nGeomInfo: the union geometry '%s'%s\n"
                     "has 'priorities' that egs++ in this version applies in the wrong order. Where\n"
                     "its geometries overlap, particles would be transported through the wrong one.\n"
                     "List the geometries from highest to lowest priority in 'geometries' and remove\n"
                     "'priorities'.\n",
                     name.c_str(), where.c_str());
        }
        if ((library == "egs_cdgeometry" || library == "egs_genvelope") && usesNewIndexing(ij)) {
            new_indexing_geometries.push_back(name);
        }
        if (library == "egs_glib") {
            EGS_Input *nested = ij->takeInputItem("geometry definition");
            if (nested) {
                checkTransport(nested, name);
                // egs_glib gives its own name to the simulation geometry of
                // the definition
                string nested_sim;
                nested->getInput("simulation geometry", nested_sim);
                replace(new_indexing_geometries.begin(), new_indexing_geometries.end(), nested_sim, name);
                ij->addInputItem(*nested);
                delete nested;
            }
        }
    }

    // now add them back to the geometry definition
    for (vector<EGS_Input *>::iterator item = items.begin(); item != items.end(); item++) {
        definition->addInputItem(**item);
        delete *item;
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
