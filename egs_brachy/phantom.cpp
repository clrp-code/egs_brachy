/*
################################################################################
#
#  egs_brachy phantom.cpp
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

/*! \file phantom.cpp
 * \author Randle Taylor (randle.taylor@gmail.com)
 * \brief Implementation of phantom objects
 *
 */
#include <algorithm>
#include <vector>
#include <fstream>
#include "phantom.h"
#include <iomanip>
#include "gzstream.h"
#include "latch.h"
#include "egs_run_control.h"
#include "egs_constants.h"
#include "egs_rz/egs_rz.h"



/* Used internally for keeping track of results for regions, allowing us
 * to sort by dose etc */
struct RegionResult {

    int reg;
    double volume;
    double volume_unc;

    double tlen;
    double tlen_err;

    double edep;
    double edep_err;

};


/* comparison function useful for sorting vectors of RegionResults */
bool tlenRegTopResultCompare(const RegionResult &firstElem, const RegionResult &secondElem) {
    return firstElem.tlen > secondElem.tlen;
}

bool edepRegTopResultCompare(const RegionResult &firstElem, const RegionResult &secondElem) {
    return firstElem.edep > secondElem.edep;
}



/* utility function for replacing spaces with underscores in a string */
string space2underscore(std::string text) {
    for (std::string::iterator it = text.begin(); it != text.end(); ++it) {
        if (*it == ' ') {
            *it = '_';
        }
    }
    return text;
}

/* geometries that support getting regional volume/mass can be used as phantoms
 * without specifying their volumes. Other geometry type need to have their
 * volumes specified using `phantom region volumes` inputs.
 * */
const string EB_Phantom::autovol_phantom_geom_types[] = {"EGS_cSpheres", "EGS_cSphericalShell", "EGS_XYZGeometry", "EGS_XYZGeometryT", "EGS_RZ"};


/* geometries that support 3ddose files */
const string EB_Phantom::threeddose_geom_types[] = {"EGS_cSpheres", "EGS_cSphericalShell", "EGS_XYZGeometry", "EGS_XYZGeometryT", "EGS_RZ"};

/* initializer for phantom class */
EB_Phantom::EB_Phantom(EGS_Application *parent, EGS_BaseGeometry *geom, set<int> global_regions, int nsource,
                       Publisher *pub) :
    app(parent), tlen_score(0), edep_score(0),
    prim_score(0), sscat_score(0), mscat_score(0),
    nsources(nsource),
    dose_scale(1.),
    absolute_dose(false),
    total_radiant_e(0),
    cur_history(0),
    publisher(pub),
    geometry(geom), global_regions(global_regions),
    metadata_writer(0) {

    n_regions = geom->regions();
    scoring_norm_ready = false;

    global_reg_start = *global_regions.begin();
    global_reg_stop = *global_regions.rbegin();
    // a phantom placed more than once has regions of other geometries
    // between its first and last region
    in_phantom.assign(global_reg_stop - global_reg_start + 1, 0);
    for (set<int>::const_iterator r = global_regions.begin(); r != global_regions.end(); ++r) {
        in_phantom[*r - global_reg_start] = 1;
    }
    needs_user_geoms = needsUserVolumes(geom->getType());
    source_volumes_known = false;
    min_volume_fraction = 0;
    has_one_position = true;
    can_write_3ddose = canWrite3ddose(geom->getType());

    publisher->subscribe(this, NEW_HISTORY);

}

void EB_Phantom::update(EB_Message message, void *data) {
    if (message == NEW_HISTORY) {
        setHistory(*((EGS_I64 *)data));
    } else if (message == PARTICLE_ESCAPING_SOURCE) {
        EGS_Particle *p = static_cast<EGS_Particle *>(data);
        // radiant energy does not include the rest mass of electrons and positrons
        const EGS_Float rest_mass = p->q != 0 ? the_useful->prm : 0;
        total_radiant_e += (p->E - rest_mass)*p->wt;
    }
}

void EB_Phantom::scoreTlen(int ir, EGS_Float dose, EGS_Particle *p) {
    if (ir < 0 || ir >= n_regions) {
        egsFatal("bad %d \n", ir);
    }

    if (tlen_score) {
        tlen_score->score(ir, dose);
    }

    if (prim_score) {

        if (Latch::isPrimary(p)) {
            prim_score->score(ir, dose);
        } else if (Latch::isSingleScat(p)) {
            sscat_score->score(ir, dose);
        } else if (Latch::isMultScat(p)) {
            mscat_score->score(ir, dose);
        }
    }
}

/*! \brief add energy deposition dose to region ir */
void EB_Phantom::scoreEdep(int ir, EGS_Float dose) {
    if (edep_score) {
        edep_score->score(ir, dose);
    }
}

/*! \brief add energy deposition dose to region ir */
void EB_Phantom::setDoseScale(EGS_Float scale) {
    dose_scale = scale;
}

void EB_Phantom::setAbsoluteDose(bool absolute) {
    absolute_dose = absolute;
}

bool EB_Phantom::needsUserVolumes(const string &geom_type) {
    // Check if the input geometry is one that egs_brachy can handle

    int end = (int)(sizeof(autovol_phantom_geom_types)/sizeof(string));

    for (int i=0; i<end; i++) {
        if (autovol_phantom_geom_types[i] == geom_type) {
            return false;
        }
    }

    return true;
}

bool EB_Phantom::canWrite3ddose(const string &geom_type) {
    // Check if the input geometry is one that egs_brachy can handle

    int end = (int)(sizeof(threeddose_geom_types)/sizeof(string));

    for (int i=0; i<end; i++) {
        if (threeddose_geom_types[i] == geom_type) {
            return true;
        }
    }

    return false;
}

void EB_Phantom::checkVolumeRegion(int ir, set<int> &seen, const string &where) {

    string problem;
    if (ir < 0 || ir >= n_regions) {
        problem = "is not in the phantom, whose regions are 0 to " + to_string(n_regions - 1);
    } else if (!geometry->isRealRegion(ir)) {
        problem = "is a number that egs++ leaves unused in this phantom";
    } else if (!seen.insert(ir).second) {
        problem = "is given more than once";
    }
    if (!problem.empty()) {
        egsFatal("\nThe volumes of the phantom '%s' in %s:\nregion %d %s.\n"
                 "The region numbers are those of the regions in the phantom, not in the\n"
                 "simulation geometry.\n",
                 geometry->getName().c_str(), where.c_str(), ir, problem.c_str());
    }
}

vector<int> EB_Phantom::getRegionsWithCorrections() {
    vector<int> regs;
    for (std::map<int, double>::iterator it=corrected_volumes.begin(); it != corrected_volumes.end();  ++it) {
        regs.push_back(it->first);
    }
    return regs;
}

void EB_Phantom::setCorrectedVolume(int ir, double corrected_vol, double unc) {
    corrected_volumes[ir] = corrected_vol;
    volume_uncertainty[ir] = unc;
    volumes_left.erase(ir);
    given_volumes.erase(ir);
    file_volumes.erase(ir);
    scoring_norm_ready = false;
}

void EB_Phantom::fillScoringNorms() {
    scoring_volume.clear();
    scoring_mass.clear();
    if (tlen_score) {
        scoring_volume.resize(n_regions);
        for (int ir = 0; ir < n_regions; ir++) {
            scoring_volume[ir] = getCorrectedVolume(ir);
        }
    }
    if (edep_score) {
        scoring_mass.resize(n_regions);
        for (int ir = 0; ir < n_regions; ir++) {
            scoring_mass[ir] = getRealMass(ir);
        }
    }
    scoring_norm_ready = true;
}

void EB_Phantom::setGivenVolume(int ir, double volume, double unc) {
    setCorrectedVolume(ir, volume, unc);
    source_volumes.erase(ir);
    given_volumes.insert(ir);
}

void EB_Phantom::setFileVolume(int ir, double volume, double unc) {
    setCorrectedVolume(ir, volume, unc);
    file_volumes.insert(ir);
}

void EB_Phantom::setVolumeLeft(int ir, double volume) {
    if (volume != getCorrectedVolume(ir)) {
        volumes_left[ir] = volume;
    }
}

double EB_Phantom::getVolumeLeft(int ir) {
    std::map<int, double>::const_iterator left = volumes_left.find(ir);
    return left == volumes_left.end() ? getCorrectedVolume(ir) : left->second;
}

/* turn on interaction scoring */
void EB_Phantom::enableTLenScoring() {
    if (!tlen_score) {
        tlen_score = new EGS_ScoringArray(geometry->regions());
    }
}

/* turn on interaction scoring */
void EB_Phantom::enableInteractionScoring() {
    if (!edep_score) {
        edep_score = new EGS_ScoringArray(geometry->regions());
    }
}

/* turn on interaction scoring */
void EB_Phantom::enableScatterScoring() {
    if (!prim_score) {
        prim_score = new EGS_ScoringArray(geometry->regions());
        sscat_score= new EGS_ScoringArray(geometry->regions());
        mscat_score= new EGS_ScoringArray(geometry->regions());

        publisher->subscribe(this, PARTICLE_ESCAPING_SOURCE);
    }
}

/* needs to be called at start of every history for every phantom for
 * proper scoring of statistics */
void EB_Phantom::setHistory(EGS_I64 current_case) {

    cur_history = current_case;

    if (tlen_score) {
        tlen_score->setHistory(current_case);
    }

    if (edep_score) {
        edep_score->setHistory(current_case);
    }

    if (prim_score) {
        prim_score->setHistory(current_case);
        sscat_score->setHistory(current_case);
        mscat_score->setHistory(current_case);
    }
}

void EB_Phantom::setEffectiveHistories(EGS_Float neff) {

    effective_histories = neff;
}

/* call to tell phantom to output its results */
void EB_Phantom::outputResults(int top_n, string output_3ddose, string output_egsphant, string output_voxinfo,
                               string output_volcor) {

    if (metadata_writer->isEnabled()) {
        phantom_metadata = phantomMetadata();
    }

    if (output_voxinfo == "text" || output_voxinfo == "gzip") {
        outputVoxelInfo(output_voxinfo);
    }

    if (output_volcor == "text" || output_volcor == "gzip") {
        outputVolumeCorrection(output_volcor);
    }

    vector<RegionResult> region_results = getRegionResults();

    if (top_n) {
        outputTopDoses(top_n, region_results);
    }

    if (can_write_3ddose && (output_3ddose == "text" || output_3ddose == "gzip")) {
        output3ddoseResults(output_3ddose);
    }

    if (can_write_3ddose &&  (output_egsphant== "text" || output_egsphant == "gzip")) {
        outputEGSPhant(output_egsphant);
    }

}
EGS_Float EB_Phantom::getRealRho(int ireg) {
    int med = geometry->medium(ireg);
    if (med < 0) { // vacuum
        return 0;
    }
    return geometry->getRelativeRho(ireg)*the_media->rho[med];
}


EGS_Float EB_Phantom::getRealMass(int ireg) {
    if (needs_user_geoms && !hasVolCor(ireg)) {
        return -1;
    }
    return getCorrectedVolume(ireg)*getRealRho(ireg);
}

EGS_Float EB_Phantom::getUncorrectedMass(int ireg) {
    return needs_user_geoms ? -1 : getUncorrectedVolume(ireg)*getRealRho(ireg);
}

EGS_Float EB_Phantom::getUncorrectedVolume(int ireg) {
    if (needs_user_geoms) {
        return -1;
    }
    EGS_Float volume = geometry->getVolume(ireg);
    return volume;
}

void EB_Phantom::setSourceVolume(int ir, int source, double volume, double unc) {
    if (volume > 0) {
        SourceVolume sv = {source, volume, unc};
        source_volumes[ir].push_back(sv);
    }
}

double EB_Phantom::getVolumeOfSources(int ir) {
    double sum = 0;
    std::map<int, std::vector<SourceVolume> >::const_iterator sv = source_volumes.find(ir);
    if (sv != source_volumes.end()) {
        for (size_t i = 0; i < sv->second.size(); i++) {
            sum += sv->second[i].volume;
        }
    }
    return sum;
}

EGS_Float EB_Phantom::getSuperpositionVolume(int ireg, int active_source, bool inactive_candidate) {

    EGS_Float corrected = getCorrectedVolume(ireg);
    if (needs_user_geoms || given_volumes.count(ireg)) {
        return corrected;
    }

    if (!source_volumes_known) {
        return inactive_candidate ? getUncorrectedVolume(ireg) : corrected;
    }

    std::map<int, std::vector<SourceVolume> >::const_iterator sv = source_volumes.find(ireg);
    if (sv == source_volumes.end()) {
        // no source is in the region
        return corrected;
    }
    EGS_Float others = 0;
    for (size_t i = 0; i < sv->second.size(); i++) {
        if (sv->second[i].source != active_source) {
            others += sv->second[i].volume;
        }
    }
    if (others <= 0) {
        // only the active source is in the region
        return corrected;
    }
    // only the volume of the active source is taken off
    EGS_Float nominal = getUncorrectedVolume(ireg);
    EGS_Float volume = min((EGS_Float)getVolumeLeft(ireg) + others, nominal);
    return volume > min_volume_fraction*nominal ? volume : 0;
}

bool EB_Phantom::sourceVolumesMissing(int ir) {
    return !needs_user_geoms && !source_volumes_known && hasVolCor(ir) && !given_volumes.count(ir);
}

EGS_Float EB_Phantom::getSuperpositionMass(int ireg, int active_source, bool inactive_candidate) {
    EGS_Float volume = getSuperpositionVolume(ireg, active_source, inactive_candidate);
    return volume > 0 ? volume*getRealRho(ireg) : -1;
}

bool EB_Phantom::hasVolCor(int ireg){
    return corrected_volumes.find(ireg) != corrected_volumes.end();
}

EGS_Float EB_Phantom::getCorrectedVolume(int ireg) {
    bool has_correction = hasVolCor(ireg);

    if (needs_user_geoms && !has_correction) {
        return -1;
    }
    return has_correction ? corrected_volumes[ireg] : getUncorrectedVolume(ireg);
}

EGS_Float EB_Phantom::getVolumeUncertainty(int ireg) {
    bool has_correction = hasVolCor(ireg);

    if (needs_user_geoms && !has_correction) {
        return -1;
    }
    return has_correction ? volume_uncertainty[ireg] : 0;
}

EGS_Float EB_Phantom::getDoseVolumeUncertainty(int ireg) {

    EGS_Float unc = getVolumeUncertainty(ireg);
    std::map<int, std::vector<SourceVolume> >::const_iterator sv = source_volumes.find(ireg);
    if (needs_user_geoms || sv == source_volumes.end()) {
        return unc;
    }
    std::map<int, double> unc2; // of the volume of each source, squared
    for (size_t i = 0; i < sv->second.size(); i++) {
        unc2[sv->second[i].source] += sv->second[i].unc*sv->second[i].unc;
    }
    if (unc2.size() < 2) {
        return unc;
    }

    // The volume with one source present is the full volume less that of the
    // source and what the extra correction takes off. With a file, it is the
    // volume in the file and those of the sources that are absent, whose
    // uncertainties are added up: they come from the same random points.
    const bool from_file = file_volumes.count(ireg) > 0;
    double fixed_unc = 0;
    if (from_file) {
        fixed_unc = unc*getCorrectedVolume(ireg);
    } else if (extra_unc.count(ireg)) {
        fixed_unc = extra_unc[ireg];
    }
    double sum = 0;
    for (std::map<int, double>::const_iterator u = unc2.begin(); u != unc2.end(); ++u) {
        sum += sqrt(u->second);
    }
    EGS_Float largest = -1;
    for (std::map<int, double>::const_iterator u = unc2.begin(); u != unc2.end(); ++u) {
        EGS_Float volume = getSuperpositionVolume(ireg, u->first, true);
        double sources_unc = from_file ? sum - sqrt(u->second) : sqrt(u->second);
        if (volume > 0) {
            largest = max(largest, (EGS_Float)(sqrt(fixed_unc*fixed_unc + sources_unc*sources_unc)/volume));
        }
    }
    return largest < 0 ? unc : largest;
}

void EB_Phantom::getCurrentScore(int ireg, double &sum, double &sum2) {
    if (tlen_score) {
        tlen_score->currentScore(ireg, sum, sum2);
    } else if (edep_score) {
        edep_score->currentScore(ireg, sum, sum2);
    } else {
        sum = 0;
        sum2 = 0;
    }

}

double EB_Phantom::getTlenNorm(EGS_I64 histories) {
    double eff_hist_norm = (double)effective_histories/histories;
    return EGS_MEV_PER_G_TO_GY*nsources*dose_scale/eff_hist_norm;
}

void EB_Phantom::getResult(EGS_ScoringArray *score, int ireg, string type, EGS_Float &r, EGS_Float &dr) {

    score->currentResult(ireg, r, dr);
    dr = r > 0 ? dr/r: 1;

    // scoring arrays are already normalized to number of statistically
    // independent histories

    // correct norm from per history to per effective history
    double eff_hist_norm = (double)effective_histories/cur_history;

    //egsInformation("Normalization: effective_histories %d, cur_history %d, eff_hist_norm %f\n",effective_histories, cur_history, eff_hist_norm);


    if (type == "tlen") {
        r *= EGS_MEV_PER_G_TO_GY*nsources*dose_scale/eff_hist_norm;
    } else if (type == "edep") {
        r *= EGS_MEV_PER_G_TO_GY*nsources*dose_scale/eff_hist_norm;
    } else { // scatter norm
        r *= (cur_history/total_radiant_e)*nsources*dose_scale/eff_hist_norm;
    }


}

// Note: this could be made more memory efficient by using an ordered set;
// For every iteration, insert new region result and then if the
// set has more than TOP_N results, reduce the size to TOP_N
vector<RegionResult> EB_Phantom::getRegionResults() {

    int nreg = geometry->regions();
    vector<RegionResult> region_results;

    // retrieve results and add to region_results to allow for sorting by top doses
    for (int ireg = 0; ireg < nreg; ireg++) {

        double result=0, dr=0;
        if (tlen_score) {
            getResult(tlen_score, ireg, "tlen", result, dr);
        }

        double result_edep=0, result_edep_dr=0;
        if (edep_score) {
            getResult(edep_score, ireg, "edep", result_edep, result_edep_dr);
        }

        EGS_Float volume = getCorrectedVolume(ireg);
        EGS_Float dv = getVolumeUncertainty(ireg);

        RegionResult regr = { ireg, volume, dv, result, dr, result_edep, result_edep_dr };
        region_results.push_back(regr);

    }

    return region_results;

}

/* output statistics about dose arrays */
EB_JSONObject EB_Phantom::outputDoseStats(EGS_ScoringArray *score, string type) {

    int nreg = score->regions();

    EGS_Float avg_dose=0, // average dose
              avg_dose_err=0,  // average uncertainty on dose
              avg_tot_err=0,  // average uncertainty on dose

              avg_dose_gt_0=0, // average non zero dose
              avg_dose_gt_0_err=0,  // average uncertainty on non zero doses
              avg_tot_gt_0_err=0,  // average total error on non zero doses

              avg_dose_gt_20=0,  // average dose > 20% max dose
              avg_dose_gt_20_err=0,  // average uncertainty on doses > 20% max dose
              avg_tot_gt_20_err=0,  // average total uncertainty on doses > 20% max dose

              avg_vol_err=0,  // average uncertainty of volume corrections (only includes regions which have volume corrections)
              avg_vol_err_0=0,  // average uncertainty of volume corrections (only includes regions which have volume corrections)
              avg_vol_err_99=0,  // average uncertainty of volume corrections where Vcor / Vnominal > 0.01
              avg_vol_err_50=0,  // average uncertainty of volume corrections where Vcor / Vnominal > 0.001
              avg_vol_err_d20=0  // average uncertainty of volume corrections where D > 0.2*Dmax
            ;

    int n_gt_0=0,  // # of voxels with non zero dose
        n_gt_20=0, // # of voxels with dose >= 20% Dmax
        n_vol_cor=0,   // # of voxels with a volume correction
        n_vol_cor_no_dose=0,   // # of voxels with a volume correction but no dose scored
        n_vol_cor_d20=0,   // # of voxels with a volume correction and D > 0.2*Dmax
        n_vol_cor_0=0,   // # of voxels with a volume correction and dose scored
        n_vol_cor_99=0,  // # of voxels with less than 99% coverage
        n_vol_cor_50=0,  // # of voxels with less than 99.9% coverage
        n_vol_cor_1000=0; // # of voxels with less than 100% coverage


    // first find max dose so we can check voxels for >= 20% Dmax
    EGS_Float max_dose = 0;
    // find max dose so e
    for (int i=0; i < nreg; i++) {
        EGS_Float r, dr;
        getResult(score, i, type, r, dr);
        max_dose = max(max_dose, r);
    }


    for (int i=0; i < nreg; i++) {

        EGS_Float dose, dose_err;

        getResult(score, i, type, dose, dose_err);


        double vol_nom = getUncorrectedVolume(i);
        double vol_cor = getCorrectedVolume(i);
        double vol_err = getVolumeUncertainty(i);
        double dose_vol_err = getDoseVolumeUncertainty(i);
        bool has_vol_cor = hasVolCor(i);

        if (vol_cor <= 0){
            n_vol_cor_1000++;
        }

        // vol cor stats
        if (has_vol_cor){

            n_vol_cor++;
            avg_vol_err += vol_err;

            if (dose > 0){
                n_vol_cor_0++;
                avg_vol_err_0 += vol_err;
            }else{
                n_vol_cor_no_dose++;
            }

            if (dose > 0 && (vol_cor / vol_nom <= 0.500)){
                n_vol_cor_50++;
                avg_vol_err_50 += vol_err;
            }

            if (dose > 0 && (vol_cor / vol_nom <= 0.01)){
                n_vol_cor_99++;
                avg_vol_err_99 += vol_err;
            }

        }

        // all voxels including zero doses
        avg_dose += dose;
        avg_dose_err +=  dose_err;
        avg_tot_err += sqrt(dose_err*dose_err + dose_vol_err*dose_vol_err);

        // all non zero doses
        if (dose > 0){
            n_gt_0++;
            avg_dose_gt_0 += dose;
            avg_dose_gt_0_err += dose_err;
            avg_tot_gt_0_err += sqrt(dose_err*dose_err + dose_vol_err*dose_vol_err);
        }

        // Doses >= 0.2
        if (dose >= max_dose*0.20) {
            n_gt_20++;
            avg_dose_gt_20 += dose;
            avg_dose_gt_20_err += dose_err;
            avg_tot_gt_20_err += sqrt(dose_err*dose_err + dose_vol_err*dose_vol_err);
            if (has_vol_cor){
                avg_vol_err_d20 += vol_err;
                n_vol_cor_d20++;
            }
        }

    }

    string units = absolute_dose ? "Gy" : "Gy/hist";
    if (type == "pr" || type == "ss" || type == "ms" || type == "to") {
        units = "Gy/R";
        egsInformation("\n    Total radiant energy                          =  %.3G MeV\n", total_radiant_e);
    }

    egsInformation("\n    Dose Scaling                                  =  %.6G%s\n", dose_scale,
                   absolute_dose ? " (absolute dose in Gy)" : "");

    egsInformation("\n    # of voxels with vol corrections              =  %d / %d (%.3F%)\n", n_vol_cor, nreg, 100.*n_vol_cor/nreg);
    egsInformation("    # of voxels with vol correction & D > 0       =  %d / %d (%.3F%)\n", n_vol_cor_0, nreg, 100.*n_vol_cor_0/nreg);
    egsInformation("    # of voxels with vol correction & D = 0       =  %d / %d (%.3F%)\n", n_vol_cor_no_dose, nreg, 100.*n_vol_cor_no_dose/nreg);

    egsInformation("    Average error on vol correction where:\n");
    egsInformation("       D > 0 & at least 0%% of voxel covered       =  %.2F% (%d voxels)\n",
        n_vol_cor_0 > 0 ? 100.*avg_vol_err_0/n_vol_cor_0 : 0, n_vol_cor_0);
    egsInformation("    Average error on vol corrections where:\n");
    egsInformation("       D > 0 & at least 50%% of voxel covered      =  %.2F% (%d voxels)\n",
        n_vol_cor_50 > 0 ? 100.*avg_vol_err_50/n_vol_cor_50 : 0, n_vol_cor_50);
    egsInformation("    Average error on vol corrections where:\n");
    egsInformation("       D > 0 & at least 99%% of voxel covered      =  %.2F% (%d voxels)\n",
        n_vol_cor_99 > 0 ? 100.*avg_vol_err_99/n_vol_cor_99 : 0, n_vol_cor_99);

    egsInformation("\n    Max dose                                      =  %.5E %s\n", max_dose, units.c_str());
    egsInformation("    # of voxels with D > 0                        =  %d / %d (%.3G%)\n", n_gt_0, nreg, 100.*n_gt_0/nreg);
    egsInformation("    # of voxels with D = 0                        =  %d / %d (%.3G%)\n", nreg  - n_gt_0, nreg, 100.*(nreg - n_gt_0)/nreg);
    egsInformation("    Average dose for D > 0                        =  %.5E %s\n", avg_dose_gt_0 / n_gt_0, units.c_str());
    egsInformation("    Average dose for D >= 0                       =  %.5E %s\n", avg_dose / nreg, units.c_str());
    egsInformation("    Average error on dose for D > 0               =  %.2F%\n",
        n_gt_0 ? 100.*avg_dose_gt_0_err / n_gt_0 : 0);
    egsInformation("    Average error on vol cors for D > 0           =  %.2F% (%d voxels)\n",
       n_vol_cor_0 ? 100.*avg_vol_err_0 / n_vol_cor_0 : 0, n_vol_cor_0);
    egsInformation("    Average total error on dose for D > 0         =  %.2F%\n",
        n_gt_0 ? 100.*avg_tot_gt_0_err / n_gt_0 : 0);

    egsInformation("\n    20%% of Dmax                                   =  %.5E %s\n", 0.2*max_dose, units.c_str());
    egsInformation("    # of voxels with D >= 20%%*Dmax                =  %d / %d (%.3G%)\n", n_gt_20, nreg, 100.*n_gt_20/nreg);
    egsInformation("    Average dose for D > 20%%*Dmax                 =  %.5E %s\n", avg_dose_gt_20 / n_gt_20, units.c_str());
    egsInformation("    Average error on doses for D >= 20%%*Dmax      =  %.2F%\n",
        n_gt_20 ? 100.*avg_dose_gt_20_err / n_gt_20 : 0);
    egsInformation("    Average error on vol cors for D >= 20%%*Dmax   =  %.2F% (%d voxels)\n",
        n_vol_cor_d20 ? 100.*avg_vol_err_d20 / n_vol_cor_d20 : 0, n_vol_cor_d20);
    egsInformation("    Average total error on dose for D >= 20%%*Dmax =  %.2F%\n",
       n_gt_20 ? 100.*avg_tot_gt_20_err / n_gt_20 : 0);

    EB_JSONObject summary;
    summary.add("maximum dose", max_dose, EB_JSONObject::RESULT_DIGITS);
    summary.add("voxels with dose", n_gt_0);
    summary.add("voxels with at least 20% of the maximum dose", n_gt_20);
    if (n_gt_0 > 0) {
        summary.add("mean uncertainty of voxels with dose / %", 100.*avg_tot_gt_0_err/n_gt_0, EB_JSONObject::UNCERTAINTY_DIGITS);
        summary.add("mean uncertainty of voxels with at least 20% of the maximum dose / %", 100.*avg_tot_gt_20_err/n_gt_20, EB_JSONObject::UNCERTAINTY_DIGITS);
    }
    summary.add("voxels with volume correction", n_vol_cor);
    if (n_vol_cor > 0) {
        summary.add("mean uncertainty of corrected volumes / %", 100.*avg_vol_err/n_vol_cor, EB_JSONObject::UNCERTAINTY_DIGITS);
    }
    return summary;

}

EB_JSONObject EB_Phantom::phantomMetadata() {

    const string type = geometry->getType();
    const int nreg = geometry->regions();

    EB_JSONObject phantom;
    phantom.add("name", geometry->getName());
    phantom.add("type", type);
    phantom.add("voxels", nreg);
    bool volumes_known = true;
    for (int ir=0; ir < nreg && volumes_known; ir++) {
        volumes_known = getCorrectedVolume(ir) >= 0;
    }
    if (volumes_known) {
        phantom.add("mean voxel volume / cm^3", avgVoxelVol(), EB_JSONObject::RESULT_DIGITS);
    } else {
        phantom.addUnknown("mean voxel volume / cm^3");
    }

    // the bounds of the other types are not available or not correct
    vector<pair<string, int> > directions;
    if (type == "EGS_XYZGeometry") {
        directions.push_back(make_pair(string("x"), (int)XDIR));
        directions.push_back(make_pair(string("y"), (int)YDIR));
        directions.push_back(make_pair(string("z"), (int)ZDIR));
    } else if (type == "EGS_RZ") {
        directions.push_back(make_pair(string("r"), (int)EGS_RZGeometry::RDIR));
        directions.push_back(make_pair(string("z"), (int)EGS_RZGeometry::ZDIR));
    } else if (type == "EGS_cSphericalShell" || type == "EGS_cSpheres") {
        directions.push_back(make_pair(string("r"), 0));
    }
    for (size_t d=0; d < directions.size(); d++) {
        const int dir = directions[d].second;
        const int n = geometry->getNRegDir(dir);
        vector<EGS_Float> range;
        range.push_back(geometry->getBound(dir, 0));
        range.push_back(geometry->getBound(dir, n));
        phantom.add("voxels along " + directions[d].first, n);
        phantom.add(directions[d].first + " range / cm", range);
    }

    // the ranges are those before the transformation of the geometry that holds the phantom
    if (!has_one_position) {
        phantom.add("at more than one position", true);
    } else if (to_simulation.hasTranslation() || to_simulation.hasRotation()) {
        const EGS_Vector &t = to_simulation.getTranslation();
        const EGS_RotationMatrix &r = to_simulation.getRotation();
        EB_JSONObject position;
        position.add("rotation matrix by rows", vector<EGS_Float> {
            r.xx(), r.xy(), r.xz(), r.yx(), r.yy(), r.yz(), r.zx(), r.zy(), r.zz()
        });
        position.add("translation / cm", vector<EGS_Float> {t.x, t.y, t.z});
        phantom.add("position in the simulation geometry", position);
    }

    // number of voxels and lowest and highest density of each medium
    map<int, int> n_voxels;
    map<int, pair<EGS_Float, EGS_Float> > densities;
    for (int i=0; i < nreg; i++) {
        const int medium = geometry->medium(i);
        if (medium < 0) {
            n_voxels[-1]++;
            continue;
        }
        const EGS_Float rho = getRealRho(i);
        if (n_voxels[medium]++ == 0) {
            densities[medium] = make_pair(rho, rho);
        } else {
            densities[medium].first = min(densities[medium].first, rho);
            densities[medium].second = max(densities[medium].second, rho);
        }
    }
    EB_JSONObject media;
    for (map<int, int>::iterator it=n_voxels.begin(); it != n_voxels.end(); ++it) {
        EB_JSONObject medium;
        medium.add("voxels", it->second);
        if (it->first >= 0) {
            const pair<EGS_Float, EGS_Float> &rho = densities[it->first];
            if (rho.first == rho.second) {
                medium.add("density / (g/cm^3)", rho.first);
            } else {
                medium.add("lowest density / (g/cm^3)", rho.first);
                medium.add("highest density / (g/cm^3)", rho.second);
            }
        }
        media.add(it->first >= 0 ? EGS_BaseGeometry::getMediumName(it->first) : "vacuum", medium);
    }
    phantom.add("media", media);
    return phantom;
}

/* output Top N doses for tracklength and interaction scoring */
void EB_Phantom::outputTopDoses(int top_n, vector<RegionResult> region_results) {

    top_n = min(top_n, geometry->regions());

    string fmt = "\n\nTop %d dose results for geometry named '%s'";
    if (fabs(dose_scale -1) > 1E-10) {
        fmt += " (scaled)";
    }

    egsInformation((fmt+"\n").c_str(), top_n, (geometry->getName()).c_str());

    string title = absolute_dose ? (
        " Region  Med #          Volume (Nominal) / cm^3         Tracklength Dose / Gy (Derr, Verr)          "
        "Interaction Dose / Gy (Derr, Verr)\n"
    ) : (
        " Region  Med #          Volume (Nominal) / cm^3         Tracklength Dose / Gy/hist (Derr, Verr)     "
        "Interaction Dose / Gy/hist (Derr, Verr)\n"
    );
    egsInformation("%s\n", string(title.size()-1, '=').c_str());
    egsInformation(title.c_str());

    string sep(title.size()-1, '-');
    egsInformation((sep+"\n").c_str());

    // display top n results
    vector<RegionResult> top_results(top_n);
    if (!tlen_score && edep_score) {
        partial_sort_copy(region_results.begin(), region_results.end(), top_results.begin(), top_results.end(),
                          edepRegTopResultCompare);
    } else {
        partial_sort_copy(region_results.begin(), region_results.end(), top_results.begin(), top_results.end(),
                          tlenRegTopResultCompare);
    }

    for (vector<RegionResult>::iterator rrit=top_results.begin(); rrit!=top_results.end(); rrit++) {

        RegionResult rr = *rrit;

        double vol = getCorrectedVolume(rr.reg);
        double volume_unc = getVolumeUncertainty(rr.reg);
        double dv = getDoseVolumeUncertainty(rr.reg);
        double uncorvol = getUncorrectedVolume(rr.reg);
        double total_tlen_unc = std::sqrt(dv*dv + rr.tlen_err*rr.tlen_err);
        double total_edep_unc = std::sqrt(dv*dv + rr.edep_err*rr.edep_err);

        int med = geometry->medium(rr.reg);

        string fmt;
        if (total_tlen_unc > 0.001){
            fmt = "%7d  %5d %11.3E(%8.3E) +/- %6.2f%%    %12.3E +/- %6.2f%% (%6.2f%%, %6.2f%%)    %10.3E +/- %6.2f%% (%6.2f%%, %6.2f%%)\n";
        }else{
            fmt = "%7d  %5d %11.3E(%8.3E) +/- %6.3f%%    %11.4E +/- %6.3f%% (%6.3f%%, %6.3f%%)    %10.4E +/- %7.3f%% (%6.3f%%, %6.3f%%)\n";
        }
        egsInformation(
            fmt.c_str(),
            rr.reg,
            med,
            vol,
            uncorvol,
            100*volume_unc,
            rr.tlen,
            100*total_tlen_unc,
            100*rr.tlen_err,
            100*dv,
            edep_score ? rr.edep : 0,
            edep_score ? 100*total_edep_unc : 0,
            edep_score ? 100*rr.edep_err : 0,
            edep_score ? 100*dv : 0
        );
    }

}

void EB_Phantom::getScoringArrays(vector<EGS_ScoringArray *> &scores, vector<string> &types,
                                  vector<string> &descriptions) {

    if (tlen_score) {
        scores.push_back(tlen_score);
        types.push_back("tlen");
        descriptions.push_back("tracklength");
    }

    if (edep_score) {
        scores.push_back(edep_score);
        types.push_back("edep");
        descriptions.push_back("energy deposition");
    }

    if (prim_score) {
        scores.push_back(tlen_score);
        scores.push_back(prim_score);
        scores.push_back(sscat_score);
        scores.push_back(mscat_score);
        types.push_back("to");
        types.push_back("pr");
        types.push_back("ss");
        types.push_back("ms");
        descriptions.push_back("total primary + scattered");
        descriptions.push_back("primary");
        descriptions.push_back("single scattered");
        descriptions.push_back("multiple scattered");
    }

}

void EB_Phantom::getEGSdatScoringArrays(vector<EGS_ScoringArray *> &scores) {

    if (tlen_score) {
        scores.push_back(tlen_score);
    }

    if (edep_score) {
        scores.push_back(edep_score);
    }

    if (prim_score) {
        scores.push_back(prim_score);
        scores.push_back(sscat_score);
        scores.push_back(mscat_score);
    }

}


/* create 3ddose file and write bounds/doses to it */
void EB_Phantom::output3ddoseResults(string format) {

    vector<EGS_ScoringArray *> scores;
    vector<string> types;
    vector<string> descriptions;
    getScoringArrays(scores, types, descriptions);

    egsInformation("\nDose Output Files for %s\n%s\n", geometry->getName().c_str(), string(80,'=').c_str());
    for (size_t s=0; s < scores.size(); s++) {

        string type = types[s];

        string sep = type == "tlen" ? "" : "."+type;
        string extension = space2underscore("."+geometry->getName()) + sep + ".3ddose";
        extension += (format == "gzip") ? ".gz" : "";
        string fname = app->constructIOFileName(extension.c_str(), true);
        egsInformation(
            "\nWriting %s dose to %s%s:",
            descriptions[s].c_str(),
            app->getOutputFile().c_str(),
            extension.c_str()
        );

        EB_JSONObject dose_summary = outputDoseStats(scores[s], type);
        if (format == "gzip") {
            ogzstream out;
            out.open(fname.c_str());
            output3DBounds(out);
            output3DDoses(out, scores[s], type);
            out.close();

        } else {
            ofstream out;
            out.open(fname.c_str());
            output3DBounds(out);
            output3DDoses(out, scores[s], type);
            out.close();
        }

        outputDoseMetadata(extension, type, descriptions[s], dose_summary);

    }

}

EB_JSONObject EB_Phantom::normalizationMetadata(bool is_scatter) {

    EB_JSONObject norm;
    // without the scaling factor, which can have any unit
    norm.add("unit before scaling", is_scatter ? "1/g (Gy per radiant energy) per source" :
             "Gy per effective history per source");
    norm.add("dose scaling factor", dose_scale);
    if (absolute_dose) {
        norm.add("unit", "Gy");
    }
    norm.add("effective histories", effective_histories);
    norm.add("number of sources", nsources);
    if (is_scatter) {
        norm.add("radiant energy / MeV", total_radiant_e, EB_JSONObject::RESULT_DIGITS);
    }
    return norm;
}

void EB_Phantom::outputDoseMetadata(const string &extension, const string &type, const string &description,
                                    const EB_JSONObject &dose_summary) {

    EB_JSONObject dose;
    dose.add("scoring", description);
    dose.merge(normalizationMetadata(type != "tlen" && type != "edep"));
    dose.merge(dose_summary);
    metadata_writer->write(extension, "dose", dose, phantom_metadata);
}


/* write the boundaries section for a 3dose files. This will work for arbitrary EGS_BaseGeometry
 * classes, but will of course only be accurate for geometries which have implemented getNRegDir
 * and getBound. */
void EB_Phantom::output3DBounds(ostream &out) {

    int nx = max(1, geometry->getNRegDir(XDIR));
    int ny = max(1, geometry->getNRegDir(YDIR));
    int nz = max(1, geometry->getNRegDir(ZDIR));

    out << nx << "  " << ny << "  " << nz << "\n";

    for (int dir=XDIR; dir <= ZDIR; dir++) {

        int nbounds = geometry->getNRegDir(dir) + 1;

        if (nbounds <= 1) {
            out << -999 << "\t" << 999 << "\n";
        } else {
            for (int idx=0; idx < nbounds; idx++) {
                string delim = (idx == nbounds - 1) ? "\n" : "\t";
                out<< geometry->getBound(dir, idx) << delim ;
            }
        }
    }
}

void EB_Phantom::output3DDoses(ostream &out, EGS_ScoringArray *score, string type) {


    // write doses on first loop, uncertainty on second
    for (int loop = 0; loop < 2; loop++) {
        for (int ireg=0; ireg < score->regions(); ireg++) {

            double result, dr, dv;
            getResult(score, ireg, type, result, dr);

            if (loop == 0) {
                out << result << "\t";
            } else {
                dv = getDoseVolumeUncertainty(ireg);
                out << sqrt(dr*dr + dv*dv) << "\t";
            }

        }
        out << "\n";
    }

}

void EB_Phantom::writeEGSPhant(ostream &out) {

    int nmed = EGS_BaseGeometry::nMedia();

    out << nmed << "\n";
    for (int i=0; i < nmed; i++) {
        out << EGS_BaseGeometry::getMediumName(i) << "\n";
    }

    for (int i=0; i < nmed; i++) {
        out << the_etcontrol->estepe << "\t";
    }
    out << "\n";

    output3DBounds(out);

    int nx = max(1, geometry->getNRegDir(XDIR));
    int ny = max(1, geometry->getNRegDir(YDIR));
    int nz = max(1, geometry->getNRegDir(ZDIR));
	int nreg = 0;

    for (int loop = 0; loop < 2; loop++) {
        for (int kk=0; kk < nz; kk++) {
            for (int jj=0; jj < ny; jj++) {
                for (int ii=0; ii < nx; ii++) {
                    int ireg = ii + jj*nx + kk*nx*ny;

                    if (loop == 0) {
						nreg = geometry->medium(ireg)+1;
                        out << char(49 + nreg + (nreg>8?7:0) + (nreg>34?6:0));
                    } else {
                        out << getRealRho(ireg) << "\t";
                    }
                }
                out << "\n";
            }
            out << "\n";
        }
    }

}

string EB_Phantom::medIndex(int medium){

    string medIdx = "123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    if (medium >= medIdx.length()){
        egsFatal("Too many media to write egsPhant");
    }

    return string(1, medIdx[medium]);
}

void EB_Phantom::outputEGSPhant(string format) {

    egsInformation("\nEGSPhant Output File for %s\n%s\n", geometry->getName().c_str(), string(80,'=').c_str());

    string extension = space2underscore("."+geometry->getName()) + ".egsphant";
    extension += (format == "gzip") ? ".gz" : "";
    string out_name = app->getOutputFile()+extension;
    string fname = app->constructIOFileName(extension.c_str(), true);

    egsInformation("Writing egsphant file to %s\n", (out_name).c_str());

    if (format == "gzip") {
        ogzstream ogout(fname.c_str());
        writeEGSPhant(ogout);
        ogout.close();
    } else {
        ofstream out(fname.c_str());
        writeEGSPhant(out);
        out.close();
    }

    EB_JSONObject egsphant;
    egsphant.add("content", "bounds, medium and density in g/cm^3 of the voxels");
    metadata_writer->write(extension, "egsphant", egsphant, phantom_metadata);
}

EGS_Float EB_Phantom::avgVoxelVol() {

    EGS_Float total = 0;
    int nreg;
    for (nreg = 0; nreg < geometry->regions(); nreg++) {
        total += getCorrectedVolume(nreg);
    }
    return nreg > 0 ? total / nreg : 0;
}

void EB_Phantom::writeVoxelInfo(ostream &out) {

    out << std::setprecision(6) << std::scientific;
    string unit = absolute_dose ? "Gy" : "Gy/hist";
    string header = (
        "Region, Volume / cm^3, Nominal Volume / cm^3, Vol Cor Unc, Mass / g, Density / g/cm^3, Med, "
        "Dose (tracklength) / " + unit + ", Total Dose Unc (tracklength), Dose Unc (tracklength)"
    );
    if (edep_score){
        header += ", Dose (interaction) / " + unit + ", Total Dose Unc (interaction), Dose Unc (interaction)";
    }
    out << header << "\n";

    for (int i=0; i < geometry->regions(); i++) {
        EGS_Float r=0, dr=0, r_edep, dr_edep, dv;
        if (tlen_score) {
            getResult(tlen_score, i, "tlen", r, dr);
        }

        if (edep_score) {
            getResult(edep_score, i, "edep", r_edep, dr_edep);
        }
        dv = getDoseVolumeUncertainty(i);
        out << i << ", " << getCorrectedVolume(i) << ", " << getUncorrectedVolume(i) << ", " << getVolumeUncertainty(i) << ", ";
        out << getRealMass(i) << ", " << getRealRho(i) << ", " << EGS_BaseGeometry::getMediumName(geometry->medium(i)) << ", ";
        out << r << ", " << sqrt(dr*dr + dv*dv) << ", " << dr;
        if (edep_score){
            out << ", " << r_edep << ", " << sqrt(dr_edep*dr_edep + dv*dv) << ", " << dr_edep;
        }
        out << "\n";
    }
}

void EB_Phantom::outputVoxelInfo(string format) {

    egsInformation("\nVoxel Info File Output File for %s\n%s\n", geometry->getName().c_str(), string(80,'=').c_str());
    string extension = space2underscore("."+geometry->getName()) + ".voxels";
    extension += (format == "gzip") ? ".gz" : "";
    string fname = app->constructIOFileName(extension.c_str(), true);

    egsInformation(
        "Writing voxel info file to %s\n",
        (app->getOutputFile() + extension).c_str()
    );

    if (format == "gzip") {
        ogzstream out;
        out.open(fname.c_str());
        writeVoxelInfo(out);
        out.close();
    } else {
        ofstream out;
        out.open(fname.c_str());
        writeVoxelInfo(out);
        out.close();
    }

    EB_JSONObject voxel_info;
    voxel_info.add("content", "volume, mass, density, medium and doses of each voxel; the first line names the columns. "
                   "The uncertainties are relative, and the total ones include that of the volume");
    voxel_info.merge(normalizationMetadata());
    metadata_writer->write(extension, "voxel info", voxel_info, phantom_metadata);
}

void EB_Phantom::writeVolumeCorrection(ostream &out) {
    size_t nrecords = corrected_volumes.size();

    out << nrecords << "\n";

    for (int i=0; i < geometry->regions(); i++) {
        if (hasVolCor(i)) {
            out << i << " " << getCorrectedVolume(i) << " " << volume_uncertainty[i] << "\n";
        }
    }
}

void EB_Phantom::outputVolumeCorrection(string format) {

    egsInformation("\nVolume Correction Output File for %s\n%s\n", geometry->getName().c_str(), string(80,'=').c_str());
    string extension = space2underscore("."+geometry->getName()) + ".volcor";
    extension += (format == "gzip") ? ".gz" : "";
    string fname = app->constructIOFileName(extension.c_str(), true);
    string gname = geometry->getName();

    egsInformation(
        "Writing volume correction file for %s to %s file %s\n",
        gname.c_str(), format.c_str(), (app->getOutputFile()+"."+gname+".volcor").c_str());

    if (format == "gzip") {
        ogzstream out(fname.c_str());
        writeVolumeCorrection(out);
        out.close();
    } else {
        ofstream out;
        out.open(fname.c_str());
        writeVolumeCorrection(out);
        out.close();
    }

    EB_JSONObject volumes;
    volumes.add("content", "number of voxels in the file, then the region number in the phantom, the volume in cm^3 "
                "and its relative uncertainty for each of them");
    volumes.add("voxels", (int)corrected_volumes.size());
    volumes.add("voxels with a volume set by the input", (int)given_volumes.size());
    volumes.add("voxels with a volume read from a file", (int)file_volumes.size());
    metadata_writer->write(extension, "volume correction file", volumes, phantom_metadata);
}

int EB_Phantom::outputData(ostream *ofile) {

    (*ofile) << total_radiant_e << "\n";

    vector<EGS_ScoringArray *> scores;
    getEGSdatScoringArrays(scores);

    vector<EGS_ScoringArray *>::iterator it = scores.begin();
    for (; it != scores.end(); ++it) {
        bool ok = (*it)->storeState(*ofile);
        if (!ok) {
            return 1;
        }
    }

    return 0;

}

int EB_Phantom::readData(istream *ifile) {


    (*ifile) >> total_radiant_e;

    vector<EGS_ScoringArray *> scores;
    getEGSdatScoringArrays(scores);

    vector<EGS_ScoringArray *>::iterator it = scores.begin();
    for (; it != scores.end(); ++it) {
        bool ok = (*it)->setState(*ifile);
        if (!ok) {
            return 1;
        }
    }
    return 0;

}

int EB_Phantom::addState(istream &data) {

    EGS_Float total_radiant_e_tmp;
    data >> total_radiant_e_tmp;
    total_radiant_e += total_radiant_e_tmp;

    vector<EGS_ScoringArray *> scores, tmp_scores;
    getEGSdatScoringArrays(scores);

    vector<EGS_ScoringArray *>::iterator it = scores.begin();
    for (; it != scores.end(); ++it) {

        EGS_ScoringArray tmp((*it)->regions());

        bool ok = tmp.setState(data);
        if (!ok) {
            return 1;
        }

        (**it) += tmp;
    }

    return 0;

}

void EB_Phantom::resetCounter() {
    total_radiant_e = 0;

    vector<EGS_ScoringArray *> scores;
    getEGSdatScoringArrays(scores);

    vector<EGS_ScoringArray *>::iterator it = scores.begin();
    for (; it != scores.end(); ++it) {
        (*it)->reset();
    }


}
