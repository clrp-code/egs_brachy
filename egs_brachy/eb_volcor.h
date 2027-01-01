/*
################################################################################
#
#  egs_brachy eb_volcor.h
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

/*! \file eb_volcor.h
 * \brief Volume correction routines for egs_brachy
 * \author Randle Taylor (randle.taylor@gmail.com)
 * \version 0.1
 *
 *
 * The source specific volume correction here is identical to the one used by
 * the egs_autoenvelope geometry.  There is also an additional general purpose
 * volume correction routine to allow for correcting volumes of multiple
 * overlapping phantoms.
 *
 * egs_brachy uses its own volume correction routines to allow for correction
 * of arbitrary phantom types (rather than just auto_envelopes).  In practice
 * this may not be required and the autoenvelope volume corrections and the
 * egs_brachy volume correction routines(eb_volcor) can be factored out and
 * combined into a single general purpose MC volume correction library.
 */


#ifndef EB_VOLCOR_
#define EB_VOLCOR_

#include <map>
#include <set>
#include <cstdlib>

#include "egs_functions.h"
#include "egs_input.h"
#include "egs_rndm.h"
#include "egs_shapes.h"

#include "phantom.h"
#include "ginfo.h"
#include "timing.h"

#include "egs_autoenvelope/egs_sobol.h" // required for Superposition mode

namespace ebvolcor {

enum VolCorMode {NO_CORRECTION, ZERO_DOSE, CORRECT_VOLUME};

/*! \brief get shape volume from a shape input item */
EGS_Float getShapeVolume(EGS_Input *shape_inp);

/*! \brief PhantRegT is a pair of the form (PhantomNumber, PhantomRegion) e.g. a pair
 * of (2, 12) would represent region 12 (i.e. the 13th region) of phantom 2
 * (i.e. the 3rd phantom) */
typedef pair<int, int> PhantRegT;

/*! \brief RegVolumeT sruct with members (ir=RegionNumber, vol=Volume, unc=Unc) */
struct RegVolume {
    int ir;
    EGS_Float vol;
    EGS_Float unc;
};

/*! \brief HitCounterT is used for counting how many random points land in a
 * given phantoms region */
typedef std::map<PhantRegT, EGS_I64> HitCounterT;


/*! \brief Volume correction initialization helper class
 *
 * Options is a small helper class for parsing a volume correction input item A
 * sample input including both a source sspecific correction and a general
 * purpose correction would look like this: \verbatim

 :start volume correction:


     :start source volume correction:
         correction type = correct # correct, none, zero dose
         density of random points (cm^-3) = 1E8

         :start shape:

             library = egs_sphere_shape
             radius = 0.11
             midpoint = 0 0 0

         :stop shape:

     :stop source volume correction:

     :start extra volume correction:

         correction type = correct # correct, none, zero dose
         density of random points (cm^-3) = 1E5

         :start shape:

             library = egs_box_shape
             box size = 8
             midpoint = 0 0 0

         :stop shape:

     :stop extra volume correction:

 :stop volume correction:
\endverbatim

 * An EGS_RNG input can also optionally be included in either of the volume
 * correction inputs to use something other than the EGSnrc default RNG.
 *
 * The extra volume correction can trace rays along the voxel rows of
 * EGS_XYZGeometry phantoms instead of sampling random points (the method is
 * described in report CLRP-26-01, The voxel ray method for volume correction
 * in egs_brachy). This needs a bounding shape of type box: \verbatim

     :start extra volume correction:

         correction type = correct # correct, none, zero dose
         method = voxel rays       # random points (default), voxel rays
         rays per voxel edge = 8   # optional (default 8)
         ray subsets = 8           # optional (default 8)

         :start shape:
             library = egs_box_shape
             box size = 8
         :stop shape:

     :stop extra volume correction:
\endverbatim
 *
 * */
class Options {

    const static unsigned long DEFAULT_RAND_POINT_DENSITY = 100000000;

    EGS_Input *input;


    EGS_BaseShape *bounds;
    bool sobolAllowed;

    // A box, cylinder (axis along z) or sphere before its transformation: the
    // half size along x, y and z, and the centre. No sizes for other shapes.
    vector<EGS_Float> half_size;
    EGS_Vector centre;

    EGS_RandomGenerator *rng;
    bool rng_is_sobol;
    EGS_RandomGenerator *ray_rng;

    void setMode();
    int setBoundsShape();
    void setDensity();
    void setRNG();
    void setCoveredThreshold();
    int setMethod(bool allow_rays);

public:
    /*! \brief allow_rays: accept `method = voxel rays`, which only exists
     * for the extra volume correction */
    Options(EGS_Input *inp, bool allow_rays=false):

        input(inp), bounds(NULL), sobolAllowed(false), rng(NULL), rng_is_sobol(false), ray_rng(NULL),
        is_box(false), box_ax(0), box_ay(0), box_az(0),
        ray_subsets(8), voxel_rays(false), rays_per_edge(8) {

        valid = true;

        setMode();

        if (!inp) {
            valid = false;
            return;
        }

        int err = setBoundsShape();
        if (err) {
            valid = false;
            return;
        }

        if (setMethod(allow_rays)) {
            valid = false;
            return;
        }
        if (voxel_rays && !is_box) {
            egsWarning("VolCor::Options - 'method = voxel rays' requires a bounding shape of type 'box'\n");
            valid = false;
            return;
        }
        if (!voxel_rays) {
            setDensity();
        }
        setRNG();
        setCoveredThreshold();

    }

    ~Options() {
        if (rng) {
            delete rng;
        }
        if (ray_rng) {
            delete ray_rng;
        }
        if (bounds) {
            delete bounds;
        }
    }

    bool valid;

    EGS_Float bounds_volume;
    EGS_Float density;
    EGS_Float npoints;
    VolCorMode mode;
    EGS_Float covered_threshold;

    bool is_box;                   /*!< is the bounding shape a box? */
    EGS_Float box_ax, box_ay, box_az; /*!< side lengths of a box bounding shape */
    int ray_subsets;               /*!< number of independent subsets of rays, for the uncertainty */
    bool voxel_rays;               /*!< use voxel rays instead of random points */
    int rays_per_edge;             /*!< voxel rays: rays per voxel edge in each subset */

    EGS_Vector getRandomPoint();

    /*! \brief metadata on the generator that the correction uses */
    EB_JSONObject describeRNG() {
        return rngMetadata(voxel_rays ? getRayRNG() : rng);
    }

    /*! \brief generator for the positions of rays
     *
     * A Sobol generator (the default for a box) can not be used for this: it
     * is a sequence of points in three dimensions and the rays need
     * independent numbers, two at a time. In that case the default generator
     * is used. It always starts in the same state, so that all the jobs of a
     * parallel run get the same volumes; use an `rng definition` input to
     * change the seeds. */
    EGS_RandomGenerator *getRayRNG() {
        if (!rng_is_sobol) {
            return rng;
        }
        if (!ray_rng) {
            ray_rng = EGS_RandomGenerator::defaultRNG();
        }
        return ray_rng;
    }

    /*! \brief transformation of the bounding shape (may be null) */
    const EGS_AffineTransform *getBoundsTransform() {
        return bounds->getTransform();
    }

    /*! \brief points just outside the bounding shape
     *
     * The points are spread over the whole surface of the shape, \a distance
     * away from it, with \a n points along each side of a box. The directions
     * point away from the shape. There are no points for a shape that is not
     * a box, a cylinder or a sphere. */
    void surroundBounds(int n, EGS_Float distance, vector<EGS_Vector> &points, vector<EGS_Vector> &directions);

    /*! \brief corners of a box that holds the bounding shape
     *
     * None for a shape that is not a box, a cylinder or a sphere. */
    vector<EGS_Vector> boundsCorners();

    /*! \brief how far a point is outside a box, cylinder or sphere
     *
     * This is the length to add to the half size (or the radius) of the shape
     * for it to hold the point. It is not positive for a point inside. */
    EGS_Float distanceOutside(EGS_Vector point);
};


/*! \brief Struct used to collect and output results about a volume correction run.*/
struct Results {

    int success;  /*!< did the volume correction succeeed? */
    string status; /*!< status of correction */
    EGS_Float time; /*!< how long (s) did the volume correction take */
    double density; /*!< what was the density of points used for the VC */
    double npoints; /*!< what was the total number of points used for the VC */
    EGS_Float bounds_volume; /*!< what was the volume of the bounding shape */
    EGS_Float other_volume; /*!< what was the estimated volume of the inscribed geometry */
    EGS_Float covered_threshold_pct; /*!< total coverage threshold in percent */
    int method; /*!< 0 = random points, 1 = voxel rays */
    int rays_per_edge; /*!< voxel rays: rays per voxel edge in each subset */
    int ray_subsets; /*!< voxel rays: number of subsets */
    bool zero_dose; /*!< the dose of the voxels is set to zero, not their volume corrected */
    EB_JSONObject rng; /*!< the random number generator, which is not the one of the simulation */

    map<int, vector<int> > regions_corrected;

    Results():
        success(0),
        status(""),
        time(0),
        density(0),
        npoints(0),
        bounds_volume(0),
        other_volume(0),
        covered_threshold_pct(0),
        method(0), rays_per_edge(0), ray_subsets(0), zero_dose(false) {};

    Results(Options *opts):
        success(0),
        status(""),
        time(0),
        other_volume(0),
        method(0), rays_per_edge(0), ray_subsets(0), zero_dose(opts->mode == ZERO_DOSE) {
        density = opts->density;
        npoints =  opts->npoints;
        bounds_volume = opts->bounds_volume;
        covered_threshold_pct = opts->covered_threshold <= 1. ?
            opts->covered_threshold * 100. : opts->covered_threshold;
    }

    /*! \brief The settings of a completed correction, else an empty object */
    EB_JSONObject metadata() const {
        EB_JSONObject result;
        if (success == 1) {
            result.add("correction type", zero_dose ? "zero dose" : "correct");
            result.add("method", method == 1 ? "voxel rays" : "random points");
            if (method == 1) {
                result.add("rays per voxel edge", rays_per_edge);
                result.add("ray subsets", ray_subsets);
                result.add("number of rays", npoints);
            } else {
                result.add("density of points / cm^-3", density);
                result.add("number of points", npoints);
            }
            result.add("total coverage threshold / %", covered_threshold_pct);
            result.add("bounding shape volume / cm^3", bounds_volume, EB_JSONObject::RESULT_DIGITS);
            result.add("corrected for volume / cm^3", other_volume, EB_JSONObject::RESULT_DIGITS);
            result.add("CPU time / s", time, EB_JSONObject::RESULT_DIGITS);
            result.add("random number generator", rng);
        }
        return result;
    }

    void outputResults(string extra="") {

        if (success == -1){
            egsFatal("%s volume correction requested but failed. %s\n", extra.c_str(), status.c_str());
            return;
        }else if (success == 0){
            egsInformation("%s volume correction not requested.\n", extra.c_str());
            return;
        }

        egsInformation("Time taken                   = %.2G s\n", time);
        egsInformation("Total coverage threshold %%   = %.4G\n", covered_threshold_pct);
        if (method == 1) {
            egsInformation("Method                       = voxel rays\n");
            egsInformation("Rays per voxel edge          = %d\n", rays_per_edge);
            egsInformation("Ray subsets                  = %d\n", ray_subsets);
            egsInformation("Number of rays used          = %G\n", npoints);
        } else {
            egsInformation("Density of points used       = %.0E points/cm^-3\n", density);
            egsInformation("Number of source points used = %G\n", npoints);
        }
        egsInformation("Bounding shape volume        = %.4E cm^3\n", bounds_volume);
        if (extra != "") {
            egsInformation("Volume of %-10s         = %.4E cm^3\n", extra.c_str(), other_volume);
        }

    }

};

struct FileResults {

    int success;  /*!< did the volume correction succeeed? */
    string status;  /*!< Status of correction */
    EGS_Float time; /*!< how long (s) did the volume correction take */
    map<string, string> phantom_files;
    map<string, int> nreg;

    FileResults():
        success(0),
        status(""),
        time(0) {};

    FileResults(map<string, string> phant_files):
        success(0),
        status(""),
        time(0),
        phantom_files(phant_files) {};

    /*! \brief The files of a completed correction, else an empty object */
    EB_JSONObject metadata() {
        EB_JSONObject result;
        if (success == 1) {
            for (map<string, int>::iterator it=nreg.begin(); it != nreg.end(); ++it) {
                EB_JSONObject file;
                file.add("file", phantom_files[it->first]);
                file.add("voxels", it->second);
                result.add(it->first, file);
            }
            result.add("CPU time / s", time, EB_JSONObject::RESULT_DIGITS);
        }
        return result;
    }

    void outputResults() {
        if (success == -1){
            egsFatal("File volume correction requested but failed: %s.\n", status.c_str());
            return;
        }else if (success == 0){
            egsInformation("File volume correction not requested.\n");
            return;
        }
        egsInformation("Time taken                   = %.2G s\n", time);
        for (map<string, int>::iterator it=nreg.begin(); it !=nreg.end(); it++) {
            string phant_name = it->first;
            int npoints = it->second;
            string file_name = phantom_files[phant_name];

            egsInformation("Read %d voxel volumes for '%s' from %s\n", npoints, phant_name.c_str(), file_name.c_str());

        }
    }

};


/*! \brief The sources of a superposition run, in which one source is present
 * at a time. The volume corrections use it to choose which are present while
 * they sample. (The header of the switched envelope can only be included in
 * egs_brachy.h, so egs_brachy implements this.) */
class SourceSwitch {
public:
    virtual ~SourceSwitch() {}
    virtual void presentOnly(int source) = 0; ///< only the source at this location
    virtual void presentNone() = 0;           ///< no source
    virtual void presentAll() = 0;            ///< the sources at all locations

    /*! the source location that a region of the simulation geometry belongs
     * to, -1 if it is not a region of the geometry inscribed there */
    virtual int locationOf(int global_reg) = 0;
};


/*! \brief An object for controlling the volume correction routine.
 *
 * See EB_Application::correctVolumes for usage.
 *
 */
class VolumeCorrector {

    EGS_Input *input;
    Options *source_opts;
    Options *gen_opts;
    map<string, string> phantom_files;
    vector<EB_Phantom *> phantoms;
    EGS_BaseGeometry *base_geom;
    //EGS_BaseGeometry *source_geom;
    GeomInfo *ginfo;
    vector<EGS_AffineTransform *> transforms;
    EGS_AffineTransform *base_transform;
    EGS_AffineTransform *base_transform_inv;

    SourceSwitch *source_switch; ///< the sources of a superposition run, otherwise 0
    bool sources_corrected; ///< has the source volume correction been applied?
    bool sources_in_shape; ///< does the shape hold all of the sources? (see checkSourcesInShape)

    void setupOptions();

    double correctPhantomVolumesForSources();
    EGS_Float distanceOutsideShapes(const EGS_Vector &point);
    void checkSourcesInShape();
    double correctGeneralVolumes();
    double correctGeneralVolumesVoxelRays();
    double correctGeneralVolumesSuperposition();
    bool phantomsAreXYZ();
    bool isInPhantom(const EGS_Vector &point);
    void warnExtraShapeOutside();
    void applyVolumeCorrections(Options *options, HitCounterT hit_counter, const HitCounterT &sq_counter, bool add_to_existing=false);
    map<string, int> loadFileVolumeCorrections();

public:
    VolumeCorrector(EGS_Input *volcor_input,
                    vector<EB_Phantom *> phantoms, EGS_BaseGeometry *base_geom,
                    GeomInfo *geom_info, vector<EGS_AffineTransform *> transforms = vector<EGS_AffineTransform *>(),
                    SourceSwitch *superposition_sources = 0):
        input(volcor_input),
        phantoms(phantoms),
        base_geom(base_geom),
        ginfo(geom_info),

        transforms(transforms),
        source_switch(superposition_sources),
        sources_corrected(false),
        sources_in_shape(false) {

        setupOptions();

        if (transforms.size()>0) {
            base_transform = transforms[0];
            base_transform_inv = new EGS_AffineTransform(transforms[0]->inverse());
        }


    };

    ~VolumeCorrector() {
        if (source_opts) {
            delete source_opts;
        }

        if (gen_opts) {
            delete gen_opts;
        }
        if (base_transform_inv) {
            delete base_transform_inv;
        }
    }

    /*! \brief a cylinder along the z axis that holds the source at the first
     * location, from the shape of the source volume correction
     *
     * Call it after runSourceCorrection(). Returns false if the source volume
     * correction was not run, or if its shape does not hold all of the source. */
    bool getSourceCylinder(EGS_Float &radius, EGS_Float &zmin, EGS_Float &zmax);

    Results runSourceCorrection(EB_TimingTree &timer) {
        timer.addTimer("VolumeCorrector::runSourceCorrection");
        Results results(source_opts);

        if (source_opts->mode != NO_CORRECTION && !source_opts->valid){
            results.success = -1;
            results.status = "Invalid source correction options";
            timer.stopTimer();
            return results;
        }else if (source_opts->mode == NO_CORRECTION) {
            results.success = 0;
            results.status = "Not requested";
            timer.stopTimer();
            return results;
        }

        clock_t start_time = clock();
        results.other_volume = correctPhantomVolumesForSources();
        sources_corrected = true;
        clock_t end_time = clock();
        results.time = (end_time-start_time)/(double)CLOCKS_PER_SEC;

        results.success = 1;
        results.status = "Completed";
        results.rng = source_opts->describeRNG();
        timer.stopTimer();

        return results;
    }

    Results runGeneralCorrection(EB_TimingTree &timer) {
        timer.addTimer("VolumeCorrector::runGeneralCorrection");
        Results results(gen_opts);

        if (gen_opts->mode != NO_CORRECTION && !gen_opts->valid){
            results.success = -1;
            results.status = "Invalid general correction options";
            timer.stopTimer();
            return results;
        }else if (gen_opts->mode == NO_CORRECTION) {
            results.success = 0;
            results.status = "Not requested";
            timer.stopTimer();
            return results;
        }

        clock_t start_time = clock();
        if (gen_opts->voxel_rays) {
            if (!phantomsAreXYZ()) {
                results.success = -1;
                results.status = "'method = voxel rays' needs phantoms of type EGS_XYZGeometry. "
                                 "Use 'method = random points' instead.";
                timer.stopTimer();
                return results;
            }
            results.method = 1;
            results.ray_subsets = gen_opts->ray_subsets;
            results.rays_per_edge = gen_opts->rays_per_edge;
            results.other_volume = correctGeneralVolumesVoxelRays();
            results.npoints = gen_opts->npoints;
        } else {
            results.other_volume = source_switch && sources_corrected ?
                                   correctGeneralVolumesSuperposition() : correctGeneralVolumes();
        }
        clock_t end_time = clock();

        results.time = (end_time-start_time)/(double)CLOCKS_PER_SEC;
        results.status = "Completed";
        results.success = 1;
        results.rng = gen_opts->describeRNG();

        timer.stopTimer();
        return results;
    }

    FileResults runFileCorrection(EB_TimingTree &timer) {
        timer.addTimer("VolumeCorrector::runFileCorrection");
        vector<int> nreg_corrected;
        FileResults results(phantom_files);

        if (phantom_files.size()==0) {
            results.success = 0;
            results.status = "Not requested";
            timer.stopTimer();
            return results;
        }

        clock_t start_time = clock();
        results.nreg =  loadFileVolumeCorrections();
        clock_t end_time = clock();
        results.time = (end_time-start_time)/(double)CLOCKS_PER_SEC;

        results.status = "Completed";
        results.success = 1;
        timer.stopTimer();

        return results;
    };

};

}

#endif
