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
    string geometry;  ///< name of the source geometry
    bool has_block;   ///< whether the geometry has a 'source data' block
    string nuclide;   ///< e.g. Ir-192; empty if not given
    string spectrum;  ///< spectrum file the air kerma holds for, as given; empty if not given
    EGS_Float air_kerma_per_history; ///< air-kerma strength per history / Gy cm^2; 0 if not given

    EB_SourceData() : has_block(false), air_kerma_per_history(0) {}
};

/*! \brief The spectrum of the simulation source, as found in the input. */
struct EB_RunSpectrum {
    string source_type; ///< type of the simulation source, for messages
    bool has_block;     ///< whether the simulation source has a spectrum block
    string type;        ///< the 'type' of the spectrum block, e.g. tabulated spectrum
    string file;        ///< the 'spectrum file' with its path, if the spectrum is tabulated

    EB_RunSpectrum() : has_block(false) {}
};

/*! \brief Read the 'source data' block of a geometry input, if it has one.
 * Sets data.has_block and returns it. */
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
     * \param source_data one entry for each source geometry, with its 'source data' block if it has one
     * \param run_spectrum the spectrum of the simulation source
     * \param superposition whether the run is in superposition mode
     * \param weights the 'source weights' as given in the input; empty if there are none
     * \param nsources the number of source positions */
    void init(EGS_Input *block, const vector<EB_SourceData> &source_data, const EB_RunSpectrum &run_spectrum,
              bool superposition, const vector<EGS_Float> &weights, int nsources);

    void printSummary() const;

    /*! \brief Stop unless the simulation source samples a tabulated spectrum
     * with the same contents as the one that the air kerma per history of the
     * source model was calculated with. */
    void checkSpectrum(const EB_SourceData &model, const EB_RunSpectrum &run);

    EB_JSONObject metadata() const;

    /*! \brief tau * (1 - exp(-T/tau)) in hours, or tau if permanent */
    static EGS_Float effectiveTime(EGS_Float time_h, EGS_Float half_life_h, bool permanent);

    /*! \brief Convert a value and a unit (s, min, h, d or y) to hours. Returns false for an unknown unit. */
    static bool toHours(EGS_Float value, const string &unit, EGS_Float &hours);

    /*! \brief Read the lines of a tabulated spectrum file: every number after
     * its title line. Returns false if the file cannot be read or has none. */
    static bool readSpectrumFile(const string &file, vector<double> &numbers);

    /*! \brief Find the half-life of a nuclide, in hours, in a half-life file. Returns false if not found. */
    static bool readHalfLife(const string &file, const string &nuclide, EGS_Float &hours);

    bool requested;  ///< true if the input has an 'absolute dose' block

    EGS_Float air_kerma_strength;    ///< S_K / U (1 U = 1 cGy cm^2 / h)
    EGS_Float air_kerma_per_history; ///< s_K / Gy cm^2
    string spectrum_file;           ///< spectrum of the simulation source, when it was compared with that of the source model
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
