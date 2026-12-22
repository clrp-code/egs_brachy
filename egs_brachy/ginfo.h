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
    bool hidden; /*!< inside an egs_glib geometry: not numbered and not listed */

    GeomRegionInfo() : nreg(0), start(0), end(0), hidden(false) {};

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


/*! \brief a 'set geometry' input of a CD geometry, as egs++ reads it */
struct CDAssignment {
    int istart;  /*!< the base region, or the first base region of a range */
    int iend;    /*!< for a range, the base region after the last one */
    bool range;  /*!< whether the input gives a range */
    int geom;    /*!< the geometry, or -1 */
    CDAssignment() : istart(0), iend(0), range(false), geom(-1) {};
};


/*! \brief a geometry that egs++ creates from the geometry definition, or from
 * the definition of an egs_glib geometry: from a geometry block at any depth,
 * or as a copy for a 'replica' input. Geometries are referred to by their
 * index in the list of them, since a name can change: egs_glib gives its own
 * name to the simulation geometry of its definition. */
struct GeomObject {
    string name;      /*!< the name egs++ finds it by, or a description for one without a name */
    string defined_name; /*!< the name in its block: egs_glib changes the name of one geometry */
    bool named;       /*!< whether it has a name */
    string library;   /*!< its library, in lower case */
    const InputItem *item; /*!< its block, or 0 for a copy made for a 'replica' input */
    string glib;      /*!< the egs_glib geometry it is, if it is the simulation geometry of
                           an egs_glib definition */
    string in_glib;   /*!< the egs_glib geometry whose definition defines it, if any */
    EGS_BaseGeometry *g; /*!< the geometry, or 0 if egs_brachy cannot find it */

    /* what its block refers to, found as egs++ finds it when it creates the geometry */
    int base;         /*!< the base geometry of a CD geometry or an envelope, or -1 */
    vector<int> refs; /*!< the other geometries, in the order egs++ stores them; -1 for
                           one that cannot be identified */
    vector<CDAssignment> cd_assignments; /*!< the 'set geometry' inputs of a CD geometry */
    vector<int> priorities; /*!< the priorities of a union, if egs++ uses them */
    bool fast_envelope; /*!< an envelope with 'inscribe in regions' */
    bool nd;          /*!< an N-dimensional geometry made of other geometries */
    bool other;       /*!< a kind of geometry egs_brachy has no numbering rule for */

    /* set by GeomInfo::setChildren */
    vector<int> children;   /*!< the geometries whose regions are a block of its regions */
    vector<int> offsets;    /*!< the first region of each, relative to its own first region */
    vector<int> unnumbered; /*!< the geometries inside it whose regions cannot be numbered */
    vector<int> uses;       /*!< the geometries it uses without giving them regions */
    string layout_problem;  /*!< why the unnumbered geometries cannot be numbered */

    GeomObject() : named(false), item(0), g(0), base(-1), fast_envelope(false), nd(false), other(false) {};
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

    // the geometry definition as egs++ reads it
    InputItem definition;
    // the geometries egs++ creates from it, in the order it creates them
    vector<GeomObject> objects;
    // the geometry that has each name while egs++ creates the geometries
    map<string, int> names;
    // the geometries that the simulation geometry holds or uses
    set<int> reachable;
    // every place of each named geometry in the simulation geometry,
    // including those inside a geometry whose children are not numbered
    map<string, vector<GeomRegionInfo> > placements;

    int lookup(const string &name) const;
    int defineGeometries(const InputItem &definition, const string &glib);
    int defineGeometry(const InputItem &item, const string &glib);
    void defineReplicas(const InputItem &item, int id);
    int regionsOf(int id) const;
    vector<int> cdGeometries(const GeomObject &o) const;
    vector<int> unionRanks(const GeomObject &o) const;
    bool unionPrioritiesMisapplied(const GeomObject &o) const;

    // set the geometries a geometry holds, the first region of each and, if
    // they cannot be numbered, why
    void setChildren(GeomObject &o);
    void markReachable(int id);

    // inside: the nearest enclosing geometry whose children cannot be
    // numbered, or empty; hidden: that geometry is an egs_glib geometry
    void getGeomRegs(int id, long long start, int limit, const string &inside, bool hidden);

public:


    string sim_geom_name;         /*!< name of the simulation geometry */
    string source_envelope_name;         /*!< name of the geometry that embeds the sources (required for superpostion mode) */
    vector<string> phantom_names; /*!< A list of all geometries to create scoring
                                    phantom objects for (arbitrary ordering */
    vector<string> source_names;  /*!< Names of geometries the user has specified as being source geoms */

    int ngeom;     ///< total number of geometries created
    int nreg_total; ///<  total number of regions in the simulation geometry


    GeomInfo() : ngeom(0), nreg_total(0) {};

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

    /*! \brief Check the geometries of `source geometries`. Those without
     * regions of their own (a part of a source, or a geometry that is not
     * placed) give a warning; one whose regions cannot be numbered stops the
     * run. */
    void checkSources();

    /* \brief the geometry that reports the volumes of the regions of the
     * named geometry: the geometry itself or, for a transformed copy
     * (egs_gtransformed), the geometry it is a copy of, which has the same
     * regions with the same volumes. 0 if the geometry is not known. */
    EGS_BaseGeometry *volumeGeometry(const string &name);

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
