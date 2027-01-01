/*
################################################################################
#
#  egs_brachy eb_volcor.cpp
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

/*! \file eb_volcor.cpp
 * \author Randle Taylor (randle.taylor@gmail.com)
 * \brief Main implementation of volume correction routines
 *
 */

#include <eb_volcor.h>
#include <algorithm>
#include <cstdio>
#include <iostream>
#include <set>
#include <fstream>
#include <vector>
#include "gzstream.h"

namespace ebvolcor {

/*! looks at first two bytes of a stream and checks if they match
 * the file type specifiers for gzip files. The stream is rewound, so that a
 * text file can then be read from its first character. */
bool isGZip(istream &vfile) {
    bool is_gzip = vfile.get() == 0x1f && vfile.get() == 0x8b;
    vfile.clear();
    vfile.seekg(0);
    return is_gzip;
}

/*! \brief Get the type of a shape ("box", "cylinder", "sphere", ...) from its input.
 *
 * A shape is defined with either the *type* or the *library* input key, e.g.
 * `type = box` or `library = egs_box_shape`. As in EGS_ObjectFactory, *type* is
 * used if it is one of the shapes known to egs++, and *library* otherwise.
 * For any other shape the value of *type* is returned if there is one, or else the
 * name of the library. Returns an empty string if the input has neither key.
 * (The auto envelope has the same function, but its header can only be included
 * in egs_brachy.h.)
 */
string getShapeType(EGS_Input *shape_inp) {

    const string known[] = {"box", "cylinder", "sphere"};

    string type, library;
    if (shape_inp->getInput("type", type)) {
        type = "";
    }
    if (shape_inp->getInput("library", library)) {
        library = "";
    }

    for (const string &shape : known) {
        if (EGS_Input::compare(type, shape)) {
            return shape;
        }
    }
    for (const string &shape : known) {
        if (library == "egs_" + shape + "_shape") {
            return shape;
        }
    }

    return type != "" ? type : library;
}

/*! getShapeVolume takes an EGS_Input for a shape and
* returns the volume of the shape.  Currently the volume will
* be calculated automatically for cylinders, spheres and
* box shapes. Other shapes must specify a volume using
* the *shape volume* input key. For example:
\verbatim

:start shape:
    library = my_new_shape
    input key 1 = 1234
    input key 2= 5678
    shape volume = 123456
:stop shape:

\endverbatim
*
* If *shape volume* is present for a cylinder, sphere or box shape that value
* will be used and the automatic calculation will be ignored
* */
EGS_Float getShapeVolume(EGS_Input *shape_inp) {

    if (!shape_inp) {
        return -1;
    }

    EGS_Float volume;
    int err = shape_inp->getInput("shape volume", volume);
    if (!err) {
        return volume;
    }

    string shape_type = getShapeType(shape_inp);

    if (shape_type == "cylinder") {
        EGS_Float radius, height;
        shape_inp->getInput("radius", radius);
        shape_inp->getInput("height", height);
        return M_PI*radius*radius*height;
    } else if (shape_type == "sphere") {
        EGS_Float radius, height;
        shape_inp->getInput("radius", radius);
        shape_inp->getInput("height", height);
        return 4./3.*M_PI*radius*radius*radius;
    } else if (shape_type == "spherical shell" || shape_type == "egsSphericalShell") {
        EGS_Float ri, ro;
        int hemi;
        int err = shape_inp->getInput("inner radius", ri);
        if (err) {
            egsFatal("getShapeVolume :: missing 'inner radius' input for shape\n");
        }

        err = shape_inp->getInput("outer radius", ro);
        if (err) {
            egsFatal("getShapeVolume :: missing 'outer radius' input for shape\n");
        }

        err = shape_inp->getInput("hemisphere", hemi);
        if (err) {
            hemi = 0;
        }
        EGS_Float vol = 4./3.*M_PI*(ro*ro*ro - ri*ri*ri);
        if (hemi !=0) {
            return vol/2;
        }

        return vol;

    } else if (shape_type == "box") {
        vector<EGS_Float> box_size;
        shape_inp->getInput("box size", box_size);
        if (box_size.size() == 3) {
            return box_size[0]*box_size[1]*box_size[2];
        } else {
            return box_size[0]*box_size[0]*box_size[0];
        }
    }
    if (shape_type == "") {
        egsWarning("Either include a `library`, `type` or `shape volume` input key.\n");
    } else {
        egsWarning(
            "The volume (in cm^3) for shape type '%s' must be specified using a `shape volume` input key.\n",
            shape_type.c_str()
        );
    }

    return -1;

}

/*! \brief read mode from input */
void Options::setMode() {
    vector<string> choices;
    choices.push_back("none");
    choices.push_back("zero dose");
    choices.push_back("correct");
    if (!input){
        mode = NO_CORRECTION;
    }else{
        mode = (VolCorMode)input->getInput("correction type", choices, (int)NO_CORRECTION);
    }
}

/*! \brief create bounding shape from the shape input and calculate its volume */
int Options::setBoundsShape() {

    EGS_Input *shape_inp = input->takeInputItem("shape");
    if (!shape_inp) {
        egsWarning("VolCor::Options::setBoundsShape - no `shape` input found.\n");
        return 1;
    }

    bounds_volume = getShapeVolume(shape_inp);
    if (bounds_volume < 0) {
        egsWarning("VolCor::Options::setBoundsShape - unable to calculate volume.\n");
        delete shape_inp;
        return 1;
    }

    bounds = EGS_BaseShape::createShape(shape_inp);
    if (!bounds) {
        egsWarning("VolCor::Options::setBoundsShape - `shape` input not valid.\n");
        delete shape_inp;
        return 1;
    }

    sobolAllowed = bounds->getObjectType() == "box";

    string shape_type = getShapeType(shape_inp);
    if (shape_type == "box") {
        vector<EGS_Float> box_size;
        shape_inp->getInput("box size", box_size);
        if (box_size.size() == 3) {
            is_box = true;
            box_ax = box_size[0];
            box_ay = box_size[1];
            box_az = box_size[2];
        } else if (box_size.size() == 1) {
            is_box = true;
            box_ax = box_ay = box_az = box_size[0];
        }
        // a box shape is only placed by its transformation
        vector<EGS_Float> midpoint;
        if (!shape_inp->getInput("midpoint", midpoint)) {
            for (size_t i = 0; i < midpoint.size(); i++) {
                if (midpoint[i] != 0) {
                    egsWarning("VolCor::Options::setBoundsShape - the 'midpoint' input is ignored for a "
                               "shape of type 'box'. Use a 'transformation' input to move the box.\n");
                    break;
                }
            }
        }
    }

    // the size of the shape, to check that it holds the sources
    EGS_Float radius, height;
    vector<EGS_Float> phi_range;
    if (is_box) {
        half_size.push_back(0.5*box_ax);
        half_size.push_back(0.5*box_ay);
        half_size.push_back(0.5*box_az);
    } else if (shape_type == "cylinder" && shape_inp->getInput("phi range", phi_range)) {
        shape_inp->getInput("radius", radius);
        shape_inp->getInput("height", height);
        half_size.assign(2, radius);
        half_size.push_back(0.5*height);
    } else if (shape_type == "sphere") {
        shape_inp->getInput("radius", radius);
        half_size.assign(3, radius);
        vector<EGS_Float> midpoint;
        if (!shape_inp->getInput("midpoint", midpoint) && midpoint.size() == 3) {
            centre = EGS_Vector(midpoint[0], midpoint[1], midpoint[2]);
        }
    }

    delete shape_inp;
    return 0;

}

/*! set user requested density or default to DEFAULT_RAND_POINT_DENSITY */
void Options::setDensity() {

    int err = input->getInput("density of random points (cm^-3)", density);
    if (err) {
        egsWarning("The volume correction 'density of random points (cm^-3)' input was not found\n");
        density =  (EGS_Float)DEFAULT_RAND_POINT_DENSITY;
    }

    npoints = floor(max(1., density*bounds_volume));
}

/*! \brief read the correction method and the voxel ray inputs
 *
 * With `method = voxel rays`, rays are traced along the voxel rows of the
 * phantoms the bounding box (which must be a `box` shape) touches, and the
 * length of each ray that is not in a phantom is assigned to the voxels it
 * passes through. `rays per voxel edge` (default 8) sets the number of rays:
 * its square per voxel, direction and subset. The rays are split into `ray
 * subsets` (default and maximum 8) independent subsets, and the spread of the
 * subset estimates gives the uncertainty on each corrected volume.
 * */
int Options::setMethod(bool allow_rays) {

    vector<string> choices;
    choices.push_back("random points");
    choices.push_back("voxel rays");

    string requested;
    int method = 0;
    if (!input->getInput("method", requested)) {
        method = -1;
        for (size_t i = 0; i < choices.size(); i++) {
            if (input->compare(requested, choices[i])) {
                method = i;
            }
        }
        if (method < 0) {
            egsWarning("VolCor::Options - unknown volume correction method '%s'\n", requested.c_str());
            return 1;
        }
    }
    if (method > 0 && !allow_rays) {
        egsWarning("VolCor::Options - 'method = %s' is only available for the extra volume correction. "
                   "Using random points.\n", choices[method].c_str());
        method = 0;
    }

    voxel_rays = method == 1;
    if (!voxel_rays) {
        return 0;
    }

    int err_k = input->getInput("rays per voxel edge", rays_per_edge);
    if (err_k) {
        rays_per_edge = 8;
    } else if (rays_per_edge < 2) {
        egsWarning("VolCor::Options - 'rays per voxel edge' must be at least 2. Using 2.\n");
        rays_per_edge = 2;
    }

    int err_sub = input->getInput("ray subsets", ray_subsets);
    if (err_sub) {
        ray_subsets = 8;
    } else if (ray_subsets < 2 || ray_subsets > 8) {
        int requested_subsets = ray_subsets;
        ray_subsets = ray_subsets < 2 ? 2 : 8;
        egsWarning("VolCor::Options - 'ray subsets' must be between 2 and 8. Using %d instead of %d.\n",
                   ray_subsets, requested_subsets);
    }
    density = 0;
    npoints = 0;
    return 0;
}

/*! set user requested RNG or default to EGS_RandomGenerator::defaultRNG */
void Options::setRNG() {

    EGS_Input *rng_input = input->getInputItem("rng definition");

    if (rng_input) {
        string type;
        int err = rng_input->getInput("type", type);
        if (!err && rng_input->compare(type, "sobol")) {
            if (!sobolAllowed) {
                egsWarning(
                    "Sobol QRNG are not allowed for non rectilinear shapes. "
                    "Using default Ranmar instead.\n"
                );
            } else {
                rng = new EGS_Sobol(rng_input);
                rng_is_sobol = true;
            }
        } else {
            rng = EGS_RandomGenerator::createRNG(rng_input);
        }
    }

    if (!rng) {
        if (sobolAllowed) {
            rng = new EGS_Sobol();
            rng_is_sobol = true;
        } else {
            rng = EGS_RandomGenerator::defaultRNG();
        }
    }

}

/*! set user requested percent threshold at which point voxel is considered totally covered (default 99.99)*/
void Options::setCoveredThreshold() {

    int err = input->getInput("total coverage threshold %", covered_threshold);
    if (err) {
        covered_threshold = 99.9;
    }

    if (covered_threshold > 1.){
        covered_threshold /= 100;
    }

}

EGS_Vector Options::getRandomPoint() {
    return bounds->getRandomPoint(rng);
}

void Options::surroundBounds(int n, EGS_Float distance, vector<EGS_Vector> &points, vector<EGS_Vector> &directions) {

    points.clear();
    directions.clear();
    if (half_size.empty()) {
        return;
    }

    string type = bounds->getObjectType();
    if (type != "sphere") {
        // the faces of the box, or the ends of the cylinder
        for (int a = type == "box" ? 0 : 2; a < 3; a++) {
            int b = (a + 1) % 3;
            int c = (a + 2) % 3;
            for (int i = 0; i < 2*n*n; i++) {
                EGS_Float fb = (2*(i % n) + 1.)/n - 1;
                EGS_Float fc = (2*(i/n % n) + 1.)/n - 1;
                if (type == "cylinder" && fb*fb + fc*fc > 1) {
                    continue;
                }
                EGS_Float side = i < n*n ? -1 : 1;
                EGS_Float x[3], u[3] = {0, 0, 0};
                x[a] = side*(half_size[a] + distance);
                x[b] = fb*half_size[b];
                x[c] = fc*half_size[c];
                u[a] = side;
                points.push_back(EGS_Vector(x[0], x[1], x[2]));
                directions.push_back(EGS_Vector(u[0], u[1], u[2]));
            }
        }
    }
    if (type != "box") {
        // the side of the cylinder, or the sphere
        for (int i = 0; i < 4*n*n; i++) {
            EGS_Float phi = 2*M_PI*(i % (4*n) + 0.5)/(4*n);
            EGS_Float fz = (2*(i/(4*n)) + 1.)/n - 1;
            EGS_Vector u(cos(phi), sin(phi), 0);
            EGS_Vector x;
            if (type == "cylinder") {
                x = u*(half_size[0] + distance) + EGS_Vector(0, 0, fz*half_size[2]);
            } else {
                u = u*sqrt(1 - fz*fz) + EGS_Vector(0, 0, fz);
                x = centre + u*(half_size[0] + distance);
            }
            points.push_back(x);
            directions.push_back(u);
        }
    }

    const EGS_AffineTransform *placement = bounds->getTransform();
    if (placement) {
        for (size_t i = 0; i < points.size(); i++) {
            placement->transform(points[i]);
            placement->rotate(directions[i]);
        }
    }
}

vector<EGS_Vector> Options::boundsCorners() {
    vector<EGS_Vector> corners;
    if (half_size.empty()) {
        return corners;
    }
    for (int i = 0; i < 8; i++) {
        EGS_Vector x(i & 1 ? half_size[0] : -half_size[0],
                     i & 2 ? half_size[1] : -half_size[1],
                     i & 4 ? half_size[2] : -half_size[2]);
        x += centre;
        if (bounds->getTransform()) {
            bounds->getTransform()->transform(x);
        }
        corners.push_back(x);
    }
    return corners;
}

EGS_Float Options::distanceOutside(EGS_Vector point) {
    if (bounds->getTransform()) {
        bounds->getTransform()->inverseTransform(point);
    }
    string type = bounds->getObjectType();
    if (type == "sphere") {
        return (point - centre).length() - half_size[0];
    }
    EGS_Float along_z = fabs(point.z) - half_size[2];
    if (type == "cylinder") {
        return max(sqrt(point.x*point.x + point.y*point.y) - half_size[0], along_z);
    }
    return max(max(fabs(point.x) - half_size[0], fabs(point.y) - half_size[1]), along_z);
}

void VolumeCorrector::setupOptions() {

    EGS_Input *source_cor_inp = input->takeInputItem("source volume correction");
    source_opts = new Options(source_cor_inp);
    if (source_cor_inp) {
        delete source_cor_inp;
    }


    EGS_Input *gen_cor_inp = input->takeInputItem("extra volume correction");
    gen_opts = new Options(gen_cor_inp, true);
    if (gen_cor_inp) {
        delete gen_cor_inp;
    }

    EGS_Input *file_cor_inp = input->takeInputItem("volume correction from file");

    if (file_cor_inp) {
        EGS_Input *ij;
        while ((ij = file_cor_inp->takeInputItem("phantom file"))) {

            vector<string> phant_file;
            ij->getInput("phantom file", phant_file);
            if (phant_file.size() != 2) {
                egsFatal("\nA 'phantom file' input has %d value(s). It needs two: the name of a phantom\n"
                         "and the path to a file with its volumes, which cannot contain spaces.\n",
                         (int)phant_file.size());
            }
            bool is_phantom = false;
            for (size_t p=0; p < phantoms.size(); p++) {
                is_phantom = is_phantom || phantoms[p]->geometry->getName() == phant_file[0];
            }
            if (!is_phantom) {
                egsFatal("\nThe 'phantom file' input for '%s': there is no phantom with that name.\n"
                         "The phantoms are the geometries listed in 'phantom geometries'.\n",
                         phant_file[0].c_str());
            }
            phantom_files[phant_file[0]] = egsExpandPath(phant_file[1]);

            delete ij;

        }

        delete file_cor_inp;
    }
}

// whether a point is within the extent of a phantom, or a phantom is at more
// than one position, for which that is not known
bool VolumeCorrector::isInPhantom(const EGS_Vector &point) {
    for (size_t p=0; p < phantoms.size(); p++) {
        if (!phantoms[p]->hasOnePosition() || phantoms[p]->regionAt(point) >= 0) {
            return true;
        }
    }
    return false;
}

void VolumeCorrector::warnExtraShapeOutside() {
    egsWarning("\nVolumeCorrector: the shape of the extra volume correction is outside of the\n"
               "phantoms, so the correction does not change any volume. The shape is in the\n"
               "coordinates of the simulation geometry: it does not follow a transformation of the\n"
               "geometry, and has to be moved with it.\n\n");
}

double VolumeCorrector::correctGeneralVolumes() {

    HitCounterT hit_counter;
    bool in_phantom = false;

    for (EGS_I64 i=0; i < gen_opts->npoints; i++) {

        EGS_Vector point = gen_opts->getRandomPoint();
        int global_reg = base_geom->isWhere(point);
        in_phantom = in_phantom || isInPhantom(point);

        // sources are left to the source volume correction when it has run:
        // counting them here as well would remove them twice
        if (sources_corrected && ginfo->isSource(global_reg)) {
            continue;
        }

        for (size_t pidx=0; pidx < phantoms.size(); pidx++) {
            bool phant_is_covered = !phantoms[pidx]->globalRegIsInPhant(global_reg);
            if (!phant_is_covered) {
                continue;
            }

            int phant_reg = phantoms[pidx]->regionAt(point);

            PhantRegT phant_and_reg(pidx, phant_reg);
            hit_counter[phant_and_reg] += 1;
        }

    }

    if (!in_phantom) {
        warnExtraShapeOutside();
    }

    // a point is counted at most once per region, so the squares are the hits
    applyVolumeCorrections(gen_opts, hit_counter, hit_counter, sources_corrected);

    return 0;

}

// General volume correction of a superposition run after the source volume
// correction, which knows the volume that each source takes from the phantom.
// Two kinds of objects are left to this correction:
//  - what covers the phantom with no source present, also where a source can
//    be, such as the lumen of a needle
//  - objects other than sources that are inscribed together with them, such as
//    a sleeve that moves with the source. What they take from the phantom is
//    added to the volume of their source.
double VolumeCorrector::correctGeneralVolumesSuperposition() {

    HitCounterT hit_counter;
    map<pair<PhantRegT, int>, EGS_I64> inscribed_hits; // by source location

    // in groups, because the sources that are present change
    const EGS_I64 group_size = 100000;
    vector<EGS_Vector> points;
    vector<int> regs_with_sources;
    bool in_phantom = false;

    for (EGS_I64 done=0; done < gen_opts->npoints; done += group_size) {

        source_switch->presentAll();
        points.clear();
        regs_with_sources.clear();
        for (EGS_I64 i=done; i < done + group_size && i < gen_opts->npoints; i++) {
            points.push_back(gen_opts->getRandomPoint());
            regs_with_sources.push_back(base_geom->isWhere(points.back()));
            in_phantom = in_phantom || isInPhantom(points.back());
        }

        source_switch->presentNone();
        for (size_t i=0; i < points.size(); i++) {
            int reg_without = base_geom->isWhere(points[i]);
            int reg_with = regs_with_sources[i];
            for (size_t pidx=0; pidx < phantoms.size(); pidx++) {
                bool covered = !phantoms[pidx]->globalRegIsInPhant(reg_without);
                bool inscribed = !covered && !ginfo->isSource(reg_with) &&
                                 !phantoms[pidx]->globalRegIsInPhant(reg_with);
                if (!covered && !inscribed) {
                    continue;
                }
                PhantRegT phant_and_reg(pidx, phantoms[pidx]->regionAt(points[i]));
                hit_counter[phant_and_reg] += 1;
                if (inscribed && phant_and_reg.second >= 0) {
                    inscribed_hits[make_pair(phant_and_reg, source_switch->locationOf(reg_with))] += 1;
                }
            }
        }
    }
    source_switch->presentAll();

    if (!in_phantom) {
        warnExtraShapeOutside();
    }

    // a point is counted at most once per region, so the squares are the hits
    applyVolumeCorrections(gen_opts, hit_counter, hit_counter, true);

    if (gen_opts->mode != ZERO_DOSE) {
        for (map<pair<PhantRegT, int>, EGS_I64>::const_iterator ih = inscribed_hits.begin(); ih != inscribed_hits.end(); ++ih) {
            double volume = gen_opts->bounds_volume*double(ih->second)/gen_opts->npoints;
            phantoms[ih->first.first.first]->setSourceVolume(ih->first.first.second, ih->first.second, volume);
        }
    }

    return 0;

}

// Voxel ray version of the general volume correction, for phantoms that are
// an EGS_XYZGeometry.
//
// The method, its uncertainty estimate and its validation are described in
// report CLRP-26-01 (M. J. P. Chamberland, The voxel ray method for volume
// correction in egs_brachy, Carleton Laboratory for Radiotherapy Physics,
// 2026). The steps below are those of section 3 of the report.
//
// Rays are traced through the simulation geometry along the voxel rows, in
// each of the three directions. The parts of a ray that are not in the
// phantom are covered, and the covered fraction of a voxel is the mean
// covered fraction of the rays through it. Compared to random points, the
// position along the ray is integrated exactly, one ray serves every voxel of
// its row, and every voxel gets exactly the same number of rays.
//
// The bounding box only selects the voxels to look at: a voxel it touches is
// corrected for everything that covers it, inside the box or not. Rays, voxels
// and box are all in the coordinates of the phantom; only the tracing is in those
// of the simulation geometry, which differ when a geometry that holds the
// phantom is transformed. Sources
// count as covering a voxel unless the source volume correction has run, in
// which case they are left to it.
//
//   1. A coarse pass (`rays per voxel edge`^2 rays per voxel row, along each
//      axis) classifies the voxels the bounding box touches as not covered,
//      fully covered or partly covered. An isolated object that fits between
//      the rays of all three axes can be missed here: one smaller than about
//      a voxel divided by `rays per voxel edge` in every dimension, or a wire
//      thinner than about a voxel divided by the square of it. The partly
//      covered set is grown by one voxel in every direction, so that a voxel
//      only just cut by a surface is not missed.
//   2. Fully covered voxels get a corrected volume of zero.
//   3. Rows holding partly covered voxels are traced again, along each axis,
//      with `ray subsets` grids of `rays per voxel edge`^2 rays each. Every
//      grid has its own random offset. A ray only spans the stretch of the
//      row between its first and last partly covered voxel.
//
// Parallel rays do poorly where the surface of the covering object is close
// to parallel to them, so the three directions are combined with weights that
// favour the direction that resolves a voxel best. The uncertainty is the
// standard error over the subsets of each direction, and what the rays may
// not have resolved, added in quadrature.
namespace {

const int RAY_MAX_SUBSETS = 8;

struct VoxRayStats {
    // per direction and subset: sum of the covered fraction of each ray's
    // path through the voxel, and of its square
    float sub[3][RAY_MAX_SUBSETS];
    float sub2[3][RAY_MAX_SUBSETS];
    VoxRayStats() {
        for (int a = 0; a < 3; a++) {
            for (int k = 0; k < RAY_MAX_SUBSETS; k++) {
                sub[a][k] = 0;
                sub2[a][k] = 0;
            }
        }
    }
};

// Covered fraction that n rays of one direction may have failed to resolve,
// given the sum of their covered fractions. Rays that all found the voxel
// empty, or all found it full, say nothing about a feature thinner than
// their spacing, so they are trusted to one ray in n only.
double voxUnresolved(double sum, double n) {
    bool blind = sum < 1E-6 || sum > n*(1. - 1E-6);
    return (blind ? 1. : 0.25)/n;
}

// Variance of the covered fraction from n rays of one direction if the rays
// were independent. This is far too large for a low discrepancy pattern, but
// it ranks the directions correctly, so it is only used to weight them.
double voxWeightVariance(double sum, double sum2, double n) {
    double f = sum/n;
    double u = voxUnresolved(sum, n);
    return max(0., sum2/n - f*f)/n + u*u;
}

// Trace the simulation geometry along a ray and collect the parts of it,
// as distances from the origin, that are not in the phantom. With
// skip_sources_of set, the parts of the ray in a source are not collected
// either: they are left to the source volume correction. With regions set,
// there is one interval for each step, and its region is stored there.
// Returns false if the ray was abandoned after repeated zero length steps.
bool traceCovered(EGS_BaseGeometry *geom, EB_Phantom *phantom, const EGS_Vector &origin,
                  const EGS_Vector &u, EGS_Float length, GeomInfo *skip_sources_of,
                  vector<pair<EGS_Float, EGS_Float> > &intervals, vector<int> *regions=0) {

    const EGS_Float eps = 1E-10;
    const int max_zero_steps = 100;

    intervals.clear();
    if (regions) {
        regions->clear();
    }
    EGS_Vector x(origin);
    int ireg = geom->isWhere(x);
    EGS_Float s = 0;
    int zero_steps = 0;
    while (s < length) {
        EGS_Float t_max = length - s;
        EGS_Float t = t_max;
        int inew = geom->howfar(ireg, x, u, t);
        bool at_end = t >= t_max;
        if (at_end) {
            t = t_max;
        }
        if (t < eps) {
            if (++zero_steps > max_zero_steps) {
                return false;
            }
        } else {
            zero_steps = 0;
        }
        bool covered = !phantom->globalRegIsInPhant(ireg) &&
                       !(skip_sources_of && skip_sources_of->isSource(ireg));
        if (covered && t > 0) {
            if (!regions && !intervals.empty() && intervals.back().second >= s) {
                intervals.back().second = s + t;
            } else {
                intervals.push_back(pair<EGS_Float, EGS_Float>(s, s + t));
                if (regions) {
                    regions->push_back(ireg);
                }
            }
        }
        if (at_end) {
            break;
        }
        s += t;
        x = origin + u*s;
        ireg = inew;
    }
    return true;
}

// part of a ray in an object that is inscribed together with a source
struct InscribedPart {
    EGS_Float s0, s1;
    int location; // of the source
    InscribedPart(EGS_Float start, EGS_Float end, int loc) : s0(start), s1(end), location(loc) {}
};

// traceCovered for a superposition run after the source volume correction: the
// parts that are not in the phantom with no source present, and those in an
// object other than a source that is inscribed together with the sources (see
// correctGeneralVolumesSuperposition). The latter are also listed on their own.
bool traceCoveredSuperposition(EGS_BaseGeometry *geom, EB_Phantom *phantom, const EGS_Vector &origin,
                               const EGS_Vector &u, EGS_Float length, GeomInfo *ginfo, SourceSwitch *sources,
                               vector<pair<EGS_Float, EGS_Float> > &intervals, vector<InscribedPart> &inscribed) {

    vector<pair<EGS_Float, EGS_Float> > with_sources, without;
    vector<int> regions;
    inscribed.clear();
    sources->presentAll();
    if (!traceCovered(geom, phantom, origin, u, length, ginfo, with_sources, &regions)) {
        return false;
    }
    sources->presentNone();
    if (!traceCovered(geom, phantom, origin, u, length, 0, without)) {
        return false;
    }

    // what is only covered with the sources present
    for (size_t i = 0; i < with_sources.size(); i++) {
        EGS_Float s0 = with_sources[i].first, s1 = with_sources[i].second;
        int location = sources->locationOf(regions[i]);
        for (size_t j = 0; j < without.size() && without[j].first < s1; j++) {
            if (without[j].second <= s0) {
                continue;
            }
            if (without[j].first > s0) {
                inscribed.push_back(InscribedPart(s0, without[j].first, location));
            }
            s0 = without[j].second;
        }
        if (s1 > s0) {
            inscribed.push_back(InscribedPart(s0, s1, location));
        }
    }

    intervals = without;
    if (!inscribed.empty()) {
        for (size_t i = 0; i < inscribed.size(); i++) {
            intervals.push_back(pair<EGS_Float, EGS_Float>(inscribed[i].s0, inscribed[i].s1));
        }
        sort(intervals.begin(), intervals.end());
    }
    return true;
}

// length of [s0, s1] inside the (sorted) intervals; iv is advanced past the
// intervals that end before s0, for use with increasing s0
EGS_Float coveredLength(const vector<pair<EGS_Float, EGS_Float> > &intervals, size_t &iv,
                        EGS_Float s0, EGS_Float s1) {
    while (iv < intervals.size() && intervals[iv].second <= s0) {
        iv++;
    }
    EGS_Float c = 0;
    for (size_t j = iv; j < intervals.size() && intervals[j].first < s1; j++) {
        c += min(s1, intervals[j].second) - max(s0, intervals[j].first);
    }
    return c;
}

}

bool VolumeCorrector::phantomsAreXYZ() {
    for (size_t pidx = 0; pidx < phantoms.size(); pidx++) {
        if (phantoms[pidx]->geometry->getType() != "EGS_XYZGeometry") {
            return false;
        }
    }
    return true;
}

double VolumeCorrector::correctGeneralVolumesVoxelRays() {

    Options *opts = gen_opts;

    const int nsub = max(2, min(RAY_MAX_SUBSETS, opts->ray_subsets));
    const int kray = max(2, opts->rays_per_edge);
    const double nray_vox = (double)nsub*kray*kray;   // rays per voxel and direction
    const EGS_Float tol = 1E-9;

    const EGS_AffineTransform *T = opts->getBoundsTransform();
    EGS_RandomGenerator *rng = opts->getRayRNG();

    bool zero_dose = opts->mode == ZERO_DOSE;

    // sources are left to the source volume correction when it has run, as
    // for random points: the rays do not count them, and what the rays find
    // is taken off the volume the source correction left
    GeomInfo *skip_sources_of = sources_corrected ? ginfo : 0;
    bool superposition = source_switch && sources_corrected;
    vector<InscribedPart> inscribed;

    double total_covered = 0;
    bool in_phantom = false;
    EGS_I64 nrays_total = 0;
    EGS_I64 n_stuck = 0;
    vector<pair<EGS_Float, EGS_Float> > intervals;

    for (size_t pidx = 0; pidx < phantoms.size(); pidx++) {

        EB_Phantom *phantom = phantoms[pidx];
        EGS_BaseGeometry *pgeom = phantom->geometry;

        const EGS_AffineTransform &to_sim = phantom->toSimulation();
        // the shape can be at one of the other positions of the phantom
        in_phantom = in_phantom || !phantom->hasOnePosition();

        // voxel boundaries
        vector<EGS_Float> pl[3];
        int nvox[3];
        for (int d = 0; d < 3; d++) {
            nvox[d] = pgeom->getNRegDir(d);
            for (int i = 0; i <= nvox[d]; i++) {
                pl[d].push_back(pgeom->getBound(d, i));
            }
        }

        // range of voxels touched by the box around the bounding shape
        EGS_Float bmin[3] = {1E30, 1E30, 1E30}, bmax[3] = {-1E30, -1E30, -1E30};
        for (int c = 0; c < 8; c++) {
            EGS_Vector corner(0.5*opts->box_ax*((c & 1) ? 1 : -1),
                              0.5*opts->box_ay*((c & 2) ? 1 : -1),
                              0.5*opts->box_az*((c & 4) ? 1 : -1));
            if (T) {
                T->transform(corner);
            }
            to_sim.inverseTransform(corner);
            EGS_Float xc[3] = {corner.x, corner.y, corner.z};
            for (int d = 0; d < 3; d++) {
                bmin[d] = min(bmin[d], xc[d]);
                bmax[d] = max(bmax[d], xc[d]);
            }
        }
        int lo[3], hi[3], nc[3];
        bool empty = false;
        for (int d = 0; d < 3; d++) {
            lo[d] = 0;
            while (lo[d] < nvox[d] && pl[d][lo[d] + 1] <= bmin[d]) {
                lo[d]++;
            }
            hi[d] = nvox[d] - 1;
            while (hi[d] >= 0 && pl[d][hi[d]] >= bmax[d]) {
                hi[d]--;
            }
            nc[d] = hi[d] - lo[d] + 1;
            if (nc[d] <= 0) {
                empty = true;
            }
        }
        if (empty) {
            continue;
        }
        in_phantom = true;

        size_t ncell = (size_t)nc[0]*nc[1]*nc[2];
        // index of a voxel within the candidate range, from its indices
#define EB_VCELL(i0, i1, i2) ((size_t)((i0) - lo[0]) + (size_t)nc[0]*(((i1) - lo[1]) + (size_t)nc[1]*((i2) - lo[2])))

        // 1. coarse classification
        //    bit 1: a ray found the voxel not covered, bit 2: fully covered,
        //    bit 4: partly covered
        vector<unsigned char> flags(ncell, 0);

        for (int w = 0; w < 3; w++) {
            int a = (w + 1) % 3;
            int b = (w + 2) % 3;
            EGS_Float udir[3] = {0, 0, 0};
            udir[w] = 1;
            EGS_Vector u(udir[0], udir[1], udir[2]);
            to_sim.rotate(u);

            EGS_Float pad0 = 0.5*(pl[w][lo[w] + 1] - pl[w][lo[w]]);
            EGS_Float pad1 = 0.5*(pl[w][hi[w] + 1] - pl[w][hi[w]]);
            EGS_Float start = pl[w][lo[w]] - pad0;
            EGS_Float length = pl[w][hi[w] + 1] + pad1 - start;

            int idx[3];
            for (idx[a] = lo[a]; idx[a] <= hi[a]; idx[a]++) {
                for (idx[b] = lo[b]; idx[b] <= hi[b]; idx[b]++) {
                    for (int ca = 0; ca < kray; ca++) {
                        for (int cb = 0; cb < kray; cb++) {
                            int m = ca*kray + cb;
                            double fa = 0.5 + m*0.7548776662466927;
                            double fb = 0.5 + m*0.5698402909980532;
                            EGS_Float xo[3];
                            xo[a] = pl[a][idx[a]] + (fa - floor(fa))*(pl[a][idx[a] + 1] - pl[a][idx[a]]);
                            xo[b] = pl[b][idx[b]] + (fb - floor(fb))*(pl[b][idx[b] + 1] - pl[b][idx[b]]);
                            xo[w] = start;
                            EGS_Vector origin(xo[0], xo[1], xo[2]);
                            to_sim.transform(origin);
                            nrays_total++;
                            bool traced = superposition ?
                                          traceCoveredSuperposition(base_geom, phantom, origin, u, length, ginfo,
                                                  source_switch, intervals, inscribed) :
                                          traceCovered(base_geom, phantom, origin, u, length, skip_sources_of, intervals);
                            if (!traced) {
                                n_stuck++;
                                continue;
                            }
                            size_t iv = 0;
                            for (idx[w] = lo[w]; idx[w] <= hi[w]; idx[w]++) {
                                EGS_Float s0 = pl[w][idx[w]] - start;
                                EGS_Float s1 = pl[w][idx[w] + 1] - start;
                                EGS_Float c = coveredLength(intervals, iv, s0, s1);
                                unsigned char f = c <= tol ? 1 : (c >= s1 - s0 - tol ? 2 : 4);
                                for (size_t k = 0; k < inscribed.size() && f == 2; k++) {
                                    // not covered while that source is absent
                                    if (inscribed[k].s1 > s0 && inscribed[k].s0 < s1) {
                                        f = 4;
                                    }
                                }
                                flags[EB_VCELL(idx[0], idx[1], idx[2])] |= f;
                            }
                        }
                    }
                }
            }
        }

        // partly covered voxels, grown by one voxel in every direction
        vector<int> stat_index(ncell, -1);
        int nboundary = 0;
        for (int i2 = lo[2]; i2 <= hi[2]; i2++) {
            for (int i1 = lo[1]; i1 <= hi[1]; i1++) {
                for (int i0 = lo[0]; i0 <= hi[0]; i0++) {
                    bool near_boundary = false;
                    for (int d2 = max(lo[2], i2 - 1); d2 <= min(hi[2], i2 + 1) && !near_boundary; d2++) {
                        for (int d1 = max(lo[1], i1 - 1); d1 <= min(hi[1], i1 + 1) && !near_boundary; d1++) {
                            for (int d0 = max(lo[0], i0 - 1); d0 <= min(hi[0], i0 + 1) && !near_boundary; d0++) {
                                unsigned char f = flags[EB_VCELL(d0, d1, d2)];
                                near_boundary = (f & 4) || f == 3;
                            }
                        }
                    }
                    if (near_boundary) {
                        stat_index[EB_VCELL(i0, i1, i2)] = nboundary++;
                    }
                }
            }
        }

        // 2. fully covered voxels
        for (int i2 = lo[2]; i2 <= hi[2]; i2++) {
            for (int i1 = lo[1]; i1 <= hi[1]; i1++) {
                for (int i0 = lo[0]; i0 <= hi[0]; i0++) {
                    size_t cell = EB_VCELL(i0, i1, i2);
                    if (flags[cell] == 2 && stat_index[cell] < 0) {
                        int reg = i0 + nvox[0]*(i1 + nvox[1]*i2);
                        total_covered += phantom->getUncorrectedVolume(reg);
                        phantom->setCorrectedVolume(reg, 0, 0);
                    }
                }
            }
        }

        // 3. refine the partly covered voxels
        vector<VoxRayStats> stats(nboundary);
        // sum of the fractions covered by objects inscribed with a source, by
        // voxel and source location, for each direction
        map<pair<int, int>, vector<double> > inscribed_sums;

        for (int w = 0; w < 3; w++) {
            int a = (w + 1) % 3;
            int b = (w + 2) % 3;
            EGS_Float udir[3] = {0, 0, 0};
            udir[w] = 1;
            EGS_Vector u(udir[0], udir[1], udir[2]);
            to_sim.rotate(u);

            int idx[3];
            for (idx[a] = lo[a]; idx[a] <= hi[a]; idx[a]++) {
                for (idx[b] = lo[b]; idx[b] <= hi[b]; idx[b]++) {

                    // first and last partly covered voxel of this row
                    int first = -1, last = -1;
                    for (idx[w] = lo[w]; idx[w] <= hi[w]; idx[w]++) {
                        if (stat_index[EB_VCELL(idx[0], idx[1], idx[2])] >= 0) {
                            if (first < 0) {
                                first = idx[w];
                            }
                            last = idx[w];
                        }
                    }
                    if (first < 0) {
                        continue;
                    }

                    EGS_Float pad0 = 0.5*(pl[w][first + 1] - pl[w][first]);
                    EGS_Float pad1 = 0.5*(pl[w][last + 1] - pl[w][last]);
                    EGS_Float start = pl[w][first] - pad0;
                    EGS_Float length = pl[w][last + 1] + pad1 - start;
                    EGS_Float wa = pl[a][idx[a] + 1] - pl[a][idx[a]];
                    EGS_Float wb = pl[b][idx[b] + 1] - pl[b][idx[b]];

                    for (int k = 0; k < nsub; k++) {
                        double shift_a = rng->getUniform();
                        double shift_b = rng->getUniform();
                        for (int ja = 0; ja < kray; ja++) {
                            for (int jb = 0; jb < kray; jb++) {
                                // shifted R2 low discrepancy sequence: unlike a
                                // regular grid, all rays differ in both coordinates,
                                // which matters for surfaces lined up with the voxels
                                int m = ja*kray + jb;
                                double fa = shift_a + m*0.7548776662466927;
                                double fb = shift_b + m*0.5698402909980532;
                                EGS_Float xo[3];
                                xo[a] = pl[a][idx[a]] + wa*(fa - floor(fa));
                                xo[b] = pl[b][idx[b]] + wb*(fb - floor(fb));
                                xo[w] = start;
                                nrays_total++;
                                // a ray that can not be traced is tried again
                                // from a slightly different position
                                bool traced = false;
                                for (int attempt = 0; attempt < 4 && !traced; attempt++) {
                                    EGS_Vector origin(xo[0], xo[1], xo[2]);
                                    to_sim.transform(origin);
                                    traced = superposition ?
                                             traceCoveredSuperposition(base_geom, phantom, origin, u, length, ginfo,
                                                     source_switch, intervals, inscribed) :
                                             traceCovered(base_geom, phantom, origin, u, length, skip_sources_of, intervals);
                                    xo[a] += 1E-7*wa;
                                    xo[b] -= 1E-7*wb;
                                }
                                if (!traced) {
                                    n_stuck++;
                                    continue;
                                }
                                size_t iv = 0;
                                for (idx[w] = first; idx[w] <= last; idx[w]++) {
                                    int si = stat_index[EB_VCELL(idx[0], idx[1], idx[2])];
                                    if (si < 0) {
                                        continue;
                                    }
                                    EGS_Float s0 = pl[w][idx[w]] - start;
                                    EGS_Float s1 = pl[w][idx[w] + 1] - start;
                                    // fraction of the voxel length that is covered
                                    double c = coveredLength(intervals, iv, s0, s1)/(s1 - s0);
                                    c = c < 1E-9 ? 0 : (c > 1. - 1E-9 ? 1 : c);
                                    VoxRayStats &st = stats[si];
                                    st.sub[w][k] += c;
                                    st.sub2[w][k] += c*c;
                                    for (size_t p = 0; p < inscribed.size(); p++) {
                                        EGS_Float in_voxel = min(s1, inscribed[p].s1) - max(s0, inscribed[p].s0);
                                        if (in_voxel > 0) {
                                            vector<double> &sums = inscribed_sums[make_pair(si, inscribed[p].location)];
                                            sums.resize(3, 0.);
                                            sums[w] += in_voxel/(s1 - s0);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // combine the three directions
        for (int i2 = lo[2]; i2 <= hi[2]; i2++) {
            for (int i1 = lo[1]; i1 <= hi[1]; i1++) {
                for (int i0 = lo[0]; i0 <= hi[0]; i0++) {
                    int si = stat_index[EB_VCELL(i0, i1, i2)];
                    if (si < 0) {
                        continue;
                    }
                    const VoxRayStats &st = stats[si];

                    // The estimate of each subset is a weighted mean over the
                    // three directions, with weights from the rays of the other
                    // subsets. Weights taken from the same rays as the values
                    // they multiply would favour a direction whose rays happened
                    // to miss a thin feature, and bias the result.
                    const double nk = (double)kray*kray;
                    double tot[3], tot2[3];
                    for (int w = 0; w < 3; w++) {
                        tot[w] = 0;
                        tot2[w] = 0;
                        for (int k = 0; k < nsub; k++) {
                            tot[w] += st.sub[w][k];
                            tot2[w] += st.sub2[w][k];
                        }
                    }
                    double frac = 0;
                    double share[3] = {0, 0, 0};
                    for (int k = 0; k < nsub; k++) {
                        double wgt[3], sum_w = 0;
                        for (int w = 0; w < 3; w++) {
                            wgt[w] = 1./voxWeightVariance(tot[w] - st.sub[w][k], tot2[w] - st.sub2[w][k],
                                                          (nsub - 1)*nk);
                            sum_w += wgt[w];
                        }
                        for (int w = 0; w < 3; w++) {
                            frac += wgt[w]/sum_w*st.sub[w][k]/nk;
                            share[w] += wgt[w]/sum_w/nsub;
                        }
                    }
                    frac /= nsub;
                    if (frac <= 0) {
                        continue;
                    }

                    // Uncertainty: for each direction on its own, the standard
                    // error over the subsets and what the rays may not have
                    // resolved, added in quadrature with the mean weights. The
                    // directions use independent random offsets, so taking the
                    // spread of the combined subset values instead would only
                    // add noise from chance correlations between directions.
                    double var_sum = 0;
                    for (int w = 0; w < 3; w++) {
                        double mean = tot[w]/nray_vox;
                        double sub_sum2 = 0;
                        for (int k = 0; k < nsub; k++) {
                            double f = st.sub[w][k]/nk;
                            sub_sum2 += (f - mean)*(f - mean);
                        }
                        double var = sub_sum2/nsub/(nsub - 1);
                        double unresolved = voxUnresolved(tot[w], nray_vox);
                        var_sum += share[w]*share[w]*(var + unresolved*unresolved);
                    }
                    double frac_unc = sqrt(var_sum);

                    int reg = i0 + nvox[0]*(i1 + nvox[1]*i2);
                    double reg_vol = phantom->getUncorrectedVolume(reg);
                    total_covered += frac*reg_vol;

                    double corrected_vol = reg_vol*(1. - frac);
                    double vol_left = corrected_vol;

                    // volume and absolute uncertainty left by the source
                    // volume correction
                    double prev_abs_unc = 0;
                    if (sources_corrected && phantom->hasVolCor(reg)) {
                        double prev_vol = phantom->getCorrectedVolume(reg);
                        prev_abs_unc = phantom->getVolumeUncertainty(reg)*prev_vol;
                        corrected_vol = prev_vol - frac*reg_vol;
                        vol_left = phantom->getVolumeLeft(reg) - frac*reg_vol;
                    }

                    double unc = 0;
                    double abs_unc = frac_unc*reg_vol;
                    phantom->setExtraUncertainty(reg, abs_unc);
                    bool voxel_covered = corrected_vol / reg_vol <= (1. - opts->covered_threshold);
                    if (voxel_covered || zero_dose) {
                        corrected_vol = 0;
                    } else {
                        unc = sqrt(abs_unc*abs_unc + prev_abs_unc*prev_abs_unc)/corrected_vol;
                    }
                    if (zero_dose) {
                        phantom->setGivenVolume(reg, 0, 0);
                    } else {
                        phantom->setCorrectedVolume(reg, corrected_vol, unc);
                        phantom->setVolumeLeft(reg, vol_left);
                        map<pair<int, int>, vector<double> >::const_iterator is = inscribed_sums.lower_bound(make_pair(si, -1));
                        for (; is != inscribed_sums.end() && is->first.first == si; ++is) {
                            double covered = 0;
                            for (int w = 0; w < 3; w++) {
                                covered += share[w]*is->second[w]/nray_vox;
                            }
                            phantom->setSourceVolume(reg, is->first.second, covered*reg_vol);
                        }
                    }
                }
            }
        }
#undef EB_VCELL
    }

    if (superposition) {
        source_switch->presentAll();
    }

    if (!in_phantom) {
        warnExtraShapeOutside();
    }

    opts->npoints = nrays_total;
    if (n_stuck > 0) {
        egsWarning("VolumeCorrector::correctGeneralVolumesVoxelRays: %lld rays could not be traced after "
                   "repeated zero length steps and count as not covered\n", (long long)n_stuck);
    }

    return total_covered;
}


// How far a point is outside the shape of the source volume correction, placed
// at the source locations: the smallest distance for any of them. In a
// superposition run only the source at the first location is present.
EGS_Float VolumeCorrector::distanceOutsideShapes(const EGS_Vector &point) {
    EGS_Float nearest = 0;
    size_t nshapes = source_switch ? 1 : transforms.size();
    for (size_t i = 0; i < nshapes; i++) {
        EGS_Vector x(point);
        transforms[i]->inverseTransform(x);
        EGS_Float distance = source_opts->distanceOutside(x);
        if (i == 0 || distance < nearest) {
            nearest = distance;
        }
        if (nearest <= 0) {
            break;
        }
    }
    return nearest;
}

bool VolumeCorrector::getSourceCylinder(EGS_Float &radius, EGS_Float &zmin, EGS_Float &zmax) {

    if (!sources_in_shape || transforms.empty()) {
        return false;
    }
    const EGS_Float margin = 1E-3; // cm, more than the tolerance of checkSourcesInShape
    vector<EGS_Vector> corners = source_opts->boundsCorners();
    radius = 0;
    zmin = veryFar;
    zmax = -veryFar;
    for (size_t i = 0; i < corners.size(); i++) {
        EGS_Vector x(corners[i]);
        transforms[0]->transform(x);
        radius = max(radius, (EGS_Float)sqrt(x.x*x.x + x.y*x.y));
        zmin = min(zmin, x.z);
        zmax = max(zmax, x.z);
    }
    radius += margin;
    zmin -= margin;
    zmax += margin;
    return !corners.empty();
}

// The source volume correction only samples points in its shape, so it leaves
// out any part of the source geometries outside of it. Warn if there is one:
// look at points all around the shape at the first source location, and follow
// rays from there away from the shape, for parts that do not touch it.
void VolumeCorrector::checkSourcesInShape() {

    const int points_per_side = 64;
    const int points_per_ray = 7; // not a divisor of points_per_side, to spread the rays
    const int max_zero_steps = 100;
    const EGS_Float tolerance = 1E-5; // cm

    vector<EGS_Vector> points, directions;
    source_opts->surroundBounds(points_per_side, tolerance, points, directions);

    if (source_switch) {
        source_switch->presentOnly(0);
    }

    map<string, EGS_Float> outside; // distances, by source geometry
    for (size_t i = 0; i < points.size(); i++) {

        EGS_Vector x(points[i]), u(directions[i]);
        base_transform->transform(x);
        base_transform->rotate(u);

        int ireg = base_geom->isWhere(x);
        if (i % points_per_ray != 0 && !ginfo->isSource(ireg)) {
            continue;
        }
        int zero_steps = 0; // a ray that is stuck is given up
        while (ireg >= 0 && zero_steps < max_zero_steps) {
            EGS_Float t = veryFar;
            int inew = base_geom->howfar(ireg, x, u, t);
            zero_steps = t < 1E-10 ? zero_steps + 1 : 0;
            EGS_Vector end = t < veryFar ? x + u*t : x;
            if (ginfo->isSource(ireg)) {
                EGS_Float distance = max(distanceOutsideShapes(x), distanceOutsideShapes(end));
                if (distance > 0.5*tolerance) {
                    EGS_Float &farthest = outside[ginfo->sourceName(ireg)];
                    farthest = max(farthest, distance);
                }
            }
            if (t >= veryFar) {
                break;
            }
            x = end;
            ireg = inew;
        }
    }

    if (outside.empty()) {
        sources_in_shape = !points.empty();
        return;
    }
    string parts;
    for (map<string, EGS_Float>::const_iterator part = outside.begin(); part != outside.end(); ++part) {
        char distance[32];
        snprintf(distance, sizeof(distance), "%.2G", part->second);
        parts += "    '" + part->first + "', up to " + distance + " cm outside\n";
    }
    egsWarning("\nVolumeCorrector: the shape of the source volume correction does not hold all of the\n"
               "source geometries:\n%s"
               "The source volume correction leaves out what is outside its shape. The voxels that\n"
               "hold these parts keep too large a volume, and their dose is too low. Use a shape\n"
               "that holds everything listed in 'source geometries'.\n\n", parts.c_str());
}


// source specific MC volume calculation
//
// Works by generating random points within the sources boundary shape and
// then, if the point is within the source, transforming each point to
// all the sources locations and checking which phantom region the point lands in.
// The volume of a region occupied by a source then is the bounding shape volume
// times the fraction of points landing in the source. The volume of the region
// then is the uncorrected volume minus the volume occupied by source
//     Vcor(reg) = V(reg) - V_source(reg)
//               = V(reg) - V_b * n_points_in_source(reg)/n_total
//
// where V_b is volume of bounding shape
//
// In a superposition run one source is present at a time. When it is not
// there, the space that it takes up is filled by what is around it: the
// phantom, or another object, such as the lumen of a needle. Only the space
// that the phantom fills belongs to the region while the source is absent.
// This volume is recorded for each source location. The general correction
// then leaves out the sources and looks at what is there without them, so that
//     Vcor(reg) = V(reg) - V_other_objects(reg) - sum over sources of V_source(reg)
// and adding the V_source of all absent sources gives the volume of the region
// while one source is present.
double VolumeCorrector::correctPhantomVolumesForSources() {

    EGS_Vector point;

    HitCounterT hit_counter;
    HitCounterT sq_counter;
    vector<PhantRegT> point_regs;
    EGS_I64 n_in_source = 0;
    // the points in each region by source location, for superposition runs,
    // in which one source is present at a time
    map<pair<PhantRegT, int>, EGS_I64> source_hits;

    // Without a general correction, and in the zero dose mode, the corrected
    // volume has the whole volume of the sources taken off, as in other runs
    bool zero_dose = source_opts->mode == ZERO_DOSE;
    bool general_follows = gen_opts->mode != NO_CORRECTION && gen_opts->valid;
    bool only_in_phantom = source_switch && general_follows && !zero_dose;

    // The points are handled in groups, because the sources that are present
    // change between the two steps below
    const EGS_I64 group_size = 100000;
    vector<EGS_Vector> in_source;

    checkSourcesInShape();

    for (EGS_I64 done=0; done < source_opts->npoints; done += group_size) {

        // 1. points in the source at the first location
        if (source_switch) {
            source_switch->presentOnly(0);
        }
        in_source.clear();
        for (EGS_I64 i=done; i < done + group_size && i < source_opts->npoints; i++) {
            point = source_opts->getRandomPoint();
            base_transform->transform(point);

            int ir = base_geom->isWhere(point);
            if (!ginfo->isSource(ir)) {
                continue;
            }
            base_transform_inv->transform(point);
            in_source.push_back(point);
        }
        n_in_source += in_source.size();

        // 2. the regions they are in at every location
        if (source_switch) {
            source_switch->presentNone();
        }
        for (size_t i = 0; i < in_source.size(); i++) {

            // regions this point lands in, once per source location
            point_regs.clear();

            for (size_t sidx = 0; sidx < transforms.size();  sidx++) {

                EGS_Vector transformed(in_source[i]);
                transforms[sidx]->transform(transformed);
                int reg_without_source = source_switch ? base_geom->isWhere(transformed) : -1;

                for (size_t phant= 0; phant<phantoms.size(); phant++) {
                    int reg = phantoms[phant]->regionAt(transformed);
                    if (reg < 0) {
                        continue;
                    }
                    bool fills_phantom = source_switch && phantoms[phant]->globalRegIsInPhant(reg_without_source);
                    if (fills_phantom && !zero_dose) {
                        source_hits[make_pair(PhantRegT(phant, reg), (int)sidx)] += 1;
                    }
                    if (fills_phantom || !only_in_phantom) {
                        point_regs.push_back(PhantRegT(phant, reg));
                    }
                }
            }

            // One point can land in the same region at several source
            // locations. The points are independent but those copies are not,
            // so the sum of squares of the per point counts is kept for the
            // uncertainty.
            sort(point_regs.begin(), point_regs.end());
            for (size_t i0 = 0; i0 < point_regs.size();) {
                size_t i1 = i0;
                while (i1 < point_regs.size() && point_regs[i1] == point_regs[i0]) {
                    i1++;
                }
                EGS_I64 count = i1 - i0;
                hit_counter[point_regs[i0]] += count;
                sq_counter[point_regs[i0]] += count*count;
                i0 = i1;
            }
        }
    }
    if (source_switch) {
        source_switch->presentAll();
    }

    if (n_in_source == 0) {
        egsWarning("\nVolumeCorrector: no random point of the source volume correction is in a source\n"
                   "geometry, so the volumes of the sources are not taken off those of the voxels.\n"
                   "The shape has to hold a source at the origin: egs_brachy applies the source\n"
                   "transformations to it. If the geometry is transformed, the shape stays as it is, and\n"
                   "the sources need the same transformation in a 'source coordinate transform' block.\n\n");
    }

    applyVolumeCorrections(source_opts, hit_counter, sq_counter);

    if (source_switch) {
        for (size_t phant = 0; phant < phantoms.size(); phant++) {
            phantoms[phant]->sourceVolumesKnown(1. - source_opts->covered_threshold);
        }
    }
    for (map<pair<PhantRegT, int>, EGS_I64>::const_iterator sh = source_hits.begin(); sh != source_hits.end(); ++sh) {
        double fraction = double(sh->second)/source_opts->npoints;
        double volume = source_opts->bounds_volume*fraction;
        double unc = source_opts->bounds_volume*sqrt(fraction*(1. - fraction)/source_opts->npoints);
        phantoms[sh->first.first.first]->setSourceVolume(sh->first.first.second, sh->first.second, volume, unc);
    }

    return source_opts->bounds_volume*(double)n_in_source/source_opts->npoints;

}

// With add_to_existing the volume found here is taken off the volume a
// previous correction left for the region, and the uncertainties of the two
// corrections are combined. Without it the region volume is corrected from
// its nominal value and any previous correction is replaced.
//
// The volume removed from a region is V_b times the mean over the points of
// the number of times a point landed in the region, so its variance is
// V_b^2 * (<c^2> - <c>^2) / n_total, with sq_counter holding the sum of c^2.
void VolumeCorrector::applyVolumeCorrections(Options *opts, HitCounterT hit_counter, const HitCounterT &sq_counter, bool add_to_existing) {

    bool zero_dose = opts->mode == ZERO_DOSE;
    double bounds_vol = opts->bounds_volume;
    double npoints =  opts->npoints;

    for (HitCounterT::iterator hi = hit_counter.begin(); hi != hit_counter.end(); hi++) {

        int phant_idx = hi->first.first;
        int phant_reg = hi->first.second;
        if (phant_reg < 0) {
            continue;
        }
        EGS_I64 hits = hi->second;
        HitCounterT::const_iterator sq = sq_counter.find(hi->first);
        double sq_hits = sq != sq_counter.end() ? double(sq->second) : double(hits);
        double reg_vol = phantoms[phant_idx]->getUncorrectedVolume(phant_reg);
        if (reg_vol < 0) {
            // not known: the input must give the volume, which is used as given
            continue;
        }
        double corrected_vol = reg_vol - bounds_vol*double(hits)/npoints;
        double vol_left = corrected_vol;
        double unc;

        // volume and absolute uncertainty left by a previous correction
        double prev_abs_unc = 0;
        if (add_to_existing && phantoms[phant_idx]->hasVolCor(phant_reg)) {
            double prev_vol = phantoms[phant_idx]->getCorrectedVolume(phant_reg);
            prev_abs_unc = phantoms[phant_idx]->getVolumeUncertainty(phant_reg)*prev_vol;
            corrected_vol = prev_vol - bounds_vol*double(hits)/npoints;
            vol_left = phantoms[phant_idx]->getVolumeLeft(phant_reg) - bounds_vol*double(hits)/npoints;
        }

        double mean_hits = hits/npoints;
        double var_hits = max(0., sq_hits/npoints - mean_hits*mean_hits);
        if (opts == gen_opts) {
            phantoms[phant_idx]->setExtraUncertainty(phant_reg, bounds_vol*sqrt(var_hits/npoints));
        }

        /* consider a voxel coverd if corrected vol is 0.1% (default) or less of nominal volume */
        bool voxel_covered = corrected_vol / reg_vol <= (1. - opts->covered_threshold);
        if (!(voxel_covered || zero_dose)){
            unc = bounds_vol/corrected_vol*sqrt(var_hits/npoints);
            if (prev_abs_unc > 0) {
                unc = sqrt(unc*unc + prev_abs_unc*prev_abs_unc/(corrected_vol*corrected_vol));
            }
        } else {
            corrected_vol = 0;
            unc = 0;
        }
        if (zero_dose) {
            phantoms[phant_idx]->setGivenVolume(phant_reg, 0, 0);
        } else {
            phantoms[phant_idx]->setCorrectedVolume(phant_reg, corrected_vol, unc);
            phantoms[phant_idx]->setVolumeLeft(phant_reg, vol_left);
        }
    }

}

/*! read the number of records and then one region, volume and uncertainty
 * per record. Returns false if the file ends early or cannot be parsed. */
bool readVolumes(istream &vfile, vector<RegVolume> &reg_volumes) {
    long nrecords;
    if (!(vfile >> nrecords) || nrecords < 0) {
        return false;
    }
    for (long rec = 0; rec < nrecords; rec++) {
        int reg;
        EGS_Float vol, vol_unc;
        if (!(vfile >> reg >> vol >> vol_unc)) {
            return false;
        }
        RegVolume rvol = {reg, vol, vol_unc};
        reg_volumes.push_back(rvol);
    }
    return true;
}

int loadVolumes(string fname, vector<RegVolume> &reg_volumes) {
    ifstream vfile(fname.c_str());
    if (!vfile.is_open()) {
        return 1;
    }

    bool ok;
    if (isGZip(vfile)) {
        igzstream gzf(fname.c_str());
        ok = gzf.good() && readVolumes(gzf, reg_volumes);
        gzf.close();
    } else {
        ok = readVolumes(vfile, reg_volumes);
    }
    vfile.close();

    return ok ? 0 : 1;

}

map<string, int> VolumeCorrector::loadFileVolumeCorrections() {

    map<string, int> nreg_read_for_phant;

    for (size_t phant_idx=0; phant_idx < phantoms.size(); phant_idx++) {

        string phant_name =  phantoms[phant_idx]->geometry->getName();

        if (phantom_files.count(phant_name)) {

            string fname = phantom_files[phant_name];

            vector<RegVolume> volumes;
            int error = loadVolumes(fname, volumes);
            if (error) {
                egsFatal(
                    "VolumeCorrector::loadFileVolumeCorrections: failed to read "
                    "volumes for '%s' from file '%s'. The file could not be opened, "
                    "ends early, or is not a volume correction file.\n", phant_name.c_str(), fname.c_str()
                );
            }

            nreg_read_for_phant[phant_name] = volumes.size();

            set<int> seen;
            for (size_t rv=0; rv < volumes.size(); rv++) {
                RegVolume reg_vol = volumes[rv];
                phantoms[phant_idx]->checkVolumeRegion(reg_vol.ir, seen, "the file '" + fname + "'");
                if (!(reg_vol.vol >= 0)) {
                    if (phantoms[phant_idx]->needs_user_geoms) {
                        // egs_brachy wrote these for a region without a volume
                        continue;
                    }
                    egsFatal("\nThe volume of region %d of the phantom '%s' in the file\n'%s' is %g cm^3. "
                             "A volume must be 0 or more.\n",
                             reg_vol.ir, phant_name.c_str(), fname.c_str(), reg_vol.vol);
                }
                phantoms[phant_idx]->setFileVolume(reg_vol.ir, reg_vol.vol, reg_vol.unc);
                if (reg_vol.vol <= 0) {
                    // covered with every source taken off: sources at several
                    // locations can take up more than the region together
                    double left = phantoms[phant_idx]->getUncorrectedVolume(reg_vol.ir) -
                                  phantoms[phant_idx]->getVolumeOfSources(reg_vol.ir);
                    phantoms[phant_idx]->setVolumeLeft(reg_vol.ir, min(0., left));
                }
            }
        }

    }
    return nreg_read_for_phant;
}
}

