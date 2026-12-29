/*
################################################################################
#
#  egs_brachy recycle.cpp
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

/*! \file recycle.cpp
 * \brief class imlementations for recycling
 */

#include "recycle.h"

RecycleOpts::RecycleOpts(EGS_Input *inp) {

    if (!inp) {
        return;
    }

    int err = inp->getInput("times to reuse recycled particles", nrecycle);
    if (err || nrecycle < 1) {
        nrecycle = 1;
    }

    vector<string> yes_no;
    yes_no.push_back("no");
    yes_no.push_back("yes");

    if (nrecycle == 1) {
        rotate = (bool)inp->getInput("rotate recycled particles", yes_no, 0);
    } else {
        rotate = true;
    }

    allow_asymmetric = (bool)inp->getInput("allow asymmetric source", yes_no, 0);

}

void RecycleOpts::printInfo() {

    egsInformation("    Number of times to recycle particles = %d\n", nrecycle);
    egsInformation("    Rotate recycled particles            = %s\n", rotate ? "yes" : "no");

}

namespace {

const EGS_Float FAR_AWAY = 1e30;
const int MAX_STEPS = 100000;

// Two paths are the same if their lengths in each medium are the same within
// this distance, in cm. For the symmetric sources of the library, the lengths
// differ by less than 1e-7 cm, from rounding. The tolerance is larger because the
// positions in the source transformations can be rounded, to 4 decimals for
// example, and those of the source geometry not. A gold foil of 5 um on one side
// of a seed still changes more than 1% of the paths.
const EGS_Float LENGTH_TOLERANCE = 3e-3;

}

SourceSymmetry::SourceSymmetry(EGS_BaseGeometry *geom, GeomInfo *info, const EGS_AffineTransform *source_location) :
    geometry(geom), ginfo(info), location(source_location), rng(EGS_RandomGenerator::defaultRNG()),
    distance_to_source(0) {}

SourceSymmetry::~SourceSymmetry() {
    delete rng;
}

EGS_Vector SourceSymmetry::randomDirection() {
    EGS_Float w = 2*rng->getUniform() - 1;
    EGS_Float s = sqrt(max(EGS_Float(0), 1 - w*w));
    EGS_Float phi = 2*M_PI*rng->getUniform();
    return EGS_Vector(s*cos(phi), s*sin(phi), w);
}

bool SourceSymmetry::follow(EGS_Vector x, const EGS_Vector &u, int ireg, Lengths &lengths, EGS_Float &total) {

    total = 0;

    for (int step=0; step < MAX_STEPS; step++) {
        EGS_Float t = FAR_AWAY;
        int inew = geometry->howfar(ireg, x, u, t);
        if (inew == ireg) {
            return false; // the source has no boundary in this direction
        }
        lengths[geometry->medium(ireg)] += t*geometry->getRelativeRho(ireg);
        total += t;
        x += u*t;
        if (!ginfo->isSource(inew)) {
            return true;
        }
        ireg = inew;
    }

    return false;
}

bool SourceSymmetry::path(EGS_Vector x, EGS_Vector u, Lengths &lengths, EGS_Float &ahead, EGS_Float &behind) {

    location->transform(x);
    location->rotate(u);

    int ireg = geometry->isWhere(x);
    return ginfo->isSource(ireg) && follow(x, u, ireg, lengths, ahead) && follow(x, u*(-1), ireg, lengths, behind);
}

bool SourceSymmetry::findStart(EGS_Vector &start) {

    EGS_Vector origin;
    location->transform(origin);
    const int origin_reg = geometry->isWhere(origin);

    start = EGS_Vector();
    if (ginfo->isSource(origin_reg)) {
        return true;
    }

    EGS_Float closest = FAR_AWAY;
    const int nrays = 10000;

    for (int i=0; i < nrays; i++) {

        EGS_Vector direction = randomDirection();
        EGS_Vector x(origin), u(direction);
        location->rotate(u);

        int ireg = origin_reg;
        EGS_Float distance = 0;
        for (int step=0; step < MAX_STEPS && !ginfo->isSource(ireg); step++) {
            EGS_Float t = FAR_AWAY;
            int inew = geometry->howfar(ireg, x, u, t);
            distance += t;
            if (inew < 0 || inew == ireg || distance >= closest) {
                break;
            }
            x += u*t;
            ireg = inew;
        }

        Lengths lengths;
        EGS_Float inside;
        if (ginfo->isSource(ireg) && follow(x, u, ireg, lengths, inside)) {
            closest = distance;
            start = direction*(distance + inside/2);
        }
    }

    distance_to_source = closest;
    return closest < FAR_AWAY;
}

bool SourceSymmetry::sameLengths(Lengths &a, Lengths &b) {

    // a medium that is not in one of the two has a length of 0 there
    for (Lengths::iterator l = a.begin(); l != a.end(); ++l) {
        b[l->first];
    }
    for (Lengths::iterator l = b.begin(); l != b.end(); ++l) {
        if (fabs(l->second - a[l->first]) > LENGTH_TOLERANCE) {
            return false;
        }
    }
    return true;
}

EGS_Float SourceSymmetry::changedPaths(int npaths) {

    EGS_Vector start;
    if (!findStart(start)) {
        return -1;
    }

    EGS_Vector x(start);
    int ntested = 0, nchanged = 0;

    for (int i=0; i < npaths; i++) {

        // Some of the paths are along the axis: the points then spread faster
        // over a long source.
        EGS_Vector u = rng->getUniform() < 0.25 ? EGS_Vector(0, 0, 1) : randomDirection();
        Lengths lengths, rotated;
        EGS_Float ahead, behind, unused;

        if (!path(x, u, lengths, ahead, behind)) {
            // for example in a cable that sticks out of the simulation geometry
            x = start;
            continue;
        }

        EGS_RotationMatrix rotation = EGS_RotationMatrix::rotZ(2*M_PI*rng->getUniform());
        bool in_source = path(rotation*x, rotation*u, rotated, unused, unused);

        ntested++;
        if (!in_source || !sameLengths(lengths, rotated)) {
            nchanged++;
        }

        // the next path goes through any point of this one
        x += u*(ahead - rng->getUniform()*(ahead + behind));
    }

    return ntested > 0 ? EGS_Float(nchanged)/ntested : -1;
}
