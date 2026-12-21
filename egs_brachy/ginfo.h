/*
################################################################################
#
#  egs_brachy ginfo.h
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

/*! \file ginfo.h
 *
 * \brief ginfo contains classes for organizing information about the geometries
 * present in an egs_brachy simulation.
 */
#ifndef EB_GINFO_
#define EB_GINFO_

#include <map>
#include <set>
#include <cstdlib>
#include <algorithm>
#include <string>
#include <vector>

#include "egs_functions.h"
#include "egs_input.h"
#include "phantom.h"


// Tree node used for organizing/sorting geometries and their children
class Node {
public:
    string name;
    vector<Node> children;

    Node(string n, vector<Node> children) {
        name = n;
        for (size_t i=0; i < children.size(); i++) {
            addNode(children[i]);
        }

    };

    void addNode(Node node) {
        children.push_back(node);
    }

};


/*! \brief pair of geometry and local region number */
typedef pair<EGS_BaseGeometry *, int> GeomRegT;


/*! \brief a struct to contain elementary information aboud a geometry */
struct GeomRegionInfo {

    string name; /*!< the name given to the geometry by the user */
    string type; /*!< egs++ geometry type */
    vector<string> children; /*!< list of children contained by this geometry (if any) */
    vector<int> child_offsets; /*!< the first region of each child, relative to the first
                                    region of this geometry */
    int nreg; /*!< total number of regions in this geometry */
    int start; /*!< global start region number */
    int end; /*!< global end region number */
    string layout_problem; /*!< why the regions of the children cannot be numbered, if they cannot */
    string unnumbered_inside; /*!< the nearest enclosing geometry whose children cannot be
                                   numbered, if any: start and end are then not region numbers
                                   of this geometry */

};


/*! \brief an item or a block of an input, as EGS_Input prints it */
struct InputItem {
    string key;    /*!< the key as in the input */
    string nkey;   /*!< the key without spaces, in upper case, as egs++ compares keys */
    string value;  /*!< the value of an item */
    bool block;    /*!< whether this is a block (:start key: ... :stop key:) */
    vector<InputItem> items; /*!< the items and blocks of a block, in input order */

    InputItem() : block(false) {};

    /*! \brief the first item or block of this block with the key, or 0 */
    const InputItem *get(const string &key) const;

    /*! \brief the value of the first item with the key: false if there is none */
    bool getValue(const string &key, string &value) const;

    /*! \brief the values of the first item with the key, split as egs++ splits
     * them; empty if there is none */
    vector<string> getValues(const string &key) const;
};


/*! \brief a geometry block of the geometry definition, or of the definition
 * of an egs_glib geometry, at any depth */
struct GeomBlock {
    string name;      /*!< the name in the input, or a description for a block without one */
    bool named;       /*!< whether the block has a name */
    string library;
    const InputItem *item;
    string glib;      /*!< the egs_glib geometry whose definition holds the block, if any */
    string parent;    /*!< the geometry block that holds this one, if any */
    string glib_sim;  /*!< for an egs_glib geometry, the simulation geometry of its definition */
    vector<string> inline_blocks; /*!< the geometry blocks inside this one, not inside
                                       another geometry block, in input order */
    GeomBlock() : named(false), item(0) {};
};

/*! \brief a mapping from geometry name to information about that geometry */
typedef  map<string, GeomRegionInfo> GeomRegionInfoMapT;


/*! \brief a container for organizing meta data about the geometries */
class GeomInfo {

    vector<int> global_ir_to_phant; ///< \brief array of size nreg mapping global region number to
    /// the phantoms geometry index or -1 if not a phant
    //
    vector<int> global_ir_to_source; ///< \brief array of size nreg mapping global region number to
    /// the source geometry index or -1 if not a source


    vector<EGS_BaseGeometry *> global_ir_to_geom; ///< \brief array of size nreg mapping global region number to
    /// pointer for the geometry it belongs to

    vector<int> global_ir_to_phant_ir; ///< \brief array of size nreg mapping global region number to
    /// the region number in the phantom the region belongs to (-1 if none). It
    /// differs from global_ir_to_local_ir when the phantom is a composite
    /// geometry (e.g. an envelope): the local region number is then the one
    /// in the child geometry.

    vector<int> global_ir_to_local_ir; ///< \brief array of size nreg mapping global region number to
    /// the local region number of the geometry it belongs to.
    /// e.g. it would look like:
    /// global_ir_to_local_ir = [0, 1, 2, 3, 0, 1, 2, 3, 5]
    /// for a geometry consisting of two objects, the first with 4 regions
    /// and the second with 5 regions
    //
    GeomRegionInfoMapT gmap;

    // the geometry definition as egs++ reads it, and its geometry blocks by
    // name, at any depth
    InputItem definition;
    map<string, GeomBlock> blocks;
    // the blocks of the geometries that the simulation geometry can contain
    set<string> reachable;

    void collectBlocks(const InputItem &container, const string &glib, const string &parent);
    void markReachable(const string &name);
    // the name of the geometry block that is the item, or empty
    string blockName(const InputItem *item) const;

    // set the children of a geometry, the first region of each and, if they
    // cannot be numbered, why
    void setChildren(GeomRegionInfo &gri);

    // inside: the nearest enclosing geometry whose children cannot be
    // numbered, or empty
    void getGeomRegs(Node, vector<GeomRegionInfo> &, long long start, int limit,
                     const string &inside = "");

    Node build_tree(string root, vector<Node> &children);

public:


    string sim_geom_name;         /*!< name of the simulation geometry */
    string source_envelope_name;         /*!< name of the geometry that embeds the sources (required for superpostion mode) */
    vector<string> phantom_names; /*!< A list of all geometries to create scoring
                                    phantom objects for (arbitrary ordering */
    vector<string> source_names;  /*!< Names of geometries the user has specified as being source geoms */

    Node *geom_tree; /*!< a tree representing the parent/child relationships of the geometry */

    int ngeom;     ///< total number of geometries created
    int nreg_total; ///<  total number of regions in the simulation geometry


    GeomInfo() : geom_tree(0), ngeom(0), nreg_total(0) {};
    ~GeomInfo() {
        if (geom_tree) {
            delete geom_tree;
        }
    }

    vector<GeomRegionInfo> ordered_geom_data; /*!< All geometries in their constructed order */

    map<EGS_BaseGeometry *, GeomRegionInfo> geom_to_regioninfo; /*!< mapping from geometry to info about that geometry */

    vector<EB_Phantom *> phantom_geoms; ///< pointers to all of the phantom objects

    /*! \brief Initialize the GeomInfo structure (ginfo)
     * This function reads the geometry input block, ensures all
     * the required keys are present and pulls out information like
     * which geometries are phantoms and sources.
     *
     * Note since we can't do a deep copy of the input we have to take all
     * the geometry input items and then re-write them to the ginput
     */
    int initializeFromInput(EGS_Input *input);

    /*! \brief Setup all arrays required to decide which geometry/phantom a
     * region is in and whether or not we are scoring dose in it.

     * To setup the arrays we loop through all geometries, decide whether it is
     * a phantom or not, then loop through each region in the geometry and set
     * the local region number phantom index etc */
    void setGeometryIndexes(EGS_BaseGeometry *sim_geom);

    /*! \brief return the phantom index for this region number or -1 if region
     * is not in a phantom */
    int phantomFromRegion(int ir);

    /*! \brief return the region number in its phantom for this region number
     * or -1 if region is not in a phantom */
    int phantomRegFromRegion(int ir) {
        return ir >= 0 && ir < nreg_total ? global_ir_to_phant_ir[ir] : -1;
    }

    /*! \brief convert global region number to (EGS_BaseGeometry, local_reg_num) pair */
    GeomRegT globalToLocal(int ir);

    /*! \brief convert global region number to local_reg_num */
    int globalToLocalReg(int ir);

    /* \brief convert an (EGS_BaseGeometry, local_reg_num) to global region
     * number. The geometry must have been checked with checkNumbered. */
    int localToGlobal(GeomRegT);

    /* \brief stop if the region numbers of the named geometry are not known:
     * it is not in the simulation geometry, or it is inside a geometry whose
     * children cannot be numbered. With once, also stop if it is placed more
     * than once. use says what the region numbers are needed for, e.g.
     * "phantom". */
    void checkNumbered(const string &name, const string &use, bool once = false);

    /* \brief stop if egs++ in this version gives a region of the simulation
     * geometry the relative density or field scaling of another region. Call
     * after the cross sections are initialized: the densities of a phantom
     * read from a file are only set then. */
    void checkProperties();


    /* \brief return true if global reg is inside a phantom object */
    bool isPhantom(int ir);

    /* \brief return true if global reg is inside the first source (a.ka.
     * generator) object */
    bool isSource(int ir);

    /* \brief print information about geometries and their region number*/
    void printInfo();

};

#endif
