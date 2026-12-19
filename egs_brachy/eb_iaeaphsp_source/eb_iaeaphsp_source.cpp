/*
################################################################################
#
#  egs_brachy eb_iaeaphsp_source.cpp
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

/*! \file eb_iaeaphsp_source.h
 * \brief a minimal IAEA phase space source for egs_brachy
 * */
#include <sstream>
#include "eb_iaeaphsp_source.h"
#include "egs_application.h"
#include "egs_input.h"
#include "egs_functions.h"



IAEA_I32 EB_IAEASource::next_source_id = 0;
const string EB_IAEASource::iaea_header_ext =  ".IAEAheader";

EB_IAEASource::EB_IAEASource(EGS_Input *input, EGS_ObjectFactory *f) :
    EGS_BaseSource(input,f) {

    otype = "EB_IAEAPHSPSource";

    int err = input->getInput("header file", phsp_file_name);
    if (err) {
        egsWarning("EB_IAEASource: no 'header file' input\n");
        return;
    }
    // the examples give this file as $EGS_HOME/egs_brachy/...
    phsp_file_name = egsExpandPath(phsp_file_name);

    size_t e_sz = iaea_header_ext.size();
    size_t p_sz = phsp_file_name.size();
    if ((p_sz > e_sz) && (phsp_file_name.substr(p_sz - e_sz) == iaea_header_ext)) {
        phsp_file_name = phsp_file_name.substr(0,p_sz - e_sz);
    }

    p_source_id = &source_id;
    source_id = next_source_id++;

    EGS_Application *app = EGS_Application::activeApplication();

    i_parallel = app->getIparallel();
    n_parallel =  app->getNparallel();

    Nread = 0;
    count = 0;
    Npos = 0;
    Nlast = 0;

    openPHSPFile();

    if (!isValid()) {
        egsWarning(
            "EB_IAEASource: errors while opening the phase space file %s\n",
            phsp_file_name.c_str()
        );
        return;
    }

    initSourceParams();
    checkHistoryFlags();

    count = 0;

    stringstream ss;
    ss << "Phase space source from " + phsp_file_name << endl;
    ss << "    Number of original particles  = " << Nincident << endl;
    ss << "    Number of particles in phsp   = " << Nparticle << endl;
    ss << "    Max energy of particles       = " << Emax << " MeV" << endl;
    description = ss.str();

    // In a parallel run, give each job its own part of the file. The job
    // control file run control refines this for every chunk of histories
    // (setSimulationChunk); other run controls (e.g. uniform) never call
    // setSimulationChunk, and without this all jobs would read the same
    // particles starting from the first record.
    int i_job = i_parallel - app->getFirstParallel();
    if (n_parallel > 1 && i_job >= 0 && i_job < n_parallel) {
        setPhspPortion(i_job, n_parallel);
    }

}


EB_IAEASource::~EB_IAEASource() {
    if (isValid()) {
        IAEA_I32 result;
        iaea_destroy_source(p_source_id, &result);
    }

}


void EB_IAEASource::openPHSPFile() {

    IAEA_I32 access = 1; // read only
    IAEA_I32 result;
    char *hname = new char[phsp_file_name.size()+1];
    copy(phsp_file_name.begin(), phsp_file_name.end(), hname);
    hname[phsp_file_name.size()] =  '\0';

    iaea_new_source(p_source_id, hname, &access, &result, phsp_file_name.size());

    is_valid = result > 0;


}

void EB_IAEASource::initSourceParams() {

    IAEA_Float ftmp;
    IAEA_I64 i64tmp;

    Emin = 0;

    iaea_get_maximum_energy(p_source_id, &ftmp);
    Emax = (EGS_Float)ftmp;

    iaea_get_total_original_particles(p_source_id, &i64tmp);
    Nincident = (IAEA_I64)i64tmp;

    IAEA_I32 type = -1;
    iaea_get_max_particles(p_source_id, &type, &i64tmp);
    Nparticle = (IAEA_I64)i64tmp;

    iaea_get_used_original_particles(p_source_id, &i64tmp);
    Nused = (IAEA_I64)i64tmp;

    Npos = 1;
    Nlast = Nparticle;
    Nfirst = 1;

    use_history_flags = true;
    at_portion_start = true;
    restart_offset = 0;

}

void EB_IAEASource::checkHistoryFlags() {

    // egs_brachy flags the first particle written from each history, and the
    // source uses the flags to deliver the particles of a history together.
    // Files scored by older versions instead flagged every particle with
    // weight 1 and no particle with a lower weight, so a file scored with
    // bremsstrahlung splitting or cross section enhancement has (almost) no
    // flags and nothing to tell its histories apart. Such a file is
    // recognized by its first records: it has particles with a weight below
    // 1, none of them flagged.
    const IAEA_I64 n_check = Nparticle < 100000 ? Nparticle : 100000;

    IAEA_I32 n_stat, type, extra_ints;
    IAEA_Float Ei, wti, xi, yi, zi, ui, vi, wi, extra_floats;

    IAEA_I64 n_split = 0, n_split_flagged = 0;
    for (IAEA_I64 i = 0; i < n_check; i++) {
        iaea_get_particle(p_source_id, &n_stat, &type, &Ei, &wti, &xi, &yi, &zi, &ui, &vi, &wi,
                          &extra_floats, &extra_ints);
        if (n_stat < 0) {
            break;
        }
        if (wti < 1) {
            n_split++;
            if (n_stat > 0) {
                n_split_flagged++;
            }
        }
    }

    IAEA_I32 result;
    IAEA_I64 first_record = 1;
    iaea_set_record(p_source_id, &first_record, &result);
    if (result != 0) {
        egsFatal("EB_IAEASource:: failed to set record to 1\n");
    }

    use_history_flags = !(n_split > 0 && n_split_flagged == 0);

    if (!use_history_flags) {
        egsWarning(
            "\nEB_IAEASource: the phase space file %s\n"
            "holds particles with a weight below 1 (e.g. from bremsstrahlung splitting) but\n"
            "does not record which particles belong to the same history: it was scored by\n"
            "a version of egs_brachy that did not record this. Every particle is treated\n"
            "as an independent history, so statistical uncertainties are underestimated.\n"
            "Score the phase space again to obtain correct uncertainties.\n\n",
            phsp_file_name.c_str());
    }

}

IAEA_I64 EB_IAEASource::getNextParticle(EGS_RandomGenerator *rndm, int &q,
                                        int &latch, EGS_Float &E, EGS_Float &wt, EGS_Vector &x, EGS_Vector &u) {

    IAEA_I32 n_stat, type, extra_ints;
    IAEA_Float Ei, wti, xi, yi, zi, ui, vi, wi, extra_floats;

    if (Npos > Nlast) {
        // all records available to this source have been used: start over
        egsInformation(
            "\nEB_IAEASource:: reached the last phsp record available to this source (%lld).\n"
            "Restarting from record %lld: particles are being reused, so statistical\n"
            "uncertainties may be underestimated\n",
            (long long)Nlast, (long long)Nfirst
        );
        IAEA_I32 result;
        iaea_set_record(p_source_id, &Nfirst, &result);
        if (result != 0) {
            egsFatal("EB_IAEASource:: failed to set record to %lld\n", (long long)Nfirst);
        }
        Npos = Nfirst;
        at_portion_start = true;
    }

    iaea_get_particle(
        p_source_id, &n_stat,
        &type, &Ei, &wti,
        &xi, &yi, &zi,
        &ui, &vi, &wi,
        &extra_floats, &extra_ints
    );
    Npos++;

    if (n_stat < 0) {
        egsInformation(
            "\nEB_IAEASource:: Error reading particle from phsp file (n_stat=%d).\n"
            "Rewinding to first record (may cause statistical biases)\n",
            n_stat
        );
        IAEA_I32 result;
        iaea_set_record(p_source_id, &Nfirst, &result);
        Npos = Nfirst;
        at_portion_start = true;
        return getNextParticle(rndm, q, latch, E, wt, x, u);
    }

    Nread++;

    // A new history starts with a flagged record. The first record read
    // after moving in the file also starts one, whatever its flag: it does
    // not belong with the particles read before it.
    if (!use_history_flags || n_stat > 0 || at_portion_start) {
        count++;
    }
    at_portion_start = false;


    if (type == 1) {
        q = 0;
    } else if (type == 2) {
        q = -1;
    } else if (type == 3) {
        q = 1;
    }


    latch = 0;
    E = Ei;
    wt = wti;
    x.x = xi;
    x.y = yi;
    x.z = zi;
    u.x = ui;
    u.y = vi;
    u.z = wi;
    // The phase space stores the direction in single precision (and the IAEA
    // reader computes w from u and v in single precision), so it is off unit
    // length by up to ~1e-7. Geometry distances assume a unit direction: left
    // as read, intersections computed by different geometries disagree by
    // ~1e-7 of the step length, enough to cause geometry errors where surfaces
    // coincide. Renormalize in the precision of EGS_Float.
    EGS_Float ulen2 = u.length2();
    if (ulen2 > 0 && ulen2 < 4) {
        u *= 1/sqrt(ulen2);
    } else {
        // A record without a usable direction (zero length, not a number or
        // far from unit length, e.g. from a damaged file). Deliver it with
        // zero weight and a valid direction, so that it cannot upset the
        // geometry.
        static int n_bad_direction = 0;
        if (++n_bad_direction <= 5) {
            egsWarning("EB_IAEASource::getNextParticle: particle %lld read from the phase space has an invalid direction "
                       "(%g,%g,%g); it is given zero weight%s\n", (long long)Nread, ui, vi, wi,
                       n_bad_direction == 5 ? "\n  (this warning is not repeated)" : "");
        }
        u = EGS_Vector(0,0,1);
        wt = 0;
    }

    return count;
}


void EB_IAEASource::setSimulationChunk(EGS_I64 nstart, EGS_I64 nrun, int npar, int nchunk) {

    // The run is divided in npar*nchunk chunks of nrun histories; nstart is
    // the number of histories handed out so far over all jobs. Use the part
    // of the phase space matching the chunk about to be simulated.
    EGS_I64 nparts = (EGS_I64)npar*nchunk;
    if (nstart < 0 || nrun < 1 || nparts < 1) {
        egsWarning(
            "EB_IAEASource::setSimulationChunk(): illegal simulation chunk "
            "(nstart=%lld nrun=%lld npar=%d nchunk=%d) ignored\n",
            (long long)nstart, (long long)nrun, npar, nchunk);
        return;
    }

    EGS_I64 ipart = nstart/nrun;
    if (ipart > nparts - 1) {
        // remainder of the histories: reuse the last part of the file
        ipart = nparts - 1;
    }

    setPhspPortion(ipart, nparts);

    // In a restarted run the chunks of histories are numbered from the
    // start again, so each chunk gets the part of the file that the runs
    // before it already used from its first record. Carry on from where
    // they stopped in the part.
    IAEA_I64 offset = restart_offset % (Nlast - Nfirst + 1);
    if (offset > 0) {
        Npos = Nfirst + offset;
        IAEA_I32 res;
        iaea_set_record(p_source_id, &Npos, &res);
        if (res != 0) {
            egsFatal("EB_IAEASource:: failed to set record to %lld\n", (long long)Npos);
        }
        egsInformation("EB_IAEASource: restarted run, starting from record %lld\n", (long long)Npos);
    }

}

void EB_IAEASource::setPhspPortion(EGS_I64 ipart, EGS_I64 nparts) {

    EGS_I64 per_part = nparts > 0 ? Nparticle/nparts : 0;

    if (per_part < 1 || ipart < 0 || ipart >= nparts) {
        // fewer records than parts: every job uses the whole file
        Nfirst = 1;
        Nlast = Nparticle;
    } else {
        Nfirst = ipart*per_part + 1;
        // the last part also takes the records left over by the division
        Nlast = ipart == nparts - 1 ? Nparticle : Nfirst - 1 + per_part;
    }
    Npos = Nfirst;
    at_portion_start = true;

    IAEA_I32 res;
    iaea_set_record(p_source_id, &Npos, &res);

    if (res != 0) {
        egsFatal("EB_IAEASource:: failed to set record to %lld\n", (long long)Npos);
    }

    egsInformation("EB_IAEASource: using phsp records %lld to %lld\n",
                   (long long)Nfirst, (long long)Nlast);

}


EGS_Float EB_IAEASource::getEmax() const {
    return Emax;
};

bool EB_IAEASource::isValid() const {
    return is_valid;
}

EGS_Float EB_IAEASource::getFluence() const {
    // original histories that created the file, scaled by the fraction of
    // the file that was read
    double aux = ((double) Nread)/((double) Nparticle);
    return Nincident*aux;
}

bool EB_IAEASource::storeState(ostream &data) const {

    data << endl;

    bool res = egsStoreI64(data, Nread);
    if (!res) {
        return res;
    }
    data << "  ";

    res = egsStoreI64(data, Nfirst);
    if (!res) {
        return res;
    }
    data << "  ";

    res = egsStoreI64(data, Nlast);
    if (!res) {
        return res;
    }
    data << "  ";

    res = egsStoreI64(data, Npos);
    if (!res) {
        return res;
    }
    data << "  ";

    res = egsStoreI64(data, count);
    if (!res) {
        return res;
    }
    data << "  ";

    return true;
}

bool EB_IAEASource::setState(istream &data) {


    bool res = egsGetI64(data,Nread);
    if (!res) {
        return res;
    }

    res = egsGetI64(data,Nfirst);
    if (!res) {
        return res;
    }

    res = egsGetI64(data,Nlast);
    if (!res) {
        return res;
    }

    res = egsGetI64(data,Npos);
    if (!res) {
        return res;
    }


    // how far into its part of the file the run that stored this state got
    // (used when a restarted parallel run is given a new part)
    restart_offset = (Npos >= Nfirst && Npos <= Nlast + 1) ? Npos - Nfirst : 0;

    // data files written before the position was tracked hold Npos = 0, and
    // a job that just used its last record holds Npos = Nlast + 1
    if (Npos < Nfirst || Npos > Nlast) {
        Npos = Nfirst;
    }

    IAEA_I32 ires;
    iaea_set_record(p_source_id, &Npos, &ires);
    if (ires !=0) {
        egsInformation("Failed to find record %d\n", ires);
        return false;
    }

    at_portion_start = true;

    res = egsGetI64(data, count);

    return res;

};

bool EB_IAEASource::addState(istream &data) {

    IAEA_I64 tmp_Nread = Nread;
    IAEA_I64 tmp_count = count;
    bool res = setState(data);
    Nread += tmp_Nread;
    count += tmp_count;

    return res;
};

void EB_IAEASource::resetCounter() {
    Nread = 0;
    count = 0;
}

static bool EB_IAEA_SOURCE_LOCAL inputSet = false;

extern "C" {

    /* input definitions for the egs_view input editor */
    static void setInputs() {
        inputSet = true;

        setBaseSourceInputs(false, false);

        srcBlockInput->getSingleInput("library")->setValues({"eb_iaeaphsp_source"});

        // Format: name, isRequired, description, vector string of allowed values
        srcBlockInput->addSingleInput("header file", true, "The path to the .IAEAheader file of a phase space scored by egs_brachy; the .IAEAphsp file must be in the same directory.");
    }

    EB_IAEA_SOURCE_EXPORT string getExample() {
        string example;
        example = {
            R"(
    # Example of eb_iaeaphsp_source
    #:start source:
        name = my_source
        library = eb_iaeaphsp_source
        header file = /path to some file.IAEAheader/
    :stop source:
)"};
        return example;
    }

    EB_IAEA_SOURCE_EXPORT shared_ptr<EGS_BlockInput> getInputs() {
        if (!inputSet) {
            setInputs();
        }
        return srcBlockInput;
    }

    EB_IAEA_SOURCE_EXPORT EGS_BaseSource *createSource(EGS_Input *input, EGS_ObjectFactory *f) {
        return createSourceTemplate<EB_IAEASource>(input,f,"iaea phsp source");
    }

}
