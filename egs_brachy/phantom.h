/*
################################################################################
#
#  egs_brachy phantom.h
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

/*! \file phantom.h
 * \author Randle Taylor (randle.taylor@gmail.com)
 * \brief Header file for phantom objects
 *
 */
#ifndef EB_PHANTOM_
#define EB_PHANTOM_

#include <map>
#include <set>
#include "egs_scoring.h"
#include "egs_application.h"
#include "egs_interface2.h"
#include "egs_transformations.h"
#include "pubsub.h"
#include "metadata.h"

/*! \brief Used internally for keeping track of results for regions, allowing
 * us to sort by dose etc */
struct RegionResult;

/*! \brief A class to represent a single phantom for scoring dose in
 * egs_brachy.
 *
 * A simulation may have an arbitrary number of these phantoms.  This class
 * handles scoring both tracklength and interaction scoring, outputing the top
 * N doses to the console and output to 3ddose files.
 *
 * Region numbers are all 'local' region numbers.  That is the phantom does not
 * know anything about its global region number. egs_brachy should convert to
 * local region number before calling any method taking a region number as
 * input.
 *
 * */
class EB_Phantom : public Subscriber {

private:

    const static string autovol_phantom_geom_types[];
    const static string threeddose_geom_types[];

    EGS_Application *app;  ///< Parent application instance. Required for constructing filenames
    EGS_ScoringArray *tlen_score; ///< Tracklength dose scoring array
    EGS_ScoringArray *edep_score; ///< Interaction scored dose scoring array
    EGS_ScoringArray *prim_score; ///< Tracklenth scored dose from primary particles
    EGS_ScoringArray *sscat_score; ///< Tracklenth scored dose from single scattered particles

    EGS_ScoringArray *mscat_score; ///< Tracklenth scored dose from multiple scattered particles

    int nsources;
    EGS_Float dose_scale;
    bool absolute_dose; ///< true if the scaling factor converts doses to Gy

    EGS_Float total_radiant_e;
    EGS_I64 cur_history;
    EGS_Float effective_histories;

    Publisher *publisher;

    std::map<int, double> corrected_volumes; ///< Corrected volume in a given region
    /* the volume that the source at one location takes from a region */
    struct SourceVolume {
        int source;    // index of the source location
        double volume;
        double unc;    // absolute uncertainty, from the source volume correction
    };
    std::map<int, std::vector<SourceVolume> > source_volumes; ///< by region, for superposition runs
    std::map<int, double> extra_unc; ///< see setExtraUncertainty
    std::set<int> given_volumes; ///< regions whose volume was set with setGivenVolume
    std::set<int> file_volumes; ///< regions whose volume was set with setFileVolume
    bool source_volumes_known; ///< whether the source volume correction was run
    double min_volume_fraction; ///< a region with a smaller fraction of its volume left is covered
    std::map<int, double> volumes_left; ///< corrected volume before the coverage threshold, where it differs
    std::map<int, double> volume_uncertainty;
    int n_regions; ///< Number of regions of the phantom geometry

    /* The volume and mass of each region, as getCorrectedVolume and
     * getRealMass return them, stored so the scoring at every step reads one
     * value instead of asking the geometry. Filled on the first scored step
     * (after all volume corrections are set), and only for the dose types
     * that are scored. */
    std::vector<EGS_Float> scoring_volume; ///< getCorrectedVolume of each region, if tracklength dose is scored
    std::vector<EGS_Float> scoring_mass; ///< getRealMass of each region, if interaction dose is scored
    bool scoring_norm_ready; ///< true once scoring_volume and scoring_mass are filled
    void fillScoringNorms();

    /*! \brief write some stats about dose arrays*/
    /*! \brief write statistics of the dose to the log and return the main ones as metadata */
    EB_JSONObject outputDoseStats(EGS_ScoringArray *score, string type);

    /*! \brief metadata on the geometry and the media of the phantom */
    EB_JSONObject phantomMetadata();

    /*! \brief write the top_n doses to console */
    void outputTopDoses(int top_n, vector<RegionResult> region_results);

    /*! \brief write the phantom boundaries, doses and uncertainties to 3ddose file*/
    void output3ddoseResults(string);

    /*! \brief write the metadata of a 3ddose file to a JSON file beside it */
    void outputDoseMetadata(const string &extension, const string &type, const string &description,
                            const EB_JSONObject &dose_summary);

    /*! \brief metadata on the normalization of the doses in an output file */
    EB_JSONObject normalizationMetadata(bool is_scatter=false);

    /*! \brief write input scoring array to 3ddose file*/
    void output3DDoses(ostream &out, EGS_ScoringArray *score, string type);

    /*! \brief write the phantom bounds to 3ddose file*/
    void output3DBounds(ostream &out);

    /*! \brief initialize  and write an egsphant file for this phantom */
    void outputEGSPhant(string);

    /*! \brief write actual egsphant data to file for this phantom */
    void writeEGSPhant(ostream &);

    /*! \brief get medium index 1-9A-Z */
    string medIndex(int medium);

    /*! \brief create a vector of RegionResult structs which can then be
     * sorted by dose value.  used for output routines */
    vector<RegionResult> getRegionResults();

    /*! \brief get all active scoring arrays, their types and descriptions */
    void getScoringArrays(vector<EGS_ScoringArray *> &scores, vector<string> &types, vector<string> &descriptions);

    /*! \brief get all active scoring arrays for writing to egsdat file*/
    void getEGSdatScoringArrays(vector<EGS_ScoringArray *> &scores);


public:

    enum GeomDirections {
        XDIR, ///< XDIR=0 x dir for rectilinear, r dir for spherical, z dir for cylindrical
        YDIR, ///< YDIR=1 y dir for rectilinear, r dir for cylindrical
        ZDIR  ///< ZDIR=2 z dir for rectilinear
    };

    /*! \brief EB_Phantom constructor */
    EB_Phantom(EGS_Application *, EGS_BaseGeometry *, set<int> global_regions, int nsource, Publisher *publisher);

    /*! \brief EB_Phantom destructor */
    ~EB_Phantom() {

        if (tlen_score) {
            delete tlen_score;
        }
        if (edep_score) {
            delete edep_score;
        }
        if (prim_score) {
            delete prim_score;
        }
        if (sscat_score) {
            delete sscat_score;
        }
        if (mscat_score) {
            delete mscat_score;
        }

    };

    /*! \brief function for checking whether a given geometry type
     * requires user specified volumes */
    static bool needsUserVolumes(const string &geom_type);

    /*! \brief function for checking whether a given geometry type
     * can output 3ddose files */
    static bool canWrite3ddose(const string &geom_type);

    /*! \brief add tracklength dose to region ir */
    void scoreTlen(int ir, EGS_Float dose, EGS_Particle *p);

    /*! \brief add energy deposition dose to region ir */
    void scoreEdep(int ir, EGS_Float dose);

    /*! \brief get current tlen score for region*/
    void getCurrentScore(int ireg, double &sum, double &sum2);

    /*! \brief get the factor from the mean tlen score per history to the dose,
     * where the mean is over that number of histories */
    double getTlenNorm(EGS_I64 histories);

    /*! \brief set dose scaling factor for output */
    void setDoseScale(EGS_Float);

    /*! \brief tell the phantom that the scaling factor converts doses to absolute dose in Gy */
    void setAbsoluteDose(bool);

    void update(EB_Message message, void *data);

    bool hasVolCor(int ireg);

    /*! \brief get uncorrected volume for a given region */
    EGS_Float getCorrectedVolume(int ireg);

    /*! \brief corrected volume of a region, as getCorrectedVolume, for the
     * scoring at every step */
    EGS_Float getScoringVolume(int ireg) {
        if (!scoring_norm_ready) {
            fillScoringNorms();
        }
        return scoring_volume.empty() ? getCorrectedVolume(ireg) : scoring_volume[ireg];
    }

    /*! \brief mass of a region, as getRealMass, for the scoring at every step */
    EGS_Float getScoringMass(int ireg) {
        if (!scoring_norm_ready) {
            fillScoringNorms();
        }
        return scoring_mass.empty() ? getRealMass(ireg) : scoring_mass[ireg];
    }

    /*! \brief get volume unc */
    EGS_Float getVolumeUncertainty(int ireg);

    /*! \brief get corrected volume for a given region */
    EGS_Float getUncorrectedVolume(int ireg);


    /*! \brief stop unless ir is a region of the phantom that is not in seen
     *
     * For the region numbers of an input or a file that gives volumes, which
     * are the numbers of the regions in the phantom. The region is added to
     * seen. \param where describes the input or the file in the message */
    void checkVolumeRegion(int ir, set<int> &seen, const string &where);

    /*! \brief return a vector of all regions which were corrected */
    vector<int> getRegionsWithCorrections();

    /*! \brief Allow user to tell phantom what the actual volume of a region is */
    void setCorrectedVolume(int ir, double fraction, double unc=0);

    /*! \brief set the volume of a region that is used as it is in every
     * history of a superposition run (a volume from a `phantom region volumes`
     * block, or 0 from the zero dose mode of a correction). The volumes of
     * sources found in the region are forgotten. */
    void setGivenVolume(int ir, double volume, double unc=0);

    /*! \brief the corrected volume of a region before the coverage threshold
     * set it to 0. It can be negative: sources at several locations, which are
     * not present together in a superposition run, can take up more than the
     * region. */
    void setVolumeLeft(int ir, double volume);
    double getVolumeLeft(int ir);

    /*! \brief record the volume of a region that the source at one source
     * location takes from the phantom in a superposition run, as found by the
     * source volume correction, and its absolute uncertainty.
     * sourceVolumesKnown() says that the correction was run, also when no
     * source is inside the phantom, and the fraction of a region that must be
     * left to score dose in it. */
    void setSourceVolume(int ir, int source, double volume, double unc=0);
    double getVolumeOfSources(int ir); ///< sum of the volumes recorded for a region
    void sourceVolumesKnown(double min_fraction) {
        source_volumes_known = true;
        min_volume_fraction = min_fraction;
    }

    /*! \brief set a volume from a volume correction file, which has the
     * sources at all locations taken off */
    void setFileVolume(int ir, double volume, double unc);

    /*! \brief record the absolute uncertainty of the volume that the extra
     * volume correction takes off a region */
    void setExtraUncertainty(int ir, double unc) {
        extra_unc[ir] = unc;
    }

    /*! \brief the relative uncertainty that the volume of a region adds to its
     * dose. It is getVolumeUncertainty(), except in a superposition run with
     * the sources of several locations in the region. The dose is then scored
     * with the volume that one source leaves, and this is the largest of the
     * uncertainties of these volumes. */
    EGS_Float getDoseVolumeUncertainty(int ireg);

    /*! \brief the volume of a region for a history of a superposition run,
     * in which the source at location active_source is the only one present.
     *
     * The corrected volume of a region has the volume of every source taken
     * off. With the volumes from the source volume correction, the volume
     * that the sources at the other locations take from the phantom is added
     * again. Without them (the correction was not run), inactive_candidate
     * says whether the source envelope lists a source at another location for
     * the region: the uncorrected volume is then used, as in earlier versions.
     * A volume that the input gives (setGivenVolume) is used as it is. The
     * result is 0 or less for a region that is not scored. */
    EGS_Float getSuperpositionVolume(int ireg, int active_source, bool inactive_candidate);

    /*! \brief whether a region has a corrected volume that
     * getSuperpositionVolume does not use while a source that is listed for the
     * region is absent, because the volumes of the sources are not known */
    bool sourceVolumesMissing(int ir);

    /*! \brief the mass of a region for a history of a superposition run: see
     * getSuperpositionVolume */
    EGS_Float getSuperpositionMass(int ireg, int active_source, bool inactive_candidate);

    /*! \brief enableTLenScoring must be called before simulation
     * begins if you want to score dose with tracklength estimator in
     * addition to tracklength scoring */
    void enableTLenScoring();

    /*! \brief enableInteractionScoring must be called before simulation
     * begins if you want to score dose with interaction scoring in
     * addition to tracklength scoring */
    void enableInteractionScoring();

    /*! \brief enableInteractionScoring must be called before simulation
     * begins if you want to score dose with interaction scoring in
     * addition to tracklength scoring */
    void enableScatterScoring();


    /*! \brief set current history on scoring arrays for proper statistics */
    void setHistory(EGS_I64 current_case);

    /*! \brief set number of effective histories for normalizing scoring arrays */
    void setEffectiveHistories(EGS_Float current_case);

    /*! \brief return average voxel volume */
    EGS_Float avgVoxelVol();

    /*! \brief write voxel volumes, mass, desnity etc */
    void outputVoxelInfo(string format);

    /*! \brief write voxel info file */
    void writeVoxelInfo(ostream &);

    /*! \brief intialize and output write voxel volumes to file */
    void outputVolumeCorrection(string format);

    /*! \brief write voxel volumes to file */
    void writeVolumeCorrection(ostream &);

    /*! \brief set the object that writes the metadata files. It must be set before outputResults(). */
    void setMetadataWriter(const EB_MetadataWriter *writer) {
        metadata_writer = writer;
    }

    /*! \brief tell phantom to output its results. */
    void outputResults(int top_n=20, string output_3ddose="text", string output_egsphant="text",
                       string output_voxinfo="text", string output_volcor="text");

    /*! \brief check whether a global region falls within this phantom */
    bool globalRegIsInPhant(int global_reg) {
        return (global_reg_start <= global_reg) && (global_reg <= global_reg_stop) &&
               in_phantom[global_reg - global_reg_start];
    }

    /*! \brief Set the transformation from the coordinates of the phantom to
     * those of the simulation geometry, see GeomInfo::positionOf. */
    void setPosition(const EGS_AffineTransform &to_sim, bool one_position) {
        to_simulation = to_sim;
        from_simulation = to_sim.inverse();
        has_one_position = one_position;
    }

    /*! \brief false if the phantom is placed at more than one position, for
     * which toSimulation() and regionAt() are not defined */
    bool hasOnePosition() const {
        return has_one_position;
    }

    /*! \brief the transformation from the coordinates of the phantom to those
     * of the simulation geometry */
    const EGS_AffineTransform &toSimulation() const {
        return to_simulation;
    }

    /*! \brief the region of the phantom that a point of the simulation
     * geometry is in, -1 if it is outside. Other objects in the simulation
     * geometry that cover the phantom there are not seen. */
    int regionAt(const EGS_Vector &x) {
        EGS_Vector x_phantom(x);
        from_simulation.transform(x_phantom);
        return geometry->isWhere(x_phantom);
    }



    int outputData(ostream *ofile);
    int readData(istream *ifile);
    void resetCounter();
    int addState(istream &ifile);

    /*! \brief return actual density for region */
    EGS_Float getRealRho(int ireg);

    /*! \brief return (corrected) real mass for region */
    EGS_Float getRealMass(int ireg);

    /*! \brief return uncorrected for region */
    EGS_Float getUncorrectedMass(int ireg);

    /*! \brief get result for region from scoring array and normalize based
     * on the type requested. */
    void getResult(EGS_ScoringArray *, int ireg, string type, EGS_Float &r, EGS_Float &dr);


    /*! \brief the phantom geometry object */
    EGS_BaseGeometry *geometry;

    /*! \brief the set of all global regions contained in this phantom
     *
     * \todo There's no reason to store the global regions. The
     * global_reg_start and global_reg_stop values should just be passed
     * into the constructur instead to save on memory.  */
    set<int> global_regions;

    int global_reg_start; ///< starting global region index for this phantom
    int global_reg_stop; ///< ending global region index for this phantom
    EGS_AffineTransform to_simulation;   ///< see setPosition
    EGS_AffineTransform from_simulation; ///< the inverse of to_simulation
    bool has_one_position; ///< see setPosition
    vector<char> in_phantom; ///< whether each region from global_reg_start to global_reg_stop is in this phantom

    bool needs_user_geoms; ///< this phantom requires user specified geometries
    bool can_write_3ddose; ///< this phantom can output 3ddose files

    const EB_MetadataWriter *metadata_writer; ///< see setMetadataWriter
    EB_JSONObject phantom_metadata; ///< from phantomMetadata, the same for all the output files

};

#endif
