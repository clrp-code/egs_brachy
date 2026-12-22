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
#include "absolute_dose.h"

#include "egs_functions.h"
#include "egs_input.h"
#include "egs_transformations.h"
#include "phantom.h"


/*! \brief pair of geometry and local region number */
typedef pair<EGS_BaseGeometry *, int> GeomRegT;


/*! \brief Read a region number. Returns false if the text is not one integer. */
bool toRegionNumber(const string &text, int &ir);

/*! \brief a struct to contain elementary information aboud a geometry */
struct GeomRegionInfo {

    EGS_BaseGeometry *geometry; /*!< non-owning pointer to the placed geometry */
    string name; /*!< the name given to the geometry by the user */
    string type; /*!< egs++ geometry type */
    vector<string> children; /*!< list of children contained by this geometry (if any) */
    int nreg; /*!< total number of regions in this geometry */
    int start; /*!< global start region number */
    int end; /*!< global end region number */
    EGS_AffineTransform to_sim; /*!< from the coordinates of the geometry to those of the simulation geometry */

};

/*! \brief The transformation from the coordinates of a child of a geometry to
 * those of the geometry. \a child is its index in getRegionPlacements().
 *
 * (The header of the auto envelope can only be included in egs_brachy.h, so
 * this is defined in egs_brachy.cpp.) */
EGS_AffineTransform childToParent(EGS_BaseGeometry *parent, size_t child);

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

    // The egs_glib geometries of the input, at any depth. egs_brachy numbers
    // each as one geometry, without the geometries of its definition.
    set<string> glib_names;
    // the geometries placed inside an egs_glib geometry, with its name
    map<string, string> hidden_in_glib;
    void noteHidden(EGS_BaseGeometry *g, const string &glib);

    void findSourceData(EGS_Input *block, bool part_of_source=false);

    void getGeomRegs(EGS_BaseGeometry *geom, long long start, int limit, const EGS_AffineTransform &to_sim);

public:


    string sim_geom_name;         /*!< name of the simulation geometry */
    string source_envelope_name;         /*!< name of the geometry that embeds the sources (required for superpostion mode) */
    vector<string> phantom_names; /*!< A list of all geometries to create scoring
                                    phantom objects for (arbitrary ordering */
    vector<string> source_names;  /*!< Names of geometries the user has specified as being source geoms */
    vector<EB_SourceData> source_data; /*!< The 'source data' blocks found in the source geometries */

    int ngeom;     ///< total number of geometries created
    int nreg_total; ///<  total number of regions in the simulation geometry


    vector<GeomRegionInfo> ordered_geom_data; /*!< All geometries in their constructed order */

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

    /* The four lookups below are made several times at every step, so they
     * are defined here where the compiler can inline them. */

    /*! \brief return the phantom index for this region number or -1 if region
     * is not in a phantom */
    int phantomFromRegion(int ir) {
        return ir >= 0 && ir < nreg_total ? global_ir_to_phant[ir] : -1;
    }

    /*! \brief return the region number in its phantom for this region number
     * or -1 if region is not in a phantom */
    int phantomRegFromRegion(int ir) {
        return ir >= 0 && ir < nreg_total ? global_ir_to_phant_ir[ir] : -1;
    }

    /*! \brief convert global region number to (EGS_BaseGeometry, local_reg_num) pair */
    GeomRegT globalToLocal(int ir);

    /*! \brief convert global region number to local_reg_num */
    int globalToLocalReg(int ir) {
        return ir >= 0 && ir < nreg_total ? global_ir_to_local_ir[ir] : -1;
    }

    /* \brief convert an (EGS_BaseGeometry, local_reg_num) to global region
     * number. The geometry must be placed once in the simulation geometry. */
    int localToGlobal(GeomRegT);

    /*! \brief stop if the geometry \a name, used for \a use, is not placed in
     * the simulation geometry, or if \a once and it is placed more than once
     * or in a lattice */
    void checkNumbered(const string &name, const string &use, bool once = false);

    /*! \brief the name of a geometry that holds copies of the geometry
     * \a name (an envelope with transformed copies, a repeater, a lattice),
     * empty if there is none. With \a unknown_only, leave out the geometries
     * whose copies positionOf compares. */
    string repeaterOf(const string &name, bool unknown_only = false);

    /*! \brief Check the geometries of `source geometries`. Those without
     * regions of their own (a part of a source, or a geometry that is not
     * placed) give a warning; one whose regions cannot be numbered stops the
     * run. */
    void checkSources();

    /* \brief the geometry that reports the volumes of the regions of a
     * geometry: the geometry itself or, for a transformed copy
     * (egs_gtransformed), the geometry it is a copy of, which has the same
     * regions with the same volumes. */
    EGS_BaseGeometry *volumeGeometry(EGS_BaseGeometry *g);

    /*! \brief return true if the geometry is a transformed copy of another one
     * (egs_gtransformed) */
    static bool isTransformedCopy(EGS_BaseGeometry *g);

    /*! \brief Get the transformation from the coordinates of the geometry \a g
     * to those of the simulation geometry. It is the identity unless a geometry
     * that holds \a g is transformed. Returns false if \a g is placed at more
     * than one position. */
    bool positionOf(EGS_BaseGeometry *g, EGS_AffineTransform &to_sim);


    /* \brief return true if global reg is inside a phantom object */
    bool isPhantom(int ir) {
        return ir >= 0 && ir < nreg_total && global_ir_to_phant[ir] >= 0;
    }

    /* \brief return true if global reg is inside the first source (a.ka.
     * generator) object */
    bool isSource(int ir) {
        return ir >= 0 && ir < nreg_total && global_ir_to_source[ir] >= 0;
    }

    /*! \brief the name in `source geometries` of the source geometry that
     * holds this region, empty if the region is not in a source */
    string sourceName(int ir) {
        return isSource(ir) ? source_names[global_ir_to_source[ir]] : "";
    }

    /* \brief print information about geometries and their region number*/
    void printInfo();

};

#endif
