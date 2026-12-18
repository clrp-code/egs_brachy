/*
################################################################################
#
#  egs_brachy absolute_dose.cpp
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

/*! \file absolute_dose.cpp
 *  \brief Conversion of doses per history to absolute doses
 * */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "egs_functions.h"
#include "absolute_dose.h"

namespace {

const EGS_Float DAYS_PER_YEAR = 365.2422;
const EGS_Float GY_CM2_PER_H_PER_U = 0.01; // 1 U = 1 cGy cm^2 / h

const char *default_half_life_file = "$EGS_HOME/egs_brachy/lib/nuclides/half_lives.dat";
const char *default_spectra_dir = "$EGS_HOME/egs_brachy/lib/spectra/";

// Ir-192, Ir192 and ir 192 are the same nuclide
string nuclideKey(const string &nuclide) {
    string key;
    for (size_t i = 0; i < nuclide.size(); i++) {
        if (isalnum((unsigned char)nuclide[i])) {
            key += (char)tolower((unsigned char)nuclide[i]);
        }
    }
    return key;
}

string trimmed(const string &text) {
    size_t first = text.find_first_not_of(" \t\r");
    size_t last = text.find_last_not_of(" \t\r");
    return first == string::npos ? "" : text.substr(first, last - first + 1);
}

/* a finite number with nothing after it */
bool toNumber(const string &text, EGS_Float &value) {
    char *end;
    value = strtod(text.c_str(), &end);
    return end != text.c_str() && *end == 0 && std::isfinite(value);
}

/* Read a key that holds one number. Returns 0 if the key is absent, 1 if it
 * holds one finite number and -1 if it holds anything else. */
int readNumber(EGS_Input *block, const string &key, EGS_Float &value) {
    vector<string> words;
    if (block->getInput(key, words)) {
        return 0;
    }
    return words.size() == 1 && toNumber(words[0], value) ? 1 : -1;
}

void stop(const string &message) {
    egsFatal("\n\nAbsolute dose: %s\nSimulation stopped\n\n", message.c_str());
}

}

bool readSourceData(EGS_Input *geom_input, const string &geom_name, EB_SourceData &data) {

    data.geometry = geom_name;

    EGS_Input *block = geom_input->getInputItem("source data");
    if (!block) {
        return false;
    }
    data.has_block = true;

    vector<string> words;
    if (!block->getInput("nuclide", words)) {
        for (size_t i = 0; i < words.size(); i++) {
            data.nuclide += (i ? " " : "") + words[i];
        }
    }

    string spectrum;
    if (!block->getInput("air kerma spectrum", spectrum)) {
        data.spectrum = trimmed(spectrum);
    }

    EGS_Float kerma;
    if (readNumber(block, "air kerma per history", kerma) == 1 && kerma > 0) {
        data.air_kerma_per_history = kerma;
    }

    delete block;
    return true;
}

EGS_Float EB_AbsoluteDose::effectiveTime(EGS_Float time_h, EGS_Float half_life_h, bool permanent) {
    EGS_Float tau = half_life_h/log(2.);
    if (permanent) {
        return tau;
    }
    // -expm1(-x) is 1 - exp(-x) without loss of precision for a short time
    return -tau*expm1(-time_h/tau);
}

bool EB_AbsoluteDose::toHours(EGS_Float value, const string &unit, EGS_Float &hours) {
    if (unit == "s") {
        hours = value/3600.;
    } else if (unit == "min") {
        hours = value/60.;
    } else if (unit == "h") {
        hours = value;
    } else if (unit == "d") {
        hours = value*24.;
    } else if (unit == "y") {
        hours = value*24.*DAYS_PER_YEAR;
    } else {
        return false;
    }
    return true;
}

bool EB_AbsoluteDose::readHalfLife(const string &file, const string &nuclide, EGS_Float &hours) {

    ifstream in(file.c_str());
    if (!in) {
        return false;
    }

    string key = nuclideKey(nuclide);
    string line;
    while (getline(in, line)) {
        size_t hash = line.find('#');
        if (hash != string::npos) {
            line = line.substr(0, hash);
        }
        istringstream fields(line);
        string name, unit;
        EGS_Float value;
        if (fields >> name >> value >> unit && nuclideKey(name) == key && value > 0 && std::isfinite(value)) {
            return toHours(value, unit, hours);
        }
    }
    return false;
}

bool EB_AbsoluteDose::readSpectrumFile(const string &file, vector<double> &numbers) {

    numbers.clear();

    ifstream in(file.c_str());
    if (!in) {
        return false;
    }

    // the first line is a title; the rest is numbers separated by spaces or commas
    string line;
    getline(in, line);
    while (getline(in, line)) {
        replace(line.begin(), line.end(), ',', ' ');
        istringstream fields(line);
        string word;
        while (fields >> word) {
            EGS_Float value;
            if (!toNumber(word, value)) {
                return false;
            }
            numbers.push_back(value);
        }
    }
    return !numbers.empty();
}

void EB_AbsoluteDose::init(EGS_Input *block, const vector<EB_SourceData> &source_data,
                           const EB_RunSpectrum &run_spectrum, bool superposition,
                           const vector<EGS_Float> &weights, int nsources) {

    if (!block) {
        return;
    }
    requested = true;

    // air-kerma strength of the source
    if (readNumber(block, "air kerma strength", air_kerma_strength) != 1 || air_kerma_strength <= 0) {
        stop("the 'air kerma strength' input is required and is a positive number. It is the air-kerma\n"
             "strength of the source with the largest weight at the start of the treatment, in U\n"
             "(1 U = 1 cGy cm^2 / h).");
    }

    // The values of the source model are read from the 'source data' blocks
    // of the source geometries. They only stand for the whole simulation if
    // every source geometry has a block and all the blocks agree.
    const string own_values =
        "The conversion reads one source model from the source geometries. For another set-up,\n"
        "give 'air kerma per history' and 'half-life' in the 'absolute dose' block.";
    const EB_SourceData *model = 0;
    string without_block, model_problem;
    bool same_kerma = true, same_nuclide = true;
    for (size_t i = 0; i < source_data.size(); i++) {
        if (!source_data[i].has_block) {
            without_block += (without_block == "" ? "'" : ", '") + source_data[i].geometry + "'";
        } else if (!model) {
            model = &source_data[i];
        } else {
            if (source_data[i].air_kerma_per_history != model->air_kerma_per_history ||
                    source_data[i].spectrum != model->spectrum) {
                same_kerma = false;
            }
            if (nuclideKey(source_data[i].nuclide) != nuclideKey(model->nuclide)) {
                same_nuclide = false;
            }
            if ((!same_kerma || !same_nuclide) && model_problem == "") {
                model_problem = "the source geometries '" + model->geometry + "' and '" + source_data[i].geometry +
                                "' have different 'source data' blocks.\n" + own_values;
            }
        }
    }
    if (model && without_block != "") {
        model_problem = "the source geometry '" + model->geometry + "' has a 'source data' block and " +
                        without_block + " has none,\nso the block may not hold for every source. Put the same "
                        "block in each source geometry.\n" + own_values;
        same_kerma = same_nuclide = false;
    }

    // air-kerma strength per history: from the input, or else from the source model
    EGS_Float kerma_input;
    int kerma_read = readNumber(block, "air kerma per history", kerma_input);
    if (kerma_read) {
        if (kerma_read < 0 || kerma_input <= 0) {
            stop("'air kerma per history' is a positive number, in Gy cm^2.");
        }
        air_kerma_per_history = kerma_input;
        air_kerma_origin = "'air kerma per history' input";
    } else {
        if (!model || model->air_kerma_per_history <= 0) {
            stop("no air kerma per history was found. It is read from the 'source data' block of the\n"
                 "source model, and none of the source geometries has one with an 'air kerma per history'.\n"
                 "For a source model without it, give 'air kerma per history' (Gy cm^2) in the\n"
                 "'absolute dose' block.");
        }
        if (!same_kerma) {
            stop(model_problem);
        }
        air_kerma_per_history = model->air_kerma_per_history;
        air_kerma_origin = "'source data' block of geometry '" + model->geometry + "'";
        checkSpectrum(*model, run_spectrum);
    }

    // half-life: from the input, or else from the half-life file
    vector<string> hl;
    if (!block->getInput("half-life", hl)) {
        EGS_Float value;
        string unit = hl.size() > 1 ? hl[1] : "d";
        if (hl.size() > 2 || !toNumber(hl[0], value) || value <= 0 || !toHours(value, unit, half_life)) {
            stop("'half-life' is a positive number followed by an optional unit (s, min, h, d or y; d if left out).");
        }
        half_life_origin = "'half-life' input";
        if (model && same_nuclide) {
            nuclide = model->nuclide;
        }
    } else {
        string file = default_half_life_file;
        block->getInput("half-life file", file);
        file = egsExpandPath(file);
        if (model && !same_nuclide) {
            stop(model_problem);
        }
        if (!model || model->nuclide == "") {
            stop("no half-life was found. The 'source data' block of the source model names no nuclide.\n"
                 "Give 'half-life' in the 'absolute dose' block.");
        }
        nuclide = model->nuclide;
        if (!readHalfLife(file, nuclide, half_life)) {
            stop("no half-life was found for " + nuclide + " in\n    " + file +
                 "\nGive 'half-life' in the 'absolute dose' block, or the path of a half-life file as 'half-life file'.");
        }
        half_life_origin = file;
    }

    // treatment time
    vector<string> tt;
    const string tt_help =
        "'treatment time' is one of:\n"
        "    permanent      the source stays in place\n"
        "    dwell times    superposition mode: the source weights are the dwell times in seconds\n"
        "    a positive number followed by a unit (s, min, h or d)";
    if (block->getInput("treatment time", tt)) {
        stop("the 'treatment time' input is required.\n" + tt_help);
    }
    bool permanent = false;
    if (tt.size() == 1 && tt[0] == "permanent") {
        permanent = true;
        treatment = "permanent";
    } else if (tt.size() == 2 && tt[0] == "dwell" && tt[1] == "times") {
        if (!superposition) {
            stop("'treatment time = dwell times' is for the superposition run mode.");
        }
        if (weights.empty()) {
            stop("'treatment time = dwell times' reads the dwell times, in seconds, from 'source weights',\n"
                 "and the source definition has none.");
        }
        ostringstream counts;
        counts << "'source weights' has " << weights.size() << " value" << (weights.size() == 1 ? "" : "s") <<
               " and there " << (nsources == 1 ? "is " : "are ") << nsources << " source position" <<
               (nsources == 1 ? "" : "s") << ".";
        const string dwell_help =
            "'treatment time = dwell times' reads one dwell time in seconds for each source position from\n"
            "'source weights'. Dwell times are zero or more, and at least one is more than zero.\n";
        if ((int)weights.size() != nsources) {
            stop(dwell_help + counts.str());
        }
        EGS_Float longest = 0;
        for (size_t i = 0; i < weights.size(); i++) {
            if (!std::isfinite(weights[i]) || weights[i] < 0) {
                ostringstream bad;
                bad << "Value " << i + 1 << " of 'source weights' is " << weights[i] << ".";
                stop(dwell_help + bad.str());
            }
            longest = max(longest, weights[i]);
        }
        if (longest <= 0) {
            stop(dwell_help + "All values of 'source weights' are zero.");
        }
        treatment = "dwell times";
        treatment_time = longest/3600.;
    } else {
        EGS_Float value;
        if (tt.size() != 2 || !toNumber(tt[0], value) || value <= 0 || tt[1] == "y" ||
                !toHours(value, tt[1], treatment_time)) {
            stop(tt_help);
        }
        treatment = "time";
    }

    effective_time = effectiveTime(treatment_time, half_life, permanent);
    histories_per_hour = air_kerma_strength*GY_CM2_PER_H_PER_U/air_kerma_per_history;
    factor = histories_per_hour*effective_time;

    if (!std::isfinite(factor) || factor <= 0) {
        ostringstream value;
        value << factor;
        stop("the factor to apply to the doses is " + value.str() + ", which is not a positive number.\n"
             "Check the values of the 'absolute dose' block and of the 'source data' block.");
    }
}

void EB_AbsoluteDose::checkSpectrum(const EB_SourceData &model, const EB_RunSpectrum &run) {

    // a history is one particle sampled from the spectrum, so the value of
    // the source model only holds for the spectrum it was calculated with
    const string remedy =
        "A history is one particle sampled from the spectrum of the source, so this value does not\n"
        "apply to another spectrum (see lib/spectra/README.md). Use that spectrum, or give the\n"
        "'air kerma per history' of your own calculation in the 'absolute dose' block.";

    if (model.spectrum == "") {
        stop("the 'source data' block of geometry '" + model.geometry + "' has no 'air kerma spectrum',\n"
             "so the spectrum that its air kerma per history holds for is not known.\n" + remedy);
    }

    // a file name alone is a spectrum of the library
    string reference = model.spectrum;
    if (reference.find_first_of("/\\") == string::npos) {
        reference = default_spectra_dir + reference;
    }
    reference = egsExpandPath(reference);

    const string holds_for = "the air kerma per history of the source model holds for the spectrum\n    " +
                             reference + "\n";

    if (!run.has_block || run.type != "tabulated spectrum" || run.file == "") {
        string uses = !run.has_block ? "has no spectrum" :
                      run.type != "tabulated spectrum" ? "has a spectrum of type '" + run.type + "'" :
                      "has no spectrum file";
        stop(holds_for + "and the simulation source (" + run.source_type + ") " + uses +
             ", where a tabulated spectrum read from a\nspectrum file is needed to compare the two.\n" + remedy);
    }

    vector<double> reference_lines, run_lines;
    if (!readSpectrumFile(reference, reference_lines)) {
        stop(holds_for + "and that file could not be read, so the spectrum of the simulation source\n"
             "cannot be compared with it. 'air kerma spectrum' is the name of a file in lib/spectra,\n"
             "or the path of a spectrum file.\n" + remedy);
    }
    string run_file = egsExpandPath(run.file);
    if (!readSpectrumFile(run_file, run_lines) || run_lines != reference_lines) {
        stop(holds_for + "and the simulation source uses\n    " + run_file +
             "\nwhich does not have the same contents.\n" + remedy);
    }
    spectrum_file = run_file;
}

void EB_AbsoluteDose::printSummary() const {

    if (!requested) {
        return;
    }

    egsInformation("\nAbsolute dose\n%s\n", string(80, '=').c_str());
    egsInformation("Doses are multiplied by (S_K / s_K) * tau * (1 - exp(-T/tau)) and are in Gy.\n");
    egsInformation("    Air-kerma strength S_K                    = %.6G U\n", air_kerma_strength);
    egsInformation("        of the source with the largest weight, at the start of the treatment\n");
    egsInformation("    Air-kerma strength per history s_K        = %.6G Gy cm^2\n", air_kerma_per_history);
    egsInformation("        from the %s\n", air_kerma_origin.c_str());
    if (spectrum_file != "") {
        egsInformation("        for the spectrum of the simulation source, %s\n", spectrum_file.c_str());
    }
    if (nuclide != "") {
        egsInformation("    Nuclide                                   = %s\n", nuclide.c_str());
    }
    egsInformation("    Half-life                                 = %.6G d\n", half_life/24.);
    egsInformation("        from %s\n", half_life_origin.c_str());
    if (treatment == "permanent") {
        egsInformation("    Treatment time T                          = permanent\n");
    } else {
        egsInformation("    Treatment time T                          = %.6G h%s\n", treatment_time,
                       treatment == "dwell times" ? " (the longest dwell time)" : "");
    }
    egsInformation("    Effective time tau * (1 - exp(-T/tau))    = %.6G h\n", effective_time);
    egsInformation("    Histories per hour S_K / s_K              = %.6G\n", histories_per_hour);
    egsInformation("    Factor applied to the doses               = %.6G\n\n", factor);
}

EB_JSONObject EB_AbsoluteDose::metadata() const {

    EB_JSONObject result;
    result.add("unit", "Gy");
    result.add("air-kerma strength / U", air_kerma_strength);
    result.add("air-kerma strength per history / Gy cm^2", air_kerma_per_history);
    result.add("air-kerma strength per history from", air_kerma_origin);
    if (spectrum_file != "") {
        result.add("spectrum checked", spectrum_file);
    }
    result.add("nuclide", nuclide);
    result.add("half-life / d", half_life/24.);
    result.add("half-life from", half_life_origin);
    result.add("treatment", treatment);
    result.add("treatment time / h", treatment_time);
    result.add("effective time / h", effective_time);
    result.add("histories per hour", histories_per_hour);
    result.add("factor", factor);
    return result;
}
