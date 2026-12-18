/*
################################################################################
#
#  egs_brachy absolute_dose.h
#  Copyright (C) 2026 Rowan Thomson, Dave Rogers, Randle Taylor, and Marc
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
#  Author:        Marc Chamberland, 2026
#
################################################################################
*/

/*! \file absolute_dose.h
 *  \brief Conversion of doses per history to absolute doses
 * */

#ifndef EB_ABSOLUTE_DOSE_
#define EB_ABSOLUTE_DOSE_

#include <string>
#include <vector>

#include "egs_input.h"
#include "metadata.h"

using namespace std;

/*! \brief Contents of the 'source data' block of a source model.
 *
 * The block sits beside the geometry definition in the file of a source
 * model, and so ends up inside of the geometry that loads that file. */
struct EB_SourceData {
    string geometry;  ///< name of the source geometry the block was found in
    string nuclide;   ///< e.g. Ir-192; empty if not given
    string spectrum;  ///< file name of the spectrum the air kerma holds for; empty if not given
    EGS_Float air_kerma_per_history; ///< air-kerma strength per history / Gy cm^2; 0 if not given

    EB_SourceData() : air_kerma_per_history(0) {}
};

/*! \brief Read the 'source data' block of a geometry input, if it has one.
 * Returns true when a block was found. */
bool readSourceData(EGS_Input *geom_input, const string &geom_name, EB_SourceData &data);

/*! \brief The 'absolute dose' block of the scoring options.
 *
 * The doses of a run are per history of the source with the largest weight
 * (see the user manual). They become absolute doses when multiplied by
 *
 *   (S_K / s_K) * tau * (1 - exp(-T/tau))
 *
 * where S_K is the air-kerma strength of that source at the start of the
 * treatment, s_K is its air-kerma strength per history, T is the treatment
 * time and tau is the mean life of the nuclide. */
class EB_AbsoluteDose {

public:

    EB_AbsoluteDose() : requested(false), air_kerma_strength(0), air_kerma_per_history(0),
        half_life(0), treatment_time(0), effective_time(0), histories_per_hour(0), factor(1) {}

    /*! \brief Read the block and calculate the factor. Stops the simulation
     * if something that the conversion needs is missing or inconsistent.
     *
     * \param block the 'absolute dose' input, or 0 if there is none
     * \param source_data the 'source data' blocks of the source geometries
     * \param run_spectrum file name of the spectrum of the simulation source, or empty if it has none
     * \param source_type type of the simulation source, for messages
     * \param superposition whether the run is in superposition mode
     * \param weights_given whether the input has source weights
     * \param max_weight the largest source weight, as given in the input */
    void init(EGS_Input *block, const vector<EB_SourceData> &source_data, const string &run_spectrum,
              const string &source_type, bool superposition, bool weights_given, EGS_Float max_weight);

    void printSummary() const;

    EB_JSONObject metadata() const;

    /*! \brief tau * (1 - exp(-T/tau)) in hours, or tau if permanent */
    static EGS_Float effectiveTime(EGS_Float time_h, EGS_Float half_life_h, bool permanent);

    /*! \brief Convert a value and a unit (s, min, h, d or y) to hours. Returns false for an unknown unit. */
    static bool toHours(EGS_Float value, const string &unit, EGS_Float &hours);

    /*! \brief Find the half-life of a nuclide, in hours, in a half-life file. Returns false if not found. */
    static bool readHalfLife(const string &file, const string &nuclide, EGS_Float &hours);

    bool requested;  ///< true if the input has an 'absolute dose' block

    EGS_Float air_kerma_strength;    ///< S_K / U (1 U = 1 cGy cm^2 / h)
    EGS_Float air_kerma_per_history; ///< s_K / Gy cm^2
    string air_kerma_origin;         ///< where s_K comes from
    string nuclide;
    EGS_Float half_life;             ///< hours
    string half_life_origin;         ///< where the half-life comes from
    string treatment;                ///< "permanent", "dwell times" or "time"
    EGS_Float treatment_time;        ///< T / h (0 if permanent)
    EGS_Float effective_time;        ///< tau * (1 - exp(-T/tau)) / h
    EGS_Float histories_per_hour;    ///< S_K / s_K
    EGS_Float factor;                ///< absolute dose per dose per history

};

#endif
