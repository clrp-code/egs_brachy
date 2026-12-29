/*
################################################################################
#
#  egs_brachy recycle.h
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

/*! \file recycle.h
 * \brief class definitions for recycling
 */

#ifndef EGS_BRACHY_RECYCLE
#define EGS_BRACHY_RECYCLE

// stdlib dependencies
#include <map>
#include <set>
#include <stack>
#include <cstdlib>

// egs++ dependencies
#include "egs_functions.h"
#include "egs_input.h"
#include "egs_rndm.h"
#include "egs_transformations.h"

// local dependencies
#include "pubsub.h"
#include "ginfo.h"
#include "latch.h"


class RecycleOpts {


public:

    RecycleOpts(EGS_Input *inp);

    int nrecycle;
    bool rotate;
    bool allow_asymmetric; ///< rotate even if the source is not the same after a rotation about its axis

    void printInfo();

};


/*! \brief Compares a source with itself after rotations about its axis.
 *
 * Recycled particles are rotated about the z axis of the source, but the source
 * is not. The dose is only that of the source as it is placed if the source is
 * the same after any such rotation.
 *
 * This is tested with random straight paths through the source, each compared
 * with the same path after a rotation by a random angle: the lengths in each
 * medium, multiplied by the relative density, have to be the same. A path ends
 * where it leaves the source geometries for the first time, since that is where
 * particles are recycled.
 *
 * Only the geometry is tested, not where the particles of the source start or
 * their directions.
 */
class SourceSymmetry {

    typedef map<int, EGS_Float> Lengths; ///< the length in each medium

    EGS_BaseGeometry *geometry;          ///< the simulation geometry
    GeomInfo *ginfo;
    const EGS_AffineTransform *location; ///< from the coordinates of the source to those of the simulation geometry
    EGS_RandomGenerator *rng;            ///< not that of the simulation, which has to give the same random numbers with and without the test
    EGS_Float distance_to_source;        ///< from the origin of the source to the closest source region, 0 if the origin is in one

    EGS_Vector randomDirection();

    /*! \brief Add the lengths from the point \a x, in the source region \a ireg, to
     * the point where the path leaves the source. \a total is the distance.
     * Returns false if the path does not leave the source. */
    bool follow(EGS_Vector x, const EGS_Vector &u, int ireg, Lengths &lengths, EGS_Float &total);

    /*! \brief Get the lengths of the path through the point \a x in the
     * direction \a u, both in the coordinates of the source, and the distances
     * to its two ends. Returns false if \a x is not in the source. */
    bool path(EGS_Vector x, EGS_Vector u, Lengths &lengths, EGS_Float &ahead, EGS_Float &behind);

    /*! \brief Find a point in the source: its origin or, if there is no source
     * region there, a point in the closest one. Returns false if there is none. */
    bool findStart(EGS_Vector &start);

    static bool sameLengths(Lengths &a, Lengths &b);

public:

    SourceSymmetry(EGS_BaseGeometry *geom, GeomInfo *info, const EGS_AffineTransform *source_location);
    ~SourceSymmetry();

    /*! \brief Get the fraction of \a npaths random paths that is not the same
     * after the rotation, or -1 if no source is found. */
    EGS_Float changedPaths(int npaths);

    /*! \brief Get the distance in cm from the origin of the source to the
     * closest source region that was found by changedPaths(), or 0 if the
     * origin is in a source region. */
    EGS_Float distanceToSource() const {
        return distance_to_source;
    }

};

#endif
