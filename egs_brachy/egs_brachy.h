/*
################################################################################
#
#  egs_brachy egs_brachy.h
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

/*! \file egs_brachy.h
 * \author Randle Taylor (randle.taylor@gmail.com)
 * \brief the main egs_brachy application header file
 */

#ifndef EGS_BRACHY_
#define EGS_BRACHY_

// stdlib dependencies
#include <map>
#include <set>
#include <stack>
#include <cstdlib>

// egs++ dependencies
#include "egs_advanced_application.h"
#include "egs_functions.h"
#include "egs_input.h"
#include "egs_interface2.h"
#include "egs_interpolator.h"
#include "egs_alias_table.h"
#include "egs_rndm.h"
#include "egs_run_control.h"
#include "egs_scoring.h"
#include "egs_transformations.h"
#include "egs_autoenvelope/egs_autoenvelope.h" // required for Superposition mode
#include "egs_gtransformed/egs_gtransformed.h"
#include "egs_rz/egs_rz.h"
#include "egs_spheres/egs_spheres.h"

// local dependencies
#include "pubsub.h"
#include "ginfo.h"
#include "muen.h"
#include "phantom.h"
#include "eb_volcor.h"
#include "spec_scoring.h"
#include "recycle.h"
#include "absolute_dose.h"
#include "latch.h"
#include "phsp.h"
#include "timing.h"
#include "input_check.h"
#include "metadata.h"


#define PRINT_PARTICLE(P) cout << "\nParticle in reg "<<P.ir << " at "<<P.x.x << " "<<P.x.y<<" "<<P.x.z << " wt "<<P.wt<< " E "<<P.E << " q "<<P.q << " latch "<<P.latch<<"\n";
#define PRINT_PARTICLE_WITH_DIR(P) cout << "\nParticle in reg "<<P.ir << " at "<<P.x.x << " "<<P.x.y<<" "<<P.x.z << " dir "<<P.u.x << " "<<P.u.y<<" "<<P.u.z << " wt "<<P.wt<< " E "<<P.E << " q "<<P.q << " latch "<<P.latch<<"\n";
#define NUM_STUCK_STEPS 1000
#define SAME_POSITION_TOLERANCE 1E-10
#define EB_EPSILON 1E-10

class EB_UniformRunControl;

/*! \brief Number of steps taken by the particles of each charge.
 *
 * Indexed by the charge (-1, 0 or 1). It is incremented at every step of every
 * particle, so it is a plain array and not a map. */
struct StepCounter {
    EGS_I64 n[3];
    StepCounter() {
        n[0] = n[1] = n[2] = 0;
    }
    EGS_I64 &operator[](int q) {
        return n[q+1];
    }
};

/*! \brief The main egs_brachy application class. See the [Main Page](\ref egs_brachy_main)
 * for full documentation. */
class APP_EXPORT EB_Application : public EGS_AdvancedApplication {

    enum RunMode {
        RM_NORMAL, ///< Standard running mode
        RM_SUPERPOSITION, ///< Superposition mode for intersource effects
        RM_VC_ONLY  ///< Run volume correction routines then quit
    };


    RunMode run_mode; ///< Which run mode are we using (RM_NORMAL, RM_SUPERPOSITION or RM_VC_ONLY */
    bool vc_only_done = false; ///< true once a "volume correction only" run has completed
    string run_mode_name;

    EnergyScoringStats *escoring; ///< Energy related scoring/stats
    vector<BaseSpectrumScorer *> spectrum_scorers;
    //SpectrumScoringControl *spec_scoring;

    RecycleOpts *recycle_opts;
    int source_symmetric = -1; ///< for particle recycling with rotation: 1 if the source is symmetric about its axis, 0 if not, -1 if not known
    bool new_simulation = true; ///< false if the calculation input is not `first`: the run uses results of an earlier simulation
    bool single_generator;
    bool is_phsp_source;

    vector<EGS_Float> source_weights;
    EGS_Float mean_source_weight; ///< mean of source_weights over the source locations
    vector<EGS_Float> source_weights_input; ///< the source weights as given in the input; empty if there are none
    EB_RunSpectrum run_spectrum;  ///< the spectrum of the simulation source, as found in the input

    EB_AbsoluteDose absolute_dose; ///< conversion to absolute dose, if requested
    int active_source;

    PHSPControl *phsp;
    bool combine_phsp; ///< combine the phase space files of the jobs with their results
    EGS_Float phsp_hist_start; ///< histories done before the first shower of this run (phsp scoring)
    bool phsp_hist_start_set;

    bool score_tlen;   ///< true when tracklength estimator is enabled
    bool score_edep;   ///< true when energy deposition is enabled
    bool score_scat;   ///< true when scatter scoring is enabled
    int compton_np;          ///< stack size, latch and energy of the photon before
    int compton_latch;       ///< the last Compton event outside of the sources
    EGS_Float compton_E;     ///< (scatter scoring only)

    string output_egsdat_format; ///< text or gzip

    EB_MetadataWriter metadata_writer; ///< writes a metadata file beside each output file

    bool output_3ddose_files; ///< false if run mode is 'volume correction only'
    string output_dose_format; ///< text or gzip
    bool output_egsphant; ///< true if user requests egsphant ouput
    string output_egsphant_format; ///< text or gzip

    bool output_voxinfo; ///< true if user requests voxel info file
    string output_voxinfo_format; ///< text or gzip

    vector<string> output_volcor_phantoms; ///< vector of phantom names to output volume correctino files for
    string output_volcor_format; ///< text or gzip

    int record_n_init; ///< if > 0 write initial pos of record_n_init particles to {input_file}.pinit
    vector<EGS_Vector> p_init_locs;

    EGS_Vector last_position;
    EGS_Float last_R;
    EGS_Float cur_R;
    int steps_at_same_loc;
    EGS_I64 n_stuck;

    /// photon steps of this job scored at an energy above the muen data, the
    /// highest energy, and the end of the data then (logarithms)
    EGS_I64 n_above_muen;
    EGS_Float max_gle_above_muen;
    EGS_Float end_of_muen;

    /// geometry errors read from egsdat files: of the first part of a restarted
    /// run, or of the combined jobs. run->geomErrorCount only has those of this
    /// job, since the geometry error limit applies to it.
    EGS_I64 n_geom_errors_read;


    EGS_BaseGeometry *source_envelope_geom;  ///< \brief geometry that the sources are embedded in
    EGS_ASwitchedEnvelope *superpos_geom;  ///< \brief an ASwitchedEnv cast of simulation geometry.
    int superpos_offset;  ///< \brief the first region of superpos_geom in the simulation geometry

    vector<EB_Phantom *> phantom_geoms; ///< pointers to all of the phantom objects

    vector<EGS_AffineTransform *> source_transforms; ///< transforms to locations of all sources
    EGS_AffineTransform *base_transform; ///< same as source_transforms[0]
    EGS_AffineTransform *base_transform_inv; ///< same as source_transforms[0].inverse()
    bool applied_source_coord_transform = false; ///< true if a source coordinate transform was composed in

    map<int, EGS_Interpolator *> media_muen; ///< Map from medium index to muen interpolator for that medium
    vector<EGS_Interpolator *> media_muen_by_index; ///< The interpolators of media_muen indexed by medium (0 if none), for the lookup made at every photon step
    map<string, string> media_muen_names;


    bool do_brem_split;
    int nbr_split; ///< Number of times to split bremstrahlung phtons

    bool do_bcse;
    int bcse_med_num;
    EGS_Float bcse_factor;
    static const EGS_Float DEFAULT_BCSE_FACTOR;

    EGS_Float flu_cutoff; ///< fluorescent photon cutoff energy
    EGS_Float source_ecut;  ///< ecut for source objects
    EGS_Float source_pcut;  ///< pcut for source objects
    EGS_Float global_ecut;  ///< ecut for source objects
    EGS_Float global_pcut;  ///< pcut for source objects

    bool global_i_do_rr;  ///< enable range rejection outside of sources
    EGS_Float global_e_max_rr;  ///< max range rejection energy globally

    bool source_i_do_rr;  ///< enable range rejection in sources
    EGS_Float source_e_max_rr;  ///< max range rejection energy for source objects

    /* photon walk */
    bool do_walk;
    bool walk_scored; ///< the tracklength of the current step is scored already
    enum WalkGrid {WALK_RZ, WALK_XYZ, WALK_SPHERES};
    WalkGrid walk_grid; ///< type of the phantom
    int walk_nreg; ///< regions of the phantom
    int walk_n[3]; ///< regions in each direction: z and r, or x, y and z, or r
    vector<EGS_Float> walk_bounds[3]; ///< planes, or squares of the radii (from 0), in each direction
    EGS_Float walk_src_r2, walk_src_z0, walk_src_z1; ///< cylinder around the source
    EGS_I64 walk_count, walk_voxels;
    bool walk_src_known; ///< the cylinder was found
    void initPhotonWalk(EGS_Input *vr);
    string setupPhotonWalk();
    EGS_Vector walkPoint(int ir, EGS_Float f0, EGS_Float f1, EGS_Float f2) const; ///< the point of region ir at these fractions (0 to 1) of its volume
    template <class Path> bool walkAlong(Path &path, EGS_Float tend, EGS_Float tsrc, EGS_Float f);
    bool inWalkCylinder(const EGS_Vector &x) const;
    string walkSourceOutside(const EGS_Vector &x) const; ///< the message for a part of the source at x

    GeomInfo ginfo; ///< meta data about the geometries

    EB_Phantom *gcr_phantom;  ///< phantom object to use in getCurrentResult (defaults to 1st phantom)
    int gcr_phantom_reg; ///< region of phantom to use for getCurrentResult (default to 0)

    map<string, vector<int> > extra_scoring_reg;
    map<string, vector<EGS_Float> > extra_scoring_vols;
    map<string, vector<EGS_Float> > extra_scoring_mass;
    map<string, EGS_ScoringArray* > extra_scoring_doses;
    map<string, EGS_ScoringArray* > extra_scoring_doses_edep;

    ebvolcor::Results  source_vc_results;  ///< results from source volume correctio box phantom
    ebvolcor::Results  gen_vc_results; ///< results from general volume correction
    ebvolcor::FileResults  file_vc_results; ///< results from precomputed volume correction

    Publisher pevent_pub; ///< Particle event publisher

    EB_TimingTree timing_blocks; ///< Track CPU times of various functions

    vector<EB_UnknownInput> unknown_inputs; ///< inputs that nothing reads
    bool strict_input; ///< stop if there are unknown inputs

    string input_path; ///< path of the input file
    EB_Origin origin; ///< the input and the code of this run
    vector<EB_Origin> origins_read; ///< the different ones of the results read from egsdat files
    int n_egsdat_read; ///< number of egsdat files in the results
    EB_JSONObject transport_metadata; ///< transport parameters in use

    int n_jobs_combined; ///< number of parallel jobs in the results, 0 if they are not combined

    StepCounter steps_in_sources;
    StepCounter steps_in_phantoms;
    StepCounter steps_in_other;

    igzstream *gz_data_in;  ///< GZip file for outputing egsdat

    /*! \brief set up Phantom objects for any geometries that user has
     * requested scoring for */
    int createPhantoms();


    /*! \brief the volume that the input gives for a region of a phantom */
    struct GivenVolume {
        EB_Phantom *phantom;
        int region;
        EGS_Float volume;
    };

    /*! \brief read the `phantom region volumes` blocks */
    void readGivenVolumes(EGS_Input *vol_cor_inp, vector<GivenVolume> &given);

    /*! \brief stop if copies of a phantom are at several positions, unless
     * the input gives the volume of each of its regions */
    void checkPhantomPositions(const vector<GivenVolume> &given);

    /*! \brief warn about the regions of a phantom that need a volume from the
     * input and have none, except those in which no dose is scored anyway */
    void warnRegionsWithoutVolume(EB_Phantom *phant);

    /*! \brief warn about phantoms of a superposition run with voxels that a
     * source can be in, whose volumes are corrected without a source volume
     * correction */
    void warnSourceVolumesMissing();

    /*! \brief run the volume correction routines */
    int correctVolumes();

    /* \brief check sources for overlap using a simple MC routine */
    int checkSourceOverlaps(EGS_Input *);

    /*! \brief track length scoring initialization  */
    void initTrackLengthScoring(EGS_Input *);

    /*! \brief load muen data for requested media */
    void initMuenData(EGS_Input *);

    /*! \brief set up whether to output extra info files*/
    void initOutputFiles(EGS_Input *);

    /*! \brief set up phsp scoring*/
    void initPHSPScoring(EGS_Input *);

    /*! \brief energy deposition scoring initialization  */
    void initEDepScoring(EGS_Input *);

    /*! \brief energy deposition scoring initialization  */
    /*! \brief muen of a photon with an energy outside of the data: extrapolated
     * above them, or stops the run */
    EGS_Float muenOutsideData(const EGS_Interpolator *interp, EGS_Float gle);

    void initScatScoring(EGS_Input *);

    /*! \brief disable all ausgab calls*/
    void clearAusgabCalls();

    /*! \brief enable an array of ausgab calls */
    void enableAusgabCalls(int ncalls, AusgabCall calls[]);


    /*! \brief setup which phantom/region will be used for getCurrentResult */
    void initGCRScoring(EGS_Input *);

    /*! \brief setup any required ausgab calls
     *
     * For efficiency, only those ausgab calls which are
     * strictly neccessary should be enabled */
    void initAusgabCalls();

    /*! \brief Initialize dose scaling factor if requested */
    void initDoseScaling(EGS_Input *);

    /*! \brief Find the spectrum file of the simulation source in the source definition */
    void findRunSpectrum(EGS_Input *source_definition);

    /*! \brief Initialize cross section scaling if requested */
    void initXCCScaling(EGS_Input *);

    /*! \brief Initialize all spectrum scoring objects */
    void initSpectrumScoring(EGS_Input *);

    int initCrossSections();

    void discardTopParticle(int idisc=1);

    void calcEffectiveHistories();

    /*! \brief the number of statistically independent histories so far, which the
     * uncertainties are calculated with. Unlike the effective histories, it does
     * not count recycled particles. For a phase space source, these are the original
     * histories of the part of the file that was read, or the particles read if the
     * file does not tell which of them belong together and there are more of them. */
    EGS_I64 independentHistories() const;

    bool isStuck();

public:

    /*! \brief True if this was a "volume correction only" run and it is
     * complete: initSimulation then returns 1 to stop the run, although
     * nothing went wrong. */
    bool volumeCorrectionOnlyDone() const {
        return vc_only_done;
    }

    /*! \brief egs_brachy constructor */
    EB_Application(int argc, char **argv) :
        EGS_AdvancedApplication(argc,argv),
        run_mode(RM_NORMAL),
        escoring(),
        recycle_opts(0),
        mean_source_weight(1),
        active_source(0),
        phsp(0),
        combine_phsp(true),
        phsp_hist_start(0),
        phsp_hist_start_set(false),
        score_edep(0),
        score_scat(0),
        compton_np(0),
        compton_latch(0),
        compton_E(0),
        metadata_writer(this),
        output_3ddose_files(true),
        n_egsdat_read(0),
        n_jobs_combined(0),
        record_n_init(0),
        n_stuck(0),
        n_above_muen(0),
        max_gle_above_muen(-1E30),
        end_of_muen(0),
        n_geom_errors_read(0),
        superpos_geom(0),
        superpos_offset(0),
        phantom_geoms(),
        do_brem_split(false),
        nbr_split(1),
        do_bcse(false),
        bcse_factor(1),
        flu_cutoff(0),
        ginfo(),
        gcr_phantom(0), gcr_phantom_reg(0),
        gz_data_in(0),
        nsources(0),
        effective_histories(0) {

        for (int i=-1; i < 2; i++) {
            steps_in_sources[i] = 0;
            steps_in_phantoms[i] = 0;
            steps_in_other[i] = 0;
        }

        pevent_pub.subscribe(&latch_control, PARTICLE_ESCAPING_SOURCE);
        pevent_pub.subscribe(&latch_control, PARTICLE_ESCAPED_SOURCE);

        // EGS_Application only reads the first job number for a run that is one
        // of the jobs, but a run that combines them needs it as well
        string first_job;
        if (n_parallel > 0 && i_parallel == 0 && getArgument(argc, argv, "-f", "--first-job", first_job)) {
            first_parallel = max(1, atoi(first_job.c_str()));
        }

        origin.setCode();

        // now, since the file can be edited during the run
        if (input_file.size() > 0) {
            input_path = inputFilePath(argc, argv, app_dir);
            origin.input_sha256 = sha256File(input_path);
            origin.resolved_input_sha256 = resolvedInputSHA256(input_path);
        }
    }

    /*! \brief egs_brachy destructor */
    ~EB_Application() {

        for (vector<EB_Phantom>::size_type pp=0; pp < phantom_geoms.size(); pp++) {
            delete phantom_geoms[pp];
        }
        phantom_geoms.clear();

        map<int, EGS_Interpolator *>::iterator mit = media_muen.begin();
        for (; mit != media_muen.end(); mit++) {
            delete mit->second;
        }
        media_muen.clear();
        media_muen_by_index.clear();


        for (vector<EGS_AffineTransform *>::size_type st=0; st < source_transforms.size(); st++) {
            delete source_transforms[st];
        }
        source_transforms.clear();

        for (map<string, EGS_ScoringArray* >::iterator sa=extra_scoring_doses.begin(); sa != extra_scoring_doses.end(); sa++) {
            delete sa->second;
        }
        extra_scoring_doses.clear();

        for (map<string, EGS_ScoringArray* >::iterator sa=extra_scoring_doses_edep.begin(); sa != extra_scoring_doses_edep.end(); sa++) {
            delete sa->second;
        }
        extra_scoring_doses_edep.clear();

        if (phsp) {
            delete phsp;
        }

        if (escoring) {
            delete escoring;
        }

        vector<BaseSpectrumScorer *>::iterator it = spectrum_scorers.begin();
        for (; it != spectrum_scorers.end(); it++) {
            delete *it;
        }
        spectrum_scorers.clear();

        if (recycle_opts) {
            delete recycle_opts;
        }

        if (base_transform_inv) {
            delete base_transform_inv;
        }

        if (gz_data_in) {
            delete gz_data_in;
        }

    };

    int nsources; ///< total number of particle sources in current simulation

    EGS_Float effective_histories;

    Latch latch_control;

    /*! \brief Print information about the egs_brachy user code */
    void describeUserCode() const;

    /*! \brief Describe the simulation

      Add extra information to egs_applications describeSimulation
     */
    void describeSimulation();

    void printIncludedFiles();

    /*! \brief set the run mode and then call EGS_AdvancedApplication::initSimulation */
    int initSimulation();

    /*! \brief Look for unknown inputs. This has to be done before anything else
     * reads the input, because input blocks are removed from it as they are read */
    void checkInput();

    /*! \brief Print the unknown inputs found by checkInput, and stop if
     * 'strict input' is on */
    void reportUnknownInputs();

    /*! \brief egs_brachy specific run control initialization */
    int initRunControl();

    /*! \brief Get run mode from the input file */
    int initRunMode();

    /*! \brief initialze all scoring and variance reduction parameters */
    int initScoring();

    /*! \brief initialze all variance reduction parameters */
    int initVarianceReduction();

    /*! \brief Check that the source is symmetric about its axis, for recycled
     * particles that are rotated about it. If it is not, stops a new simulation
     * unless the user allows it, and gives a warning otherwise. */
    void checkSourceSymmetry();

    /*! \brief Initialize Russian roulette variance reduction if requested */
    int initRussianRoulette(EGS_Input *);

    /*! \brief Initialize BCSE variance reduction if requested */
    int initBCSE(EGS_Input *);

    /*! \brief user scoring of dose, spectra etc */
    int ausgab(int iarg);

    /*! \brief Photon walk: move the photon through several voxels
     * of a uniform rz, xyz or spherical phantom in one step, scoring its tracklength in
     * each. Returns false, with nothing changed, if it must take a normal step. */
    bool photonWalk();

    /*! \brief Output intermediate results.
     * The egs_brachy version outputs the standard egs++ data
     * along with egs_brachy specific information such as
     * phantom and spectrum scoring information.  egs_brachy
     * also allows you to output data in gzip format.
    */
    int outputData();

    /*! \brief helper function for outputData */
    int outputDataHelper(ostream *);

    /*! \brief helper function for outputData */
    int egsApplicationOutputData(ostream *);

    /*! \brief helper function for outputData */
    int egsAdvApplicationOutputData(ostream *);

    /*! \brief helper function for outputData */
    int egsBrachyOutputData(ostream *);

    /*! \brief Read data required for restarting simulations.
     *
     * */
    int readData();

    /*! \brief helper function for outputData */
    int readDataHelper(istream *);

    /*! \brief helper function for outputData */
    int egsApplicationReadData(istream *);

    /*! \brief helper function for outputData */
    int egsAdvApplicationReadData(istream *);

    /*! \brief helper function for outputData */
    int egsBrachyReadData(istream *);

    int combineResults();

    /*! \brief Geometry errors of the whole run, including those read from egsdat files */
    EGS_I64 geometryErrors() const {
        return n_geom_errors_read + run->geomErrorCount;
    }

    /*! \brief Read the number of geometry errors and stuck particles at the
     * end of an egsdat file and add them to the current ones */
    void addErrorCounts(istream &data);

    /*! \brief Write the input and the code that the results come from at the
     * end of an egsdat file */
    void writeOrigins(ostream &data) const;

    /*! \brief Read what writeOrigins() wrote, and add it to origins_read */
    void addOrigins(istream &data);

    /*! \brief The input and the code of results that were read from egsdat
     * files, compared with those of this run. Reports differences in the log. */
    EB_JSONObject resultsReadMetadata();

    /*! \brief What is the same for all the output files. See EB_MetadataWriter */
    EB_JSONObject simulationMetadata();
    EB_JSONObject varianceReductionMetadata();
    EB_JSONObject volumeCorrectionMetadata();
    EB_JSONObject performanceMetadata();

    /*! \brief Reset the application to a 'pristine' state.
     * Adapted from egs_application.cpp to allow combining
     * in text or gzip format.
     */
    void resetCounter();

    /*! \brief Add data from a parallel job.
     * Add standard egs++ data as well as egs_brachy specific scoring
     * information.
    */
    int addState(istream &data);


    /* \brief output any results to console */
    void outputResults();


    /*! \brief Reports the current results for this batch of the simulation */
    void getCurrentResult(double &sum, double &sum2, double &norm,
                          double &count);

    /*! \brief takes a phantom geometry name and returns the EB_Phantom object */
    EB_Phantom* getPhantomByName(string name);

    /*! \brief Set the cut-off energies and the range rejection of the region
     * that a particle starts in, or enters: those of the sources can differ
     * from the global ones */
    virtual void startNewParticle();
    virtual void enterNewRegion();

    /*! \brief Set the range rejection of region ireg of the simulation geometry */
    void setRangeRejection(int ireg);

    virtual int runSimulation();

    string getOutputVolcorFormat() {
        return output_volcor_format;
    }

    int howManyJobsDone();

    /*! \brief Is this job combining the results of a parallel run? */
    bool isFinalJob() const {
        return final_job;
    }

    bool scoresPhaseSpace() const {
        return phsp != 0;
    }

    /*! \brief Combine the phase space files of the jobs too when their results
     * are combined? They are by default. */
    void setCombinePhaseSpaces(bool combine) {
        combine_phsp = combine;
    }

protected:

    /*! \brief The weight that a history is started with
     *
     * This is the weight of the active source. With particle recycling, unless
     * it is a superposition run, the particles that leave the source are used
     * at every source location, whichever source is active: they start with the
     * mean weight of the sources, which is not 0 when that of a source is. */
    EGS_Float historyWeight();

    void addRecycledParticlesToStack(EGS_Particle *p, bool new_hist=false);
    void copyParticleToSourceLoc(EGS_Particle *p, int source, bool kill_orig, bool rotate, EGS_Float new_wt);

    void doPhotonSplitting(int);


    /* \brief initialize a single shower history.
     *
     * Particle is initiated from source and then transformed to location
     * of next source */
    int simulateSingleShower();
    int startNewShower();

    /*! \brief override default initGeometry so we can manually create our own geometry.
     *
     * This allows us to track region numbers for each geometry object individually
     */
    int initGeometry();


    /* \brief override default initSource to allow us to get source position weighting */
    int initSource();


    /*! \brief read in the location of all particle sources and optionally
     * apply a source coordinate transform mapping local placements to world
     * coordinates */
    int initSourceTransforms();

    /* \brief take an input containging multiple `transformation` input blocks
     * and return a vector of pointers to the generated transforms.
     */
    vector<EGS_AffineTransform *> createTransforms(EGS_Input *input);

};

class EB_UniformRunControl : public EGS_RunControl {

public:

    EB_UniformRunControl(EB_Application *app, string egsdat_format);
    ~EB_UniformRunControl() {};

    void  describeRCO();

    int  startSimulation();

    /*!  \brief Uses 'watcher' jobs to determine if the simulation has finished.

    If the current job is a 'watcher' job, it waits for some time before issuing
    the signal to recombine all available parallel jobs. While waiting, it logs
    how many of the other jobs have finished. If all jobs complete while
    waiting, the 'watcher' job combines all results and exits. If not, it
    combines the jobs that have finished, is called a second time, and waits
    again for the others. It then combines the results again each time that more
    jobs have finished, unless the option to check for finished jobs is off.
    There is no second wait if the phase space files of the jobs are deleted
    once combined: they cannot be combined again.

    */
    int  finishSimulation();

protected:

    EB_Application *app; 

    string output_egsdat_format; ///< text or gzip
    
    int milliseconds;   // time interval for checking
    // if all jobs finished (default 1000 ms)

    int check_intervals;// Number of intervals to check
    // if all jobs done (default 5)

    int    njob;
    int    npar;
    int    ipar;
    int    ifirst;
    bool   check_egsdat;// If true, a 'watcher' job checks which jobs have finished
    bool   watcher_job; // If true, job is a 'watcher'
};

#endif
