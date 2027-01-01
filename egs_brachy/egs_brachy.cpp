/*
################################################################################
#
#  egs_brachy egs_brachy.cpp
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

/*! \file egs_brachy.cpp
 * \author Randle Taylor (randle.taylor@gmail.com)
 * \brief the main egs_brachy application implementation file
 */

#include <algorithm>
#include <fstream>
#include <string>
#include <iomanip>
#include <numeric>
#include <assert.h>
#include <sys/stat.h>
#include "gzstream.h"
#include "zlib.h"

#include "egs_brachy.h"
#include "egs_ausgab_object.h"
#include "egs_rndm.h"
#include "egs_run_control.h"
#include "egs_shapes.h"
#include "egs_input_struct.h"


using namespace std;

/* taken from egs_advance_application.cpp for outputData functions */
#define egsGetRNGPointers F77_OBJ_(egs_get_rng_pointers,EGS_GET_RNG_POINTERS)
extern __extc__ void egsGetRNGPointers(EGS_I32 *, EGS_I32 *);
#define egsGetRNGArray F77_OBJ_(egs_get_rng_array,EGS_GET_RNG_ARRAY)
extern __extc__ void egsGetRNGArray(EGS_Float *);
#define egsSetRNGState F77_OBJ_(egs_set_rng_state,EGS_SET_RNG_STATE)
extern __extc__ void egsSetRNGState(const EGS_I32 *, const EGS_Float *);
#define egsGetSteps F77_OBJ_(egs_get_steps,EGS_GET_STEPS)
extern __extc__ void egsGetSteps(double *, double *);
#define egsSetSteps F77_OBJ_(egs_set_steps,EGS_SET_STEPS)
extern __extc__ void egsSetSteps(const double *, const double *);
#define egsOpenUnits F77_OBJ_(egs_open_units,EGS_OPEN_UNITS)
extern __extc__ void egsOpenUnits(const EGS_I32 *);
#define egsGetElectronData F77_OBJ_(egs_get_electron_data,EGS_GET_ELECTRON_DATA)
extern __extc__ void egsGetElectronData(void (*func)(EGS_I32 *,EGS_Float *,
                                        EGS_Float *,EGS_Float *,EGS_Float *),const EGS_I32 *,const EGS_I32 *);
#define egsGetPhotonData F77_OBJ_(egs_get_photon_data,EGS_GET_PHOTON_DATA)
extern __extc__ void egsGetPhotonData(void (*func)(EGS_I32 *,EGS_Float *,
                                      EGS_Float *,EGS_Float *,EGS_Float *),const EGS_I32 *,const EGS_I32 *);
/* end taken from egs_advance_application.cpp for outputData functions */

extern "C" void F77_OBJ_(egs_scale_xcc,EGS_SCALE_XCC)(const int *,const EGS_Float *);
extern "C" void F77_OBJ_(egs_scale_bc,EGS_SCALE_BC)(const int *,const EGS_Float *);
extern "C" void F77_OBJ_(egs_bcse,EGS_BCSE)(const int *,const EGS_Float *);
extern "C" void F77_OBJ_(egs_uniform_photons,EGS_UNIFORM_PHOTONS)(const int *,const EGS_Float *);

void printParticleWithSpherical(EGS_Particle p) {
    EGS_Float x,y,z, r, R, theta, phi;

    x = p.x.x;
    y = p.x.y;
    z = p.x.z;

    r = sqrt(x*x + y*y);
    R = sqrt(x*x + y*y + z*z);
    theta = acos(z/R)*180/M_PI;
    phi = atan2(y, x)*180/M_PI;

    PRINT_PARTICLE_WITH_DIR(p);
    cout << " R           = " << R << "\n";
    cout << " r           = " << r << "\n";
    cout << " z           = " << z << "\n";
    cout << " theta (deg) = " << theta << "\n";
    cout << " phi (deg)   = " << phi << "\n";

}


const EGS_Float EB_Application::DEFAULT_BCSE_FACTOR = 100;


void EB_Application::describeUserCode() const {
    egsInformation(
        "\n               ***************************************************"
        "\n               *                                                 *"
        "\n               *                  egs_brachy                     *"
        "\n               *                                                 *"
        "\n               ***************************************************"
        "\n\n");
}

void EB_Application::describeSimulation() {

    if (!geometry && !source) {
        return;
    }

    egsInformation("\n\negs_brachy Run Mode Information\n%s\n\n",string(80,'=').c_str());
    egsInformation("Run mode                                   =  %s\n", run_mode_name.c_str());
    egsInformation("Single generator  (may be overriden later) =  %s\n", single_generator ? "yes" :"no");
    if (gcr_phantom) {
        egsInformation(
            "getCurrentResult phantom/reg               =  %s %d",
            gcr_phantom->geometry->getName().c_str(),
            gcr_phantom_reg
        );
    }

    egsInformation("\n\negs_brachy Geometry Information\n%s\n\n", string(80,'=').c_str());

    ginfo.printInfo();

    egsInformation("\n\negs_brachy Phantom Details\n%s\n\n", string(80,'=').c_str());
    egsInformation("                              |                      |           |              |  Sph (Rmin, Rmax)    |                      |   \n");
    egsInformation("                              |                      |           |  Avg Vox Vol |   RZ (Rmin, Rmax)    |   RZ (Zmin, Zmax)    |   \n");
    egsInformation("Name                          |      Type            |   Nreg    |    / cm^3    |  XYZ (Xmin, Xmax)    |  XYZ (Ymin, Ymax)    | XYZ (Zmin, Zmax)\n");
    egsInformation("%s\n", string(145, '-').c_str());

    for (size_t p=0; p < phantom_geoms.size(); p++) {

        EB_Phantom *phant = phantom_geoms[p];
        EGS_BaseGeometry *geom = phant->geometry;

        string type = geom->getType();

        if (type == "EGS_XYZGeometry") {
            int nx, ny, nz;
            nx = geom->getNRegDir(EB_Phantom::XDIR);
            ny = geom->getNRegDir(EB_Phantom::YDIR);
            nz = geom->getNRegDir(EB_Phantom::ZDIR);

            EGS_Float xmin, xmax, ymin, ymax, zmin, zmax;
            xmin = geom->getBound(EB_Phantom::XDIR, 0);
            xmax = geom->getBound(EB_Phantom::XDIR, nx);
            ymin = geom->getBound(EB_Phantom::YDIR, 0);
            ymax = geom->getBound(EB_Phantom::YDIR, ny);
            zmin = geom->getBound(EB_Phantom::ZDIR, 0);
            zmax = geom->getBound(EB_Phantom::ZDIR, nz);

            egsInformation(
                "%-30s| %20s | %9d | %12.5G | (%8.3F, %8.3F) | (%8.3F, %8.3F) | (%8.3F, %8.3F)\n",
                geom->getName().c_str(), type.c_str(), geom->regions(), phant->avgVoxelVol(),
                xmin, xmax, ymin, ymax, zmin, zmax
            );

        } else if (type == "EGS_RZ") {
            int nr, nz;
            nr = geom->getNRegDir(EGS_RZGeometry::RDIR);
            nz = geom->getNRegDir(EGS_RZGeometry::ZDIR);

            EGS_Float rmin, rmax, zmin, zmax;
            rmin = geom->getBound(EGS_RZGeometry::RDIR, 0);
            rmax = geom->getBound(EGS_RZGeometry::RDIR, nr);
            zmin = geom->getBound(EGS_RZGeometry::ZDIR, 0);
            zmax = geom->getBound(EGS_RZGeometry::ZDIR, nz);

            egsInformation(
                "%-30s| %20s | %9d | %12.5G | (%8.3F, %8.3F) | (%8.3F, %8.3F) |\n",
                geom->getName().c_str(), type.c_str(), geom->regions(), phant->avgVoxelVol(),
                rmin, rmax, zmin, zmax
            );
        } else if (type == "EGS_cSphericalShell" || type == "EGS_cSpheres") {
            type = (type == "EGS_cSphericalShell" ? "SphSh" : "Sph");

            int nr = geom->getNRegDir(0);

            EGS_Float rmin, rmax;
            rmin = geom->getBound(EGS_cSpheres::RDIR, 0);
            rmax = geom->getBound(EGS_cSpheres::RDIR, nr);

            egsInformation(
                "%-30s| %20s | %9d | %12.5G | (%8.3F, %8.3F) |                      | \n",
                geom->getName().c_str(), type.c_str(), geom->regions(), phant->avgVoxelVol(),
                rmin, rmax
            );
        } else {
            egsInformation(
                "%-30s| %20s | %9d | %12.5G |                      |                      | \n",
                geom->getName().c_str(), type.c_str(), geom->regions(), phant->avgVoxelVol(),
                -1, -1
            );
        }

    }
    for (size_t p=0; p < phantom_geoms.size(); p++) {
        const EGS_AffineTransform &position = phantom_geoms[p]->toSimulation();
        if (!phantom_geoms[p]->hasOnePosition() || position.hasTranslation() || position.hasRotation()) {
            egsInformation("\nThe geometry that holds '%s' is transformed: the bounds above and in the dose\n"
                           "files are those before the transformation.\n",
                           phantom_geoms[p]->geometry->getName().c_str());
        }
    }

    egsInformation("\n\negs_brachy Volume correction details\n%s\n", string(80, '-').c_str());

    egsInformation("\nSource specific volume correction details\n%s\n", string(80, '-').c_str());
    source_vc_results.outputResults("Source");

    egsInformation("\nExtra volume correction details\n%s\n", string(80, '-').c_str());
    gen_vc_results.outputResults("Extra");

    egsInformation("\nFile volume correction details\n%s\n", string(80, '-').c_str());
    file_vc_results.outputResults();

    egsInformation("\n\n");
    if (geometry) {
        geometry->printInfo();
    }

    if (source) {
        egsInformation("\n\negs_brachy Source Information\n%s\n", string(80,'=').c_str());
        egsInformation("%s\n\n", source->getSourceDescription());
        if (applied_source_coord_transform) {
            egsInformation(
                "Applied source coordinate transform to %d source location(s)\n",
                (int)source_transforms.size()
            );
        }
        egsInformation("Number of source locations = %d\n", source_transforms.size());
        egsInformation("Single source generator    = %s\n", (single_generator ? "yes" : "no"));
        egsInformation("Source | Location (x cm, y cm, z cm)  | Rotated | Weight\n%s\n", string(80,'-').c_str());
        for (size_t tt =0; tt < source_transforms.size(); tt++) {
            EGS_Vector trans = source_transforms[tt]->getTranslation();
            egsInformation(
                "%6d | ( % 7.3F, % 7.3F, % 7.3F) |  %5s  | % 7.2G\n",
                tt+1, trans.x, trans.y, trans.z,
                source_transforms[tt]->hasRotation() ? "true":"false",
                source_weights[tt]
            );
        }
    }

    if (rndm) {
        egsInformation("\n\n");
        rndm->describeRNG();
    }

    if (a_objects_list.size() > 0) {
        egsInformation("The following ausgab objects are included in the simulation\n");
        egsInformation("===========================================================\n\n");
        for (size_t j=0; j<a_objects_list.size(); ++j) {
            egsInformation("%s",a_objects_list[j]->getObjectDescription());
        }
        egsInformation("\n\n");
    }

    printIncludedFiles();

    if (final_job) {
        helpInit(0,false);
    }
}

bool containsInclude(string str) {
    string::iterator end_pos = std::remove(str.begin(), str.end(), ' ');
    str.erase(end_pos, str.end());
    size_t found = str.find("includefile");
    return found != string::npos;
}

void EB_Application::printIncludedFiles() {


    string fname = input_path;
    egsInformation("\n\nIncluded Files\n%s\n", string(80,'=').c_str());
    egsInformation("Input file:\n\t%s\n", fname.c_str());
    egsInformation("The following files were included in this simulation:\n");
    ifstream inf(fname.c_str());

    string line;
    while (inf) {
        getline(inf, line);
        if (containsInclude(line)) {
            egsInformation("\t%s\n", muen::trim(line).c_str());
        }
    };

}


// The transformations are protected members of the egs++ geometries, which have
// no function that returns them: classes derived from the geometries can read
// them. The geometries are told by their type names, because dynamic_cast fails
// on macOS, where egs++ loads its own copy of a library that egs_brachy is
// linked to.
EGS_AffineTransform childToParent(EGS_BaseGeometry *parent, size_t child) {

    struct Transformed : public EGS_TransformedGeometry {
        static const EGS_AffineTransform &of(EGS_BaseGeometry *g) {
            return static_cast<EGS_TransformedGeometry *>(g)->*(&Transformed::T);
        }
    };
    struct Envelope : public EGS_AEnvelope {
        static const vector<EGS_AffineTransform *> &of(EGS_BaseGeometry *g) {
            return static_cast<EGS_AEnvelope *>(g)->*(&Envelope::transforms);
        }
    };

    if (GeomInfo::isTransformedCopy(parent)) {
        return Transformed::of(parent);
    }
    const string type = parent->getType();
    if (child > 0 && (type == "EGS_AEnvelope" || type == "EGS_ASwitchedEnvelope")) {
        // the base geometry comes first, then the inscribed copies
        return *Envelope::of(parent).at(child - 1);
    }
    return EGS_AffineTransform();
}


int EB_Application::initGeometry() {
    // override default initGeometry so we can manually create our own geometry
    // which will allow us to track region numbers for each geometry object individually

    timing_blocks.addTimer("egs_brachy::initGeometry");

    // first function that is called once the log file is open
    reportUnknownInputs();

    EGS_Input *ginput = input->getInputItem("geometry definition");

    if (!ginput) {
        egsWarning("EB_Application::createGeometry: no geometry specification in this input\n");
        egsFatal("Simulation stopped\n");
    }

    int err = ginfo.initializeFromInput(ginput);
    if (err) {
        egsWarning("EB_Application::createGeometry: incomplete or incorrect geometry specification\n");
        delete ginput;
        egsFatal("Simulation stopped\n");
    }

    err = EGS_AdvancedApplication::initGeometry();

    if (err) {
        egsWarning("Failed to create a geometry from input file\n");
        delete ginput;
        egsFatal("Simulation stopped\n");
    }
	
    geometry->ref();

    ginfo.setGeometryIndexes(geometry);



    if (run_mode == RM_SUPERPOSITION) {
        if (ginfo.source_envelope_name == "") {
            egsFatal("Missing 'source envelope geometry' input required for superposition mode\n");
        }

        source_envelope_geom = EGS_BaseGeometry::getGeometry(ginfo.source_envelope_name);
        if (!source_envelope_geom) {
            egsFatal("source envelope geometry '%s' can not be found\n", ginfo.source_envelope_name.c_str());
        }

        if (source_envelope_geom->getType() != "EGS_ASwitchedEnvelope") {
            egsFatal("You must use an %s source envelope geometry type for superposition mode\n", "EGS_ASwitchedEnvelope");
        }
        superpos_geom = static_cast<EGS_ASwitchedEnvelope *>(source_envelope_geom);
        // its regions in the simulation geometry, for hasInactiveGeom, which
        // takes its own region numbers
        ginfo.checkNumbered(ginfo.source_envelope_name, "source envelope", true);
        superpos_offset = ginfo.localToGlobal(GeomRegT(source_envelope_geom, 0));
    }else{
        for (int gg=0; gg < ginfo.ngeom; gg++) {
            GeomRegionInfo gr = ginfo.ordered_geom_data[gg];
            if (gr.type == "EGS_ASwitchedEnvelope"){
                egsFatal("EGS_ASwitchedEnvelope should not be used when not using 'run mode = superposition\n");
            }
        }
    }


    err = initSourceTransforms();
    if (err) {
        egsFatal("Failed to initiate source locations\n");
    }

    delete ginput;

    err = createPhantoms();
    if (err) {
        egsWarning("Failed to create phantom objects\n");
        egsFatal("Simulation stopped\n");
    }

    err = correctVolumes();

    timing_blocks.stopTimer();
    return 0;

}

vector<EGS_AffineTransform *> EB_Application::createTransforms(EGS_Input *input) {

    vector<EGS_AffineTransform *> transforms;
    if (input) {
        EGS_Input *trans_inp;

        while ((trans_inp = input->takeInputItem("transformation"))) {
            EGS_AffineTransform *transform = EGS_AffineTransform::getTransformation(trans_inp);
            if (!transform) {
                egsWarning("Invalid transform input given\n");

            }
            transforms.push_back(transform);
            delete trans_inp;

        }
    }

    return transforms;

}

int EB_Application::initSourceTransforms() {

    if (!input) {
        return -1;
    }

    EGS_Input *source_inp = input->getInputItem("source definition");

    if (!source_inp) {
        return -1;
    }


    EGS_Input *source_loc_inp = source_inp->takeInputItem("transformations");

    if (source_loc_inp) {
        source_transforms = createTransforms(source_loc_inp);
        delete source_loc_inp;
    }

    if (source_transforms.size() == 0) {
        EGS_AffineTransform *unity_trans = new EGS_AffineTransform();
        source_transforms.push_back(unity_trans);
        egsWarning("EB_Application:: missing or invalid source `transformations` input item. Assuming single source at origin\n");
    }

    EGS_Input *coord_inp = source_inp->takeInputItem("source coordinate transform");
    if (coord_inp) {
        EGS_AffineTransform *coord_transform = EGS_AffineTransform::getTransformation(coord_inp);
        if (coord_inp->getInputItem("transformation")) {
            delete coord_inp;
            egsFatal("EB_Application:: `source coordinate transform` must contain exactly one transformation\n");
        }
        delete coord_inp;
        if (!coord_transform) {
            egsFatal("EB_Application:: invalid `source coordinate transform` input\n");
        }
        for (size_t i = 0; i < source_transforms.size(); i++) {
            EGS_AffineTransform *composed = new EGS_AffineTransform(
                (*coord_transform) * (*source_transforms[i]));
            delete source_transforms[i];
            source_transforms[i] = composed;
        }
        delete coord_transform;
        applied_source_coord_transform = true;
    }

    nsources = (int)source_transforms.size();
    base_transform = source_transforms[0];
    base_transform_inv = new EGS_AffineTransform(base_transform->inverse());

    EGS_Input *source_overlap_inp = source_inp->takeInputItem("source overlap check");
    if (source_overlap_inp){
        int err = checkSourceOverlaps(source_overlap_inp);
        if (err){
            egsFatal("EB_Application:: checkSourceOverlaps detected an error.");
        }
    }

    return 0;

}

int EB_Application::checkSourceOverlaps(EGS_Input *inp) {

    timing_blocks.addTimer("egs_brachy::checkSourceOverlaps");

    vector<string> yn_choices;
    yn_choices.push_back("no");
    yn_choices.push_back("yes");
    bool check_source_overlap = (bool)inp->getInput("check source overlaps", yn_choices, 0);

    if (!check_source_overlap || source_transforms.size() <= 1){
        /* not requested or only 1 source so no need to check for overlap */
        timing_blocks.stopTimer();
        return 0;
    }

    vector<string> mode_choices;
    mode_choices.push_back("warning");
    mode_choices.push_back("fatal");

    bool fatal = (bool)inp->getInput("warning mode", mode_choices, 1);

    EGS_Input *shape_inp = inp->takeInputItem("shape");

    EGS_BaseShape *bounds = EGS_BaseShape::createShape(shape_inp);

    if (!shape_inp) {
        egsWarning("egs_brachy::checkSourceOverlaps - no `shape` input found.\n");
        return 1;
    }

    EGS_Float bounds_volume = ebvolcor::getShapeVolume(shape_inp);
    if (bounds_volume < 0){
        egsWarning("egs_brachy::checkSourceOverlaps - Unable to get shape volume.");
        return 1;
    }

    vector<string> excluded;
    inp->getInput("excluded geometries", excluded);

    EGS_Float density;
    int err = inp->getInput("density of random points (cm^-3)", density);
    if (err) {
        egsWarning("egs_brachy::checkSourceOverlaps - The volume correction 'density of random points (cm^-3)' input was not found. Using 1E6/cm^3\n");
        density = 1E6;
    }
    EGS_I64 npoints = (EGS_I64)floor(max(1., density*bounds_volume));


    EGS_RandomGenerator *rng = EGS_RandomGenerator::defaultRNG();
    EGS_Vector point;

    /* find first source geometry defined */
    EGS_BaseGeometry *base_source = 0;
    string base_source_name;
    for (int gg=0; gg < ginfo.ngeom; gg++) {
        GeomRegionInfo gr = ginfo.ordered_geom_data[gg];
        if (find(ginfo.source_names.begin(), ginfo.source_names.end(), gr.name) != ginfo.source_names.end()){
            base_source = EGS_BaseGeometry::getGeometry(gr.name);
            base_source_name = gr.name;
            break;
        }
    }
    if (!base_source){
        egsFatal("egs_brachy::checkSourceOverlaps - did not find base source geometry");
    }

    /* now lets see if our base source is in an autoenvelope */
    EGS_AffineTransform base_transform;
    EGS_AffineTransform inv_base_transform;
    for (int gg=0; gg < ginfo.ngeom; gg++) {
        GeomRegionInfo gr = ginfo.ordered_geom_data[gg];
        if (find(gr.children.begin(), gr.children.end(), base_source_name) != gr.children.end()){
            /* base source is child of this geometry */
            if (gr.type != "EGS_AEnvelope" && gr.type != "EGS_ASwitchedEnvelope"){
                base_transform = *source_transforms[0];
                inv_base_transform = base_transform.inverse();
            }
            break;
        }
    }

    vector<int> overlaps;

    for (EGS_I64 i=0; i < npoints; i++) {

        /* Generate a point and check if its contained within base source. If
         * it's not actually in a source, go back and generate a new point.  */
        point = bounds->getRandomPoint(rng);
        base_transform.transform(point);
        if (base_source->isWhere(point) < 0) {
            continue;
        }
        inv_base_transform.transform(point);

        for (size_t sa_idx = 0; sa_idx < source_transforms.size(); sa_idx++){

            overlaps.clear();

            EGS_Vector transformed(point);

            // transform from point relative to origin to point
            // relative to source A we are checking against other sources (B)
            source_transforms[sa_idx]->transform(transformed);

            for (size_t sb_idx = sa_idx + 1; sb_idx < source_transforms.size(); sb_idx++){

                EGS_Vector inner_transformed(transformed);

                // use current source we are checking transform to back relative to origin
                source_transforms[sb_idx]->inverse().transform(inner_transformed);
                base_transform.transform(inner_transformed);
                if (base_source->isWhere(inner_transformed) >= 0) {
                    /* point falls within Source A & B so they must be overlapping */
                    overlaps.push_back(sa_idx);
                    overlaps.push_back(sb_idx);
                    goto overlap_found;
                }
            }
        }
    }

overlap_found:

    if (rng){
        delete rng;
    }
    if (shape_inp){
        delete shape_inp;
    }
    timing_blocks.stopTimer();

    if (overlaps.size() > 1){
        string msg = "Possible overlap of sources: ";
        for (int i=0; i < overlaps.size(); i++){
            msg += to_string(overlaps[i]);
            if (i != overlaps.size() -1 ){
                msg += ", ";
            }
        }
        egsInformation((msg+"\n").c_str());
    }

    if (overlaps.size() > 1){
        return fatal ? 1 : 0;
    }

    return 0;
}

namespace {

/* the sources of the source envelope of a superposition run */
class EnvelopeSources : public ebvolcor::SourceSwitch {
    EGS_ASwitchedEnvelope *envelope;
    int nsources;
    int offset;                // first region of the envelope in the simulation geometry
    vector<int> first_regions; // of each inscribed copy, in the envelope
public:
    EnvelopeSources(EGS_ASwitchedEnvelope *env, int nsrc, int first_region) :
        envelope(env), nsources(nsrc), offset(first_region) {
        if (!envelope) {
            return;
        }
        // the copies follow the base geometry, in the order of their locations
        EGS_BaseGeometry *base = envelope->getLocalFromGlobalReg(0).first;
        for (int ir = envelope->regions() - 1; ir > 0; ir--) {
            pair<EGS_BaseGeometry *, int> local = envelope->getLocalFromGlobalReg(ir);
            if (local.first == base) {
                break;
            }
            ir -= local.second;
            first_regions.insert(first_regions.begin(), ir);
        }
    }
    int locationOf(int global_reg) {
        return int(upper_bound(first_regions.begin(), first_regions.end(), global_reg - offset)
                   - first_regions.begin()) - 1;
    }
    void presentOnly(int source) {
        envelope->setActiveByIndex(source);
    }
    void presentNone() {
        envelope->setActiveGeometries(vector<EGS_BaseGeometry *>());
    }
    void presentAll() {
        presentNone();
        for (int i=0; i < nsources; i++) {
            envelope->activateByIndex(i);
        }
    }
};

}

// Stop if copies of a phantom are at several positions, unless the input gives
// the volume of each of its regions.
void EB_Application::checkPhantomPositions(const vector<GivenVolume> &given) {

    for (size_t p=0; p < phantom_geoms.size(); p++) {
        EGS_BaseGeometry *phantom = phantom_geoms[p]->geometry;
        const string name = phantom->getName();
        // a phantom can be placed twice at the same position, e.g. as the base
        // of an envelope that is inscribed in the phantom
        const bool one_position = phantom_geoms[p]->hasOnePosition();
        string repeater = ginfo.repeaterOf(name, one_position);
        if (repeater.empty()) {
            if (one_position) {
                continue;
            }
            // e.g. a transformed copy in another base region of a CD geometry
            repeater = geometry->getName();
        }

        // readGivenVolumes makes sure that these are different regions
        int n_given = 0, n_real = 0;
        for (size_t v=0; v < given.size(); v++) {
            n_given += given[v].phantom == phantom_geoms[p];
        }
        for (int ir=0; ir < phantom->regions(); ir++) {
            n_real += phantom->isRealRegion(ir);
        }

        if (n_given < n_real) {
            egsFatal(
                "\nEB_Application: copies of the phantom geometry '%s' are at several positions\n"
                "in the geometry '%s'. egs_brachy has one dose for each voxel of a phantom,\n"
                "which would be the sum of the doses in the copies.\n"
                "For the dose at each position, define a separate geometry there. A copy made with\n"
                "egs_gtransformed or with a replica input is still the same phantom.\n"
                "For the mean dose in the copies, give the volume of all copies together for each\n"
                "region of the phantom, in a 'phantom region volumes' block.\n",
                name.c_str(), repeater.c_str()
            );
        }
        egsWarning(
            "\nEB_Application: copies of the phantom geometry '%s' are at several positions\n"
            "in the geometry '%s'. Its doses are the mean doses in the copies if the volumes\n"
            "in 'phantom region volumes' are those of all copies together.\n",
            name.c_str(), repeater.c_str()
        );
    }
}


// the volumes given in the `phantom region volumes` blocks
void EB_Application::readGivenVolumes(EGS_Input *vol_cor_inp, vector<GivenVolume> &given) {

    map<string, set<int> > seen; // region numbers, by phantom
    EGS_Input *ij;
    while ((ij = vol_cor_inp->takeInputItem("phantom region volumes")) != 0) {

        string phant_name;
        ij->getInput("phantom name", phant_name);
        EB_Phantom *phant = getPhantomByName(phant_name);
        if (!phant) {
            egsFatal("`phantom region volumes` specified for phantom `%s` which does not exist.", phant_name.c_str());
        }

        vector<string> regions;
        ij->getInput("region numbers", regions);

        vector<EGS_Float> volumes;
        ij->getInput("region volumes", volumes);

        if (regions.size() != volumes.size()){
            egsFatal(
                "Mismatched number of inputs for `region numbers` and `region volumes` for phantom `%s`",
                phant_name.c_str()
            );
        }else if (regions.size() == 0){
            egsFatal(
                "Missing `region numbers` or `region volumes` input for `phantom region volumes` block for phantom `%s`",
                phant_name.c_str()
            );
        }

        for (size_t r = 0; r < regions.size(); r++){
            int ir;
            if (!toRegionNumber(regions[r], ir)) {
                egsFatal("\nThe volumes of the phantom '%s' in a 'phantom region volumes' block:\n"
                         "'%s' in 'region numbers' is not an integer.\n", phant_name.c_str(), regions[r].c_str());
            }
            phant->checkVolumeRegion(ir, seen[phant_name], "a 'phantom region volumes' block");
            if (!(volumes[r] >= 0)) {
                egsFatal("\nThe volume of region %d of the phantom '%s' in a 'phantom region volumes'\n"
                         "block is %g cm^3. A volume must be 0 or more.\n",
                         ir, phant_name.c_str(), volumes[r]);
            }
            GivenVolume volume = {phant, ir, volumes[r]};
            given.push_back(volume);
        }

        delete ij;
    }
}


int EB_Application::correctVolumes() {


    timing_blocks.addTimer("egs_brachy::correctVolumes");
    EGS_Input *vol_cor_inp = input->takeInputItem("volume correction");

    const bool has_block = vol_cor_inp != 0;
    walk_src_known = false;
    if (has_block) {

        // read these before the corrections, which can take a while, to stop
        // early if there is a mistake in them
        vector<GivenVolume> given;
        readGivenVolumes(vol_cor_inp, given);
        checkPhantomPositions(given);

        EnvelopeSources envelope_sources(superpos_geom, nsources, superpos_offset);
        bool superposition = run_mode == RM_SUPERPOSITION;
        if (superposition) {
            envelope_sources.presentAll();
        }
        ebvolcor::VolumeCorrector vc(vol_cor_inp, phantom_geoms, geometry, &ginfo, source_transforms,
                                     superposition ? &envelope_sources : 0);

        source_vc_results = vc.runSourceCorrection(timing_blocks);

        EGS_Float walk_src_r = 0;
        walk_src_known = vc.getSourceCylinder(walk_src_r, walk_src_z0, walk_src_z1);
        walk_src_r2 = walk_src_r*walk_src_r;

        gen_vc_results = vc.runGeneralCorrection(timing_blocks);
        if (superposition) {
            envelope_sources.presentAll();
        }

        file_vc_results = vc.runFileCorrection(timing_blocks);

        // these replace the volumes found above
        for (size_t v=0; v < given.size(); v++) {
            given[v].phantom->setGivenVolume(given[v].region, given[v].volume);
        }

        if (superposition && nsources > 1) {
            envelope_sources.presentNone();
            warnSourceVolumesMissing();
            envelope_sources.presentAll();
        }

        delete vol_cor_inp;

    } else {
        egsWarning("Input item `volume correction` was not found\n");
        checkPhantomPositions(vector<GivenVolume>());
    }

    /* now we check to ensure that user has specified volumes for any phantoms
     * which require it. Without a volume correction block the simulation goes
     * on, with a warning: it can be for a spectrum or a phase space only. */
    for (size_t p=0; p < phantom_geoms.size(); p++){
        EB_Phantom *phant = phantom_geoms[p];
        if (!phant->needs_user_geoms) {
            continue;
        }
        if (has_block && phant->getRegionsWithCorrections().empty()) {
            egsFatal(
                "\nThe volumes of the regions of the phantom '%s' are missing. egs_brachy cannot\n"
                "calculate the volumes of a phantom of type %s: give them in a\n"
                "'phantom region volumes' block, or in a volume correction file.\n",
                phant->geometry->getName().c_str(), phant->geometry->getType().c_str()
            );
        }
        warnRegionsWithoutVolume(phant);
    }

    timing_blocks.stopTimer();

    return 0;

}


// Without a source volume correction, egs_brachy does not know how much of a
// voxel the source that is present in a history takes up, see
// EB_Phantom::getSuperpositionVolume. That does not matter for a phantom that
// no source is in, e.g. outside of a needle or an eye plaque. No source is
// present when this is called, so hasInactiveGeom is true for each region that
// one can be in.
void EB_Application::warnSourceVolumesMissing() {

    string names;
    for (size_t p=0; p < phantom_geoms.size(); p++) {
        const set<int> &regions = phantom_geoms[p]->global_regions;
        bool missing = false;
        for (set<int>::const_iterator r = regions.begin(); r != regions.end() && !missing; ++r) {
            missing = phantom_geoms[p]->sourceVolumesMissing(ginfo.phantomRegFromRegion(*r)) &&
                      superpos_geom->hasInactiveGeom(*r - superpos_offset);
        }
        if (missing) {
            names += (names.empty() ? "'" : ", '") + phantom_geoms[p]->geometry->getName() + "'";
        }
    }
    if (names.empty()) {
        return;
    }
    egsWarning("\nThe volumes of %s are corrected without a source volume correction. In a\n"
               "superposition run, egs_brachy then uses the full volume of a voxel in every history\n"
               "in which a source that can be in the voxel is absent. The dose is too low in a voxel\n"
               "that also holds part of the source that is present, or of another object. Include a\n"
               "source volume correction as well.\n", names.c_str());
}


// No dose is scored in a region without a volume. That is as intended for a
// region that is not of interest, but it can also be an oversight.
void EB_Application::warnRegionsWithoutVolume(EB_Phantom *phant) {

    const size_t max_listed = 20;

    set<int> missing;
    for (set<int>::const_iterator r = phant->global_regions.begin(); r != phant->global_regions.end(); ++r) {
        int ir = ginfo.phantomRegFromRegion(*r);
        // no dose is scored in a source or in vacuum
        if (phant->geometry->isRealRegion(ir) && !phant->hasVolCor(ir) && !ginfo.isSource(*r) &&
                geometry->medium(*r) >= 0) {
            missing.insert(ir);
        }
    }
    if (missing.empty()) {
        return;
    }

    string listed;
    size_t n = 0;
    for (set<int>::const_iterator r = missing.begin(); r != missing.end() && n < max_listed; ++r, ++n) {
        listed += (n ? ", " : "") + to_string(*r);
    }
    if (missing.size() > max_listed) {
        listed += ", ...";
    }
    egsWarning("\nThe phantom '%s' has %d region(s) without a volume: %s\n"
               "No dose is scored in them. Volumes are given in a 'phantom region volumes' block, or\nin a volume correction file.\n",
               phant->geometry->getName().c_str(), (int)missing.size(), listed.c_str());
}

// set up Phantom objects for any geometries that user has requested scoring for
int EB_Application::createPhantoms() {

    for (size_t idx=0; idx < ginfo.phantom_names.size(); idx++) {
        string name = ginfo.phantom_names[idx];

        EGS_BaseGeometry *phant_geom = EGS_BaseGeometry::getGeometry(name);
        if (!phant_geom) {
            egsInformation("\n\nUnable to find phantom geometry `%s`.\n\n    This is a fatal error\n\n", name.c_str());
            return 1;
        }

        // A transformed copy does not report the volumes or the bounds of
        // its voxels: egs++ answers 1 cm^3 for any region.
        if (phant_geom->getType() == "EGS_XYZGeometryT") {
            egsFatal(
                "\nEB_Application::createPhantoms: the phantom geometry '%s' is a transformed\n"
                "copy (egs_gtransformed) of an XYZ geometry, which does not give the volumes\n"
                "of its voxels. Use the geometry that it is a copy of as the phantom instead:\n"
                "'%s' in 'phantom geometries' scores the dose in the copy. The\n"
                "positions in its dose files are those before the transformation.\n"
                "With several copies, define one XYZ geometry for each.\n",
                name.c_str(), ginfo.volumeGeometry(phant_geom)->getName().c_str()
            );
        }

        set<int> global_regions;

        for (int reg=0; reg < ginfo.nreg_total; reg++) {
            if (ginfo.phantomFromRegion(reg) == (int)idx) {
                global_regions.insert(reg);
            }
        }

        if (global_regions.size()==0) {
            egsFatal(
                "EB_Application::createPhantoms - No phantom regions detected for geometry '%s'.\n"
                "Are you sure your phantom was included in the final simulation geometry?\n",
                (phant_geom->getName()).c_str()
            );
        }
        EB_Phantom *phantom = new EB_Phantom(this, phant_geom, global_regions, nsources, &pevent_pub);
        EGS_AffineTransform to_sim;
        bool one_position = ginfo.positionOf(phant_geom, to_sim);
        phantom->setPosition(to_sim, one_position); // checkPhantomPositions stops if there are several
        phantom_geoms.push_back(phantom);

    }

    return 0;

}


void EB_Application::findRunSpectrum(EGS_Input *source_definition) {

    run_spectrum = EB_RunSpectrum();

    string sim_source;
    source_definition->getInput("simulation source", sim_source);

    // take the source inputs to look at them, then put them back
    vector<EGS_Input *> items;
    EGS_Input *src;
    while ((src = source_definition->takeInputItem("source")) != 0) {
        items.push_back(src);

        string name;
        src->getInput("name", name);
        if (name != sim_source) {
            continue;
        }

        EGS_Input *spec = src->getInputItem("spectrum");
        if (spec) {
            run_spectrum.has_block = true;

            // the type decides whether the spectrum file is used at all
            vector<string> type;
            spec->getInput("type", type);
            for (size_t i = 0; i < type.size(); i++) {
                run_spectrum.type += (i ? " " : "") + type[i];
            }

            string file;
            if (run_spectrum.type == "tabulated spectrum" && !spec->getInput("spectrum file", file)) {
                size_t first = file.find_first_not_of(" \t\r");
                size_t last = file.find_last_not_of(" \t\r");
                run_spectrum.file = first == string::npos ? "" : file.substr(first, last - first + 1);
            }
            delete spec;
        }
    }

    for (vector<EGS_Input *>::iterator item = items.begin(); item != items.end(); item++) {
        source_definition->addInputItem(**item);
        delete *item;
    }
}

int EB_Application::initSource() {


    EGS_Input *source_inp = input->getInputItem("source definition");

    if (!source_inp) {
        return -1;
    }


    /* check if user has defined source weighting */
    source_inp->getInput("source weights", source_weights);
    source_weights_input = source_weights;

    findRunSpectrum(source_inp);

    // make sure that source_weights always has length==nsources
    if ((int)source_weights.size() > nsources) {
        egsWarning("\nThe 'source weights' input has %d values and there %s %d source location%s.\n"
                   "Only the first %d %s used.\n", (int)source_weights.size(), nsources == 1 ? "is" : "are",
                   nsources, nsources == 1 ? "" : "s", nsources, nsources == 1 ? "is" : "are");
    }
    source_weights.resize(nsources, 1);

    // normalize weights
    double max_wt = *max_element(source_weights.begin(), source_weights.end());
    vector<EGS_Float>::iterator it =source_weights.begin();
    for (; it != source_weights.end(); ++it) {
        *it /= max_wt;
    }
    mean_source_weight = accumulate(source_weights.begin(), source_weights.end(), EGS_Float(0))/nsources;

    int err = EGS_AdvancedApplication::initSource();
    if (err) {
        egsFatal("Failed to initialize source\n");
    }

    string stype = source->getObjectType();
    // sources reading particles from a file created from a known number of
    // original histories: doses are normalized to the original histories
    // (source->getFluence()), not to the number of particles read
    is_phsp_source = stype == "EGS_PhspSource" || stype == "EB_IAEAPHSPSource" || stype == "IAEA_PhspSource";

    if (is_phsp_source && !single_generator) {
        single_generator = true;
        egsInformation("Phase space being used. Overriding requested 'single generator = no' parameter. Setting to 'yes'\n");
    }


    return err;

}

int EB_Application::initSimulation() {

    timing_blocks.addTimer("egs_brachy::initSimulation");
    checkInput();
    initRunMode();

    int res = EGS_AdvancedApplication::initSimulation();

    if (run_mode == RM_VC_ONLY) {
        output_3ddose_files = false;
        describeSimulation();
        finishSimulation();
        timing_blocks.stopTimer();
        vc_only_done = res == 0;
        return 1;
    }

    timing_blocks.stopTimer();
    return res;

}

extern "C" {
    APP_EXPORT shared_ptr<EGS_InputStruct> getAppSpecificInputs();
}

void EB_Application::checkInput() {

    strict_input = true;
    EGS_Input *run_control = input->getInputItem("run control");
    if (run_control) {
        vector<string> yn_choices;
        yn_choices.push_back("no");
        yn_choices.push_back("yes");
        strict_input = (bool)run_control->getInput("strict input", yn_choices, 1);
        delete run_control;
    }

    // inputs of egs++ that are not part of the description of a library
    shared_ptr<EGS_InputStruct> known = make_shared<EGS_InputStruct>();
    addmcBlock(known);
    addRngDefinitionBlock(known);
    addRunControlBlock(known);
    addMediaDefBlock(known);

    shared_ptr<EGS_BlockInput> medium = known->getBlockInput("media definition")->getBlockInput("myMediumName");
    medium->addSingleInput("density correction file", false, "The density correction file of the medium.");

    shared_ptr<EGS_BlockInput> geom = known->addBlockInput("geometry definition");
    geom->addSingleInput("simulation geometry", true, "The name of the geometry that is used in the simulation.");
    geom->addBlockInput("geometry");

    shared_ptr<EGS_BlockInput> src = known->addBlockInput("source definition");
    src->addSingleInput("simulation source", true, "The name of the source that is used in the simulation.");
    src->addBlockInput("source");

    known->addBlockInput("ausgab object definition")->addBlockInput("ausgab object");

    known->addBlockInputs(getAppSpecificInputs()->getBlockInputs());

    // older name of the block, which is still read
    vector<shared_ptr<EGS_BlockInput> > blocks = known->getBlockInputs();
    for (size_t i=0; i < blocks.size(); i++) {
        if (egsEquivStr(blocks[i]->getTitle(), "MC transport parameter")) {
            shared_ptr<EGS_BlockInput> old_name = known->addBlockInput("transport parameter");
            vector<shared_ptr<EGS_SingleInput> > inputs = blocks[i]->getSingleInputs();
            for (size_t j=0; j < inputs.size(); j++) {
                old_name->addSingleInput(inputs[j]->getTag(), false, inputs[j]->getDescription());
            }
        }
    }

    string dso_dir = egsJoinPath(egsJoinPath(egsJoinPath(hen_house, "egs++"), "dso"), CONFIG_NAME);
    EB_InputChecker checker(known->getBlockInputs(), dso_dir);
    unknown_inputs = checker.check(input);
}

void EB_Application::reportUnknownInputs() {

    if (unknown_inputs.empty()) {
        return;
    }

    egsInformation("\n\nUnknown inputs\n%s\n\n", string(80,'=').c_str());
    egsInformation("The following inputs are not recognized in the input block that they are in:\n\n");
    for (size_t i=0; i < unknown_inputs.size(); i++) {
        egsWarning("    %s\n", unknown_inputs[i].message().c_str());
    }

    if (strict_input) {
        egsFatal("\nSimulation stopped: the input file has %d unknown input(s), listed above.\n"
                 "With 'strict input = no' in the run control block, the simulation runs without them.\n",
                 (int)unknown_inputs.size());
    }
    egsInformation("\nThe simulation runs without them ('strict input = no' in the run control block).\n\n");
}

int EB_Application::initRunControl() {

    vector<string> format_choices;
    format_choices.push_back("text");
    format_choices.push_back("gzip");
    EGS_Input *run_control = input->getInputItem("run control");
    int format = run_control->getInput("egsdat file format", format_choices, 0);
    output_egsdat_format = format == 0 ? "text" : "gzip";

    vector<string> calculations;
    calculations.push_back("first");
    calculations.push_back("resume");
    calculations.push_back("restart");
    calculations.push_back("combine");
    calculations.push_back("analyze");
    new_simulation = run_control->getInput("calculation", calculations, 0) == 0;

    // A uniform run can be requested with -u or in the input: egs_brachy needs
    // its own run control object for both
    vector<string> rco_types;
    rco_types.push_back("simple");
    rco_types.push_back("uniform");
    rco_types.push_back("balanced");
    string library;
    bool uniform_input = n_parallel > 0 && run_control->getInput("library", library) != 0 &&
                         run_control->getInput("rco type", rco_types, 2) == 1;

    if (run) {
        delete run;
    }
    if (simple_run) {
        run = new EGS_RunControl(this);
    }
    else if (uniform_run || uniform_input) {
        run = new EB_UniformRunControl(this, output_egsdat_format);
    }
    else {
        run = EGS_RunControl::getRunControlObject(this);
    }
    if (!run) {
        return 1;
    }
    return 0;
}

int EB_Application::initRunMode() {
    timing_blocks.addTimer("egs_brachy::initRunMode");

    string run_mode_inp;
    EGS_Input *rm = input->takeInputItem("run mode");
    if (!rm) {
        timing_blocks.stopTimer();
        return 1;
    }

    vector<string> choices;
    choices.push_back("normal"); // RM_NORMAL
    choices.push_back("superposition"); //RM_SUPERPOSITION
    choices.push_back("volume correction only"); //RM_VC_ONLY

    run_mode = (RunMode)rm->getInput("run mode", choices, (int)RM_NORMAL);
    run_mode_name = choices[run_mode];


    vector<string> yn_choices;
    yn_choices.push_back("no");
    yn_choices.push_back("yes");

    single_generator = (bool)rm->getInput("single generator", yn_choices, 1);

    delete rm;

    timing_blocks.stopTimer();

    return 0;

}

int EB_Application::initCrossSections() {
    timing_blocks.addTimer("egs_brachy::initCrossSections");
    EGS_Input *transportp = input->getInputItem("MC transport parameter");
    if (!transportp) {
        transportp = input->getInputItem("transport parameter");
    }

    if (!transportp) {
        egsFatal("Missing `MC transport parameter` input item\n");
        return 1;
    }

    int err = transportp->getInput("fluorescent photon cutoff", flu_cutoff);
    if (err) {
        flu_cutoff = 0.001;
    }

    startRecordingInformation();
    int ret = EGS_AdvancedApplication::initCrossSections();
    transport_metadata = transportMetadata(stopRecordingInformation());

    global_ecut = the_bounds->ecut;
    global_pcut = the_bounds->pcut;

    err = transportp->getInput("source ecut", source_ecut);
    if (err) {
        source_ecut = global_ecut;
    }

    err = transportp->getInput("source pcut", source_pcut);
    if (err) {
        source_pcut = global_pcut;
    }

    // The cross section, stopping power and range data of a medium start at
    // its production thresholds AE and AP, and the lookups are not checked
    // against the start of the data. Below AE an electron's range is negative
    // and the run hangs or stops on negative step errors; below AP the photon
    // cross sections are read from outside the data. EGSnrc raises its own
    // cutoffs to AE and AP, but the source cutoffs are applied here, in
    // startNewParticle and enterNewRegion. AE and AP come from the PEGS4 data
    // file or, in a pegsless run, from the media definition, where they
    // default to the global ECUT and PCUT and are the same for all media.
    if (the_media->nmed > 0) {

        // the medium with the highest threshold is the one that sets the limit
        int med_ae = 0, med_ap = 0;
        for (int imed = 1; imed < the_media->nmed; imed++) {
            if (the_thresh->ae[imed] > the_thresh->ae[med_ae]) {
                med_ae = imed;
            }
            if (the_thresh->ap[imed] > the_thresh->ap[med_ap]) {
                med_ap = imed;
            }
        }
        const EGS_Float ae_max = the_thresh->ae[med_ae];
        const EGS_Float ap_max = the_thresh->ap[med_ap];

        // a cutoff that differs from the threshold only by rounding is meant
        // to be equal to it
        const EGS_Float cut_tol = 1e-6;
        if (source_ecut < ae_max && source_ecut >= ae_max - cut_tol) {
            source_ecut = ae_max;
        }
        if (source_pcut < ap_max && source_pcut >= ap_max - cut_tol) {
            source_pcut = ap_max;
        }

        const bool pegsless = the_egsio->is_pegsless;
        const char *where = pegsless ? "all media" : "highest among the media used";

        if (source_ecut < ae_max) {
            egsWarning(
                "\nSource ECUT is below the electron production threshold AE.\n"
                "    Source ECUT = %g MeV (`MC transport parameter` input)\n"
                "    AE          = %g MeV (%s)\n"
                "Electrons cannot be transported below AE, where the cross section data of a\n"
                "medium start. Both values are total energies.\n",
                source_ecut, ae_max, where
            );
            if (pegsless) {
                egsWarning(
                    "AE is the `ae` value of the media definition or, if it gives none,\n"
                    "`Global ECUT`. To fix the input, either\n"
                    "  - set `Source ECUT` to %g or higher, or\n"
                    "  - set `ae` in the media definition to %g or lower.\n",
                    ae_max, source_ecut
                );
            } else {
                egsWarning(
                    "AE is set by the PEGS4 data file. To fix the input, either\n"
                    "  - set `Source ECUT` to %g or higher, or\n"
                    "  - use data with an AE of %g or lower.\n",
                    ae_max, source_ecut
                );
            }
        }
        if (source_pcut < ap_max) {
            egsWarning(
                "\nSource PCUT is below the photon production threshold AP.\n"
                "    Source PCUT = %g MeV (`MC transport parameter` input)\n"
                "    AP          = %g MeV (%s)\n"
                "Photons cannot be transported below AP, where the cross section data of a\n"
                "medium start.\n",
                source_pcut, ap_max, where
            );
            if (pegsless) {
                egsWarning(
                    "AP is the `ap` value of the media definition or, if it gives none,\n"
                    "`Global PCUT`. To fix the input, either\n"
                    "  - set `Source PCUT` to %g or higher, or\n"
                    "  - set `ap` in the media definition to %g or lower.\n",
                    ap_max, source_pcut
                );
            } else {
                egsWarning(
                    "AP is set by the PEGS4 data file. To fix the input, either\n"
                    "  - set `Source PCUT` to %g or higher, or\n"
                    "  - use data with an AP of %g or lower.\n",
                    ap_max, source_pcut
                );
            }
        }
        if (source_ecut < ae_max || source_pcut < ap_max) {
            egsFatal("\nSimulation stopped: a source cutoff is below a production threshold (see above).\n");
        }
    }

    egsInformation("\negs_brachy transport parameter options:\n%s\n",string(80,'-').c_str());
    egsInformation("Fluorescent photon cutoff                         %.3G\n", flu_cutoff);
    egsInformation("Source PCUT                                       %.3G\n", source_pcut);
    egsInformation("Source ECUT                                       %.3G\n", source_ecut);

    transport_metadata.add("Fluorescent photon cutoff", flu_cutoff);
    transport_metadata.add("Source PCUT", source_pcut);
    transport_metadata.add("Source ECUT", source_ecut);

    timing_blocks.stopTimer();
    return ret;
}


int EB_Application::initScoring() {

    timing_blocks.addTimer("egs_brachy::initScoring");

    EGS_Input *options = input->takeInputItem("scoring options");

    if (options) {

        initGCRScoring(options);
        initAusgabCalls();
        initTrackLengthScoring(options);
        initEDepScoring(options);
        initScatScoring(options);
        initXCCScaling(options);
        initDoseScaling(options);
        initSpectrumScoring(options);

        escoring = new EnergyScoringStats(&pevent_pub);

        initPHSPScoring(options);
        initOutputFiles(options);


        delete options;
    } else {
        egsFatal("\n\nMissing input section 'scoring options'\n\n");
    }

    initVarianceReduction();

    timing_blocks.stopTimer();
    return 0;
}

void EB_Application::initGCRScoring(EGS_Input *inp) {

    gcr_phantom = 0;
    gcr_phantom_reg = 0;

    vector<string> gcr_inp;
    int err = inp->getInput("current result phantom region", gcr_inp);
    if (err || gcr_inp.size()==0) {
        gcr_phantom = phantom_geoms[0];
        gcr_phantom_reg = 0;
        return;
    }


    // user requested a phantom, find it
    if (gcr_inp.size() >= 1) {
        for (size_t idx=0; idx < ginfo.phantom_names.size(); idx++) {
            if (ginfo.phantom_names[idx] == gcr_inp[0]) {
                gcr_phantom = phantom_geoms[idx];
            }
        }
    }

    // couldn't find requested phantom
    if (!gcr_phantom) {
        egsWarning(
            "Did not find '%s' phantom for getCurrentResult. Using phantom %s\n",
            gcr_inp[0].c_str(), ginfo.phantom_names[0].c_str()
        );
        gcr_phantom = phantom_geoms[0];
        gcr_phantom_reg = 0;
        return;
    }

    // user has also requested a region
    if (gcr_inp.size() > 1) {
        int ireg = atol(gcr_inp[1].c_str());
        if (ireg > 0 && ireg < gcr_phantom->geometry->regions()) {
            gcr_phantom_reg = ireg;
        }
    }

}

EB_Phantom* EB_Application::getPhantomByName(string name){
    for (size_t idx=0; idx < ginfo.phantom_names.size(); idx++) {
        if (ginfo.phantom_names[idx] == name) {
            return phantom_geoms[idx];
        }
    }

    return 0;
}


void EB_Application::initOutputFiles(EGS_Input *inp) {

    vector<string> yn_choices;
    yn_choices.push_back("no");
    yn_choices.push_back("yes");
    output_egsphant = (bool)inp->getInput("output egsphant files", yn_choices, 0);
    output_voxinfo = (bool)inp->getInput("output voxel info files", yn_choices, 0);
    inp->getInput("output volume correction files for phantoms", output_volcor_phantoms);

    vector<string> format_choices;
    format_choices.push_back("text");
    format_choices.push_back("gzip");

    int format = inp->getInput("dose file format", format_choices, 0);
    output_dose_format = format == 0 ? "text" : "gzip";

    format = inp->getInput("egsphant file format", format_choices, 0);
    output_egsphant_format = format == 0 ? "text" : "gzip";

    format = inp->getInput("voxel info file format", format_choices, 0);
    output_voxinfo_format = format == 0 ? "text" : "gzip";

    format = inp->getInput("volume correction file format", format_choices, 0);
    output_volcor_format = format == 0 ? "text" : "gzip";

    inp->getInput("record initial particle positions", record_n_init);

    metadata_writer.setEnabled(inp->getInput("output metadata files", yn_choices, 1) == 1);

}

void EB_Application::initPHSPScoring(EGS_Input *inp) {

    EGS_Input *phsp_inp = inp->takeInputItem("phsp scoring");

    if (phsp_inp) {
        phsp = new PHSPControl(phsp_inp, base_transform_inv, this, &pevent_pub);
    }

}


int EB_Application::initVarianceReduction() {

    timing_blocks.addTimer("egs_brachy::initVarianceReduction");

    egsInformation("\n\negs_brachy Variance Reduction Information\n%s\n\n",string(80,'=').c_str());

    EGS_Input *vr = input->takeInputItem("variance reduction");
    do_walk = false;
    walk_scored = false;
    walk_count = walk_voxels = 0;
    if (vr) {
        initPhotonWalk(vr);
    }

    /* Range rejection on by default in non source objects
     * and off in any source objects */
    global_i_do_rr = true;
    global_e_max_rr = 2.511;

    source_i_do_rr = false;
    source_e_max_rr = 0.512;

    the_egsvr->i_do_rr = (int)source_i_do_rr;
    the_egsvr->e_max_rr = source_e_max_rr;

    if (!vr) {
        egsInformation("Global Range Rejection                           = %s\n",  global_i_do_rr ? "Yes" : "No");
        egsInformation("Global Range Rejection Maximum Energy            = %.3G MeV\n",  global_e_max_rr);
        egsInformation("Source Range Rejection                           = %s\n",  source_i_do_rr ? "Yes" : "No");
        egsInformation("Source Range Rejection Maximum Energy            = %.3G MeV\n",  source_e_max_rr);
        timing_blocks.stopTimer();
        return 1;
    }


    EGS_Input *ri = vr->takeInputItem("particle recycling");
    if (ri) {
        if (score_scat) {
            egsFatal("Primary-scatter dose scoring is not available with recycling. Please turn off recycling or disable scatter dose scoring.\n");
        }
        egsInformation("Particle Recycling\n");
        recycle_opts = new RecycleOpts(ri);
        recycle_opts->printInfo();
        if (!single_generator) {
            single_generator = true;
            egsInformation("    Overriding requested 'single generator = no' parameter. Setting to 'yes'\n");
        }
        if (recycle_opts->rotate && run_mode != RM_VC_ONLY) {
            checkSourceSymmetry();
        }
        egsInformation("\n");

        delete ri;
    }
    
    /* Range rejection */
    vector<string> yn_choices;
    yn_choices.push_back("no");
    yn_choices.push_back("yes");

    string old_rr_setting;
    int err = vr->getInput("range rejection", old_rr_setting);
    if (!err) {
        egsFatal(
            "'range rejection' is not a valid setting for egs_brachy.\n"
            "Please use 'global range rejection' and 'source range rejection' settings instead.\n"
        );
    }

    EGS_Float old_rr_max_e;
    err = vr->getInput("range rejection max energy", old_rr_max_e);
    if (!err) {
        egsFatal(
            "'range rejection max energy' is not a valid setting for egs_brachy.\n"
            "Please use 'global range rejection max energy' and 'source range rejection max energy' settings instead.\n"
        );
    }


    global_i_do_rr = vr->getInput("global range rejection", yn_choices, 1);
    egsInformation("Global Range Rejection                           = %s\n",  global_i_do_rr ? "Yes" : "No");
    if (global_i_do_rr) {
        int err = vr->getInput("global range rejection max energy", global_e_max_rr);
        if (err) {
            global_e_max_rr = 2.511;
        }
        if (global_e_max_rr < 0.512) {
            egsFatal("Global Range Rejection max energy must be at least 0.512MeV\n");
        } else {
            egsInformation("Global Range Rejection Maximum Energy            = %.3G MeV\n",  global_e_max_rr);
        }
    }

    source_i_do_rr = vr->getInput("source range rejection", yn_choices, 0);
    egsInformation("Source Range Rejection                           = %s\n",  source_i_do_rr ? "Yes" : "No");
    if (source_i_do_rr) {
        int err = vr->getInput("source range rejection max energy", source_e_max_rr);
        if (err) {
            source_e_max_rr = 2.511;
        }
        if (source_e_max_rr < 0.512) {
            egsFatal("Source Range Rejection max energy must be at least 0.512MeV\n");
        } else {
            egsInformation("Source Range Rejection Maximum Energy            = %.3G MeV\n",  source_e_max_rr);
        }
    }

    the_egsvr->i_do_rr = source_i_do_rr;
    the_egsvr->e_max_rr = source_e_max_rr;


    /* Brem Cross Section Enhancement*/
    err = initBCSE(vr);
    egsInformation("BCSE                                      = %s\n",  do_bcse ? "Yes" : "No");
    if (!err) {
        egsInformation(
            "    Brem Cross Section Enhancement medium = %s (%d)\n",
            EGS_BaseGeometry::getMediumName(bcse_med_num), bcse_med_num
        );
        egsInformation("    Brem Cross Section Enhancement factor = %.3G\n", bcse_factor);
    }


    /* Brem Splitting */
    err = vr->getInput("split brem photons", nbr_split);
    egsInformation("Brem Splitting                            = %s\n",  nbr_split > 1? "Yes" : "No");
    if (!err && nbr_split > 1) {
        do_brem_split = true;
        egsInformation("    Splitting brem photons N times        = %d\n", nbr_split);
        the_egsvr->nbr_split = nbr_split;
    }


    /* Charged Particle Russian Roulette*/
    err =  initRussianRoulette(vr);
    egsInformation("Charged Particle Russian Roulette         = %s\n", the_egsvr->i_play_RR ? "Yes" : "No");
    if (!err || the_egsvr->i_play_RR) {

        if (bcse_factor > 1) {
            the_egsvr->prob_RR = 1./(nbr_split*bcse_factor);
            egsInformation(
                "    Survival probability (1/nbrsplt*bcse) = 1/(%d*%.3G) (%.3G%%)\n",
                nbr_split, bcse_factor,  the_egsvr->prob_RR*100
            );
        } else {
            the_egsvr->prob_RR = 1./nbr_split;
            egsInformation(
                "    Survival probability  (1/nbrsplt)     = 1/%d (%.3G%%)\n",
                nbr_split, the_egsvr->prob_RR*100
            );
        }
    }


    delete vr;
    timing_blocks.stopTimer();
    return 0;

}

void EB_Application::checkSourceSymmetry() {

    // the particles are generated in the first source
    if (run_mode == RM_SUPERPOSITION) {
        superpos_geom->setActiveByIndex(0);
    }

    // a source that differs from its rotation only in a very small part is
    // taken to be symmetric
    const int npaths = 10000;
    const EGS_Float max_changed = 0.01;

    SourceSymmetry symmetry(geometry, &ginfo, source_transforms[0]);
    const EGS_Float changed = symmetry.changedPaths(npaths);

    if (changed < 0) {
        egsWarning("\nParticle recycling: no source geometry was found at the first source location, so it is\n"
                   "not known if the source is symmetric about its axis.\n");
        return;
    }

    source_symmetric = changed <= max_changed ? 1 : 0;
    egsInformation("    Source symmetric about its axis      = %s\n", source_symmetric ? "yes" : "no");
    if (source_symmetric) {
        return;
    }

    egsWarning("\nParticle recycling: the recycled particles are rotated by a random angle about the z axis\n"
               "of the source, and the source geometries are not symmetric about this axis (%.1f%% of the\n"
               "straight paths through them change with the rotation). The dose is then an average over all\n"
               "angles of the source, not the dose of the source as it is placed.\n", 100*changed);

    if (symmetry.distanceToSource() > 0) {
        egsWarning("The origin of the source is not in a source geometry: the closest one is %.3g cm away.\n",
                   symmetry.distanceToSource());
    }

    // The histories of an earlier simulation have been rotated already, and
    // other recycling inputs would change the normalization of its dose
    if (recycle_opts->allow_asymmetric || !new_simulation) {
        return;
    }

    egsFatal("\nSimulation stopped. This also happens if the source transformations are not the same as those\n"
             "of the source geometry. If they are the same, the ways to go on are:\n"
             "  - For the dose of the source as it is placed, use these inputs in the particle recycling\n"
             "    block:\n"
             "        times to reuse recycled particles = 1\n"
             "        rotate recycled particles = no\n"
             "  - For the average over all angles, use:\n"
             "        allow asymmetric source = yes\n"
             "%s",
             run_mode == RM_SUPERPOSITION ? "" :
             "  - If the source is symmetric, and a shield or an applicator around it is not, list only the\n"
             "    source in 'source geometries', and use an 'extra volume correction' for the shield or the\n"
             "    applicator.\n");
}

int EB_Application::initRussianRoulette(EGS_Input *scoring_options) {

    vector<string> yn_choices;
    yn_choices.push_back("no");
    yn_choices.push_back("yes");

    int play_rr = scoring_options->getInput("russian roulette", yn_choices, 0);
    if (play_rr == 0) {
        return 1;
    }

    the_egsvr->i_play_RR = 1;

    AusgabCall rr_calls[] = {
        BeforeBrems, AfterBrems,
        BeforeAnnihFlight, AfterAnnihFlight,
        BeforeAnnihRest, AfterAnnihRest,
        FluorescentEvent
    };

    int ncalls = sizeof(rr_calls)/sizeof(rr_calls[0]);
    enableAusgabCalls(ncalls, rr_calls);

    return 0;
}

int EB_Application::initBCSE(EGS_Input *inp) {

    vector<string> bcse_inp;
    int err = inp->getInput("bcse medium", bcse_inp);
    if (err || bcse_inp.size()==0) {
        return 1;
    }

    bcse_med_num = EGS_BaseGeometry::getMediumIndex(bcse_inp[0]);
    if (bcse_med_num < 0) {
        egsWarning("Requested an unknown medium `%s` for BCSE\n",bcse_inp[0].c_str());
        return 1;
    }


    if (bcse_inp.size() == 1) {
        bcse_factor = DEFAULT_BCSE_FACTOR;
    } else {
        bcse_factor = atof(bcse_inp[1].c_str());
    }

    do_bcse = bcse_factor > 1;
    if (!do_bcse) {
        return 1;
    }

    the_egsvr->i_play_RR = 1;

    AusgabCall bcse_calls[] = {BeforeBrems, AfterBrems, FluorescentEvent};
    enableAusgabCalls(3, bcse_calls);

    int egs_med_num = bcse_med_num+1;
    F77_OBJ_(egs_bcse, EGS_BCSE)(&egs_med_num, &bcse_factor);

    return 0;
}

void EB_Application::initSpectrumScoring(EGS_Input *scoring_input) {

    bool header_printed = false;

    while (EGS_Input *spec_inp=scoring_input->takeInputItem("spectrum scoring")) {

        if (!header_printed) {
            egsInformation("\n\negs_brachy Spectrum Scoring Information\n%s\n\n",string(80,'=').c_str());
            header_printed = true;
        }

        BaseSpectrumScorer *scorer = BaseSpectrumScorer::getSpectrumScorer(spec_inp, source, &ginfo, &pevent_pub);

        if (scorer) {
            if (is_phsp_source) {
                scorer->allowForPhspRounding();
            }
            scorer->checkEnergyRange();
            spectrum_scorers.push_back(scorer);
            egsInformation("Added scorer with title: %s\n", scorer->getInfo().c_str());
        }
        delete spec_inp;
    }
}

void EB_Application::clearAusgabCalls() {
    // UnknownCall is the number of calls, not a call: the arrays of flags
    // end at UnknownCall - 1
    for (size_t call=BeforeTransport; call < UnknownCall; call++) {
        setAusgabCall((AusgabCall)call, false);
    }

}

void EB_Application::initAusgabCalls() {


    clearAusgabCalls();

    AusgabCall always_call[] = {BeforeTransport, AfterTransport, FluorescentEvent};
    enableAusgabCalls(3, always_call);

}



void EB_Application::initTrackLengthScoring(EGS_Input *scoring_options) {

    vector<string> choices;
    choices.push_back("no");
    choices.push_back("yes");

    score_tlen = scoring_options->getInput("score tracklength dose", choices, 1);

    if (score_tlen) {
        for (size_t p=0; p < phantom_geoms.size(); p++) {
            phantom_geoms[p]->enableTLenScoring();
        }
        initMuenData(scoring_options);
    }

}

map<string, string> getMuenForMedia(EGS_Input *scoring_options) {

    map<string, string> muen_for_med;

    vector<string> muen_meds;
    scoring_options->getInput("muen for media", muen_meds);

    for (size_t i=0; i < muen_meds.size(); i++) {
        string med_name = muen_meds[i];
        muen_for_med[med_name] = med_name;
    };

    EGS_Input *muen_inp;
    while ((muen_inp = scoring_options->takeInputItem("muen for medium"))) {
        string scoring, transport;
        int err = muen_inp->getInput("transport medium", transport);
        if (err) {
            egsFatal("Missing 'transport medium' key in 'muen for medium' block\n");
            delete muen_inp;
        }
        err = muen_inp->getInput("scoring medium", scoring);
        if (err) {
            egsFatal("Missing 'scoring medium' key in 'muen for medium' block\n");
            delete muen_inp;
        }

        muen_for_med[transport] = scoring;

        delete muen_inp;
    }

    return muen_for_med;

}

void EB_Application::initMuenData(EGS_Input *scoring_options) {

    egsInformation("\n\negs_brachy Muen Data Information\n%s\n\n",string(80,'=').c_str());

    string muen_file;
    bool missing_muen = scoring_options->getInput("muen file", muen_file) != 0;
    if (missing_muen) {
        egsFatal("\n\nMissing input scoring options: muen file\n\n    This is a fatal error\n\n");
    }
    muen_file = egsExpandPath(muen_file);

    // transport med name -> scoring med name
    media_muen_names = getMuenForMedia(scoring_options);

    if (media_muen_names.size()==0) {
        egsWarning(
            "EB_Application:: missing or invalid 'muen for media' input item or 'muen substitution' block(s).\n"
            "   No muen data has been read.\n"
        );
    }

    // read muen data file and set media_muen for all media requested
    muen::MuenDataParser dp;
    int err = dp.setMuenFile(muen_file);
    if (err) {
        egsFatal("Failed to read muen data from %s\n",muen_file.c_str());
    }

    egsInformation("Read muen data from %s\n", muen_file.c_str());

    map<string, string>::iterator mit = media_muen_names.begin();
    for (; mit != media_muen_names.end(); mit++) {

        string transport_med = mit->first;
        string scoring_med = mit->second;
        EGS_Interpolator *tmp_muen = dp.getMuenInterpolator(scoring_med);
        if (!tmp_muen) {
            egsFatal("EB_Application::Failed to get muen interpolator for %s\n", scoring_med.c_str());
        }

        // The muen data must reach the highest energy of the source. Only the
        // photons of positrons that annihilate can have more, see
        // muenOutsideData()
        EGS_Float muen_emax = dp.getMaxEnergy(scoring_med);
        if (source && source->getEmax() > muen_emax) {
            egsFatal(
                "EB_Application:: The source has energies up to %g MeV and the muen data of %s end at %g MeV.\n"
                "The tracklength dose needs muen data up to the highest energy of the source. Either\n"
                "use a muen file that reaches %g MeV, or score the energy deposited:\n"
                "    score tracklength dose = no\n"
                "    score energy deposition = yes\n",
                source->getEmax(), scoring_med.c_str(), muen_emax, source->getEmax()
            );
        }

        int med_idx = EGS_BaseGeometry::getMediumIndex(transport_med);
        if (med_idx < 0) {
            egsFatal(
                "EB_Application:: You requested scoring medium %s for transport medium %s but %s"
                " is not present in the geometry\n", scoring_med.c_str(), transport_med.c_str(), transport_med.c_str()
            );
        }

        media_muen[med_idx] = tmp_muen;
        if ((int)media_muen_by_index.size() <= med_idx) {
            media_muen_by_index.resize(med_idx + 1, 0);
        }
        media_muen_by_index[med_idx] = tmp_muen;
        egsInformation(
            "Set medium %d (%s) to use muen data: %s\n",
            med_idx, transport_med.c_str(), scoring_med.c_str()
        );
    }


}

void EB_Application::enableAusgabCalls(int ncalls, AusgabCall calls[]) {
    for (int i= 0; i <  ncalls; i++) {
        setAusgabCall(calls[i], true);
    }

}

void EB_Application::initEDepScoring(EGS_Input *scoring_options) {
    // Set up energy deposition scoring if requested by user

    vector<string> choices;
    choices.push_back("no");
    choices.push_back("yes");

    score_edep = scoring_options->getInput("score energy deposition", choices, 0);

    if (score_edep) {
        for (size_t p=0; p < phantom_geoms.size(); p++) {
            phantom_geoms[p]->enableInteractionScoring();
        }

        AusgabCall edep_calls[] = {ExtraEnergy, UserDiscard, PegsCut, EgsCut};
        enableAusgabCalls(4, edep_calls);
    }
}

void EB_Application::initScatScoring(EGS_Input *scoring_options) {
    // Set up energy deposition scoring if requested by user

    vector<string> choices;
    choices.push_back("no");
    choices.push_back("yes");

    score_scat = scoring_options->getInput("score scatter dose", choices, 0);
    if (score_scat && !score_tlen) {
        egsFatal("\nPrimary-scatter dose scoring requires tracklength scoring. Please enable tracklength scoring or disable scatter dose scoring.\n");
    }

    if (score_scat && (source_transforms.size() > 1)) {
        egsFatal("\nPrimary-scatter dose scoring is only available in simulations with a single source. Please simulate a single source or disable scatter dose scoring.\n");
    }

    if (score_scat && is_phsp_source) {
        egsFatal("\nPrimary-scatter dose scoring is not available with phase-space sources. Please do not use a phase-space source or disable scatter dose scoring.\n");
    }

    if (score_scat) {

        for (size_t p=0; p < phantom_geoms.size(); p++) {
            phantom_geoms[p]->enableScatterScoring();
        }

        // the calls in isScatterCall(), and AfterCompton
        AusgabCall photon_scat_calls[] = {
            BeforeAnnihFlight, BeforeAnnihRest,
            BeforePair, BeforeCompton, BeforePhoto, BeforeRayleigh,
            AfterCompton // not counted: to undo the count of a rejected event
        };

        int ncalls = sizeof(photon_scat_calls)/sizeof(photon_scat_calls[0]);
        enableAusgabCalls(ncalls, photon_scat_calls);
    }
}

void EB_Application::initDoseScaling(EGS_Input *scoring_options) {

    EGS_Float scale = 1.;

    int err = scoring_options->getInput("dose scaling factor", scale);

    EGS_Input *abs_inp = scoring_options->takeInputItem("absolute dose");
    if (abs_inp) {
        if (!err) {
            egsFatal("\n\nAbsolute dose: the scoring options have both 'dose scaling factor' and an 'absolute dose' block.\n"
                     "The 'absolute dose' block sets the factor that is applied to the doses. Remove one of the two.\n"
                     "Simulation stopped\n\n");
        }
        if (score_scat) {
            egsFatal("\n\nAbsolute dose: primary and scatter doses are normalized to the radiant energy, and\n"
                     "cannot be converted to absolute dose. Remove 'score scatter dose' or the 'absolute dose' block.\n"
                     "Simulation stopped\n\n");
        }
        run_spectrum.source_type = source->getObjectType();
        absolute_dose.init(abs_inp, ginfo.source_data, run_spectrum, run_mode == RM_SUPERPOSITION,
                           source_weights_input, nsources);
        delete abs_inp;
        scale = absolute_dose.factor;
        absolute_dose.printSummary();
    }

    if ((!err || absolute_dose.requested) && scale > 0) {
        for (size_t p=0; p < phantom_geoms.size(); p++) {
            phantom_geoms[p]->setDoseScale(scale);
            phantom_geoms[p]->setAbsoluteDose(absolute_dose.requested);
        }
    }
}

void EB_Application::initXCCScaling(EGS_Input *scoring_options) {

    EGS_Input *scale;

    while ((scale = scoring_options->takeInputItem("scale xcc"))) {
        vector<string> tmp;
        int err = scale->getInput("scale xcc",tmp);
        //egsInformation("Found 'scale xcc', err=%d tmp.size()=%d\n",err,tmp.size());
        if (!err && tmp.size() == 2) {
            int imed = EGS_BaseGeometry::getMediumIndex(tmp[0]) + 1;
            if (imed > 0) {
                EGS_Float fac = atof(tmp[1].c_str());
                egsInformation("\n ***** Scaling xcc of medium %d with %G\n",imed,fac);
                F77_OBJ_(egs_scale_xcc,EGS_SCALE_XCC)(&imed,&fac);
            }
        }
        delete scale;
    }

    while ((scale = scoring_options->takeInputItem("scale bc"))) {
        vector<string> tmp;
        int err = scale->getInput("scale bc",tmp);
        //egsInformation("Found 'scale xcc', err=%d tmp.size()=%d\n",err,tmp.size());
        if (!err && tmp.size() == 2) {
            int imed = EGS_BaseGeometry::getMediumIndex(tmp[0]) + 1;
            if (imed > 0) {
                EGS_Float fac = atof(tmp[1].c_str());
                egsInformation("\n ***** Scaling bc of medium %d with %G\n",imed,fac);
                F77_OBJ_(egs_scale_bc,EGS_SCALE_BC)(&imed,&fac);
            }
        }
        delete scale;
    }
}


void EB_Application::copyParticleToSourceLoc(EGS_Particle *p, int source, bool kill_orig, bool rotate,
        EGS_Float new_wt) {

    // copy current location of particle
    EGS_Vector new_loc(p->x);
    EGS_Vector new_dir(p->u);

    // first move back to non transformed location
    base_transform_inv->transform(new_loc);
    base_transform_inv->rotate(new_dir);

    if (rotate) {
        double angle = 2*M_PI*rndm->getUniform();
        EGS_RotationMatrix rot = EGS_RotationMatrix::rotZ(angle);
        new_loc *= rot;
        new_dir *= rot;
    }

    // now transform particle to position of requested source
    source_transforms[source]->transform(new_loc);
    source_transforms[source]->rotate(new_dir);

    // where is new particle
    int new_reg = geometry->isWhere(new_loc);
    int new_med = new_reg >= 0 ? geometry->medium(new_reg) : -1;

    // add a new particle to top of stack

    int cur_np = the_stack->np;
    int new_np = the_stack->np+1;
    int np_idx = new_np-1;

    the_stack->ir[np_idx] = new_reg + 2;
    the_stack->latch[np_idx] = p->latch;
    the_stack->E[np_idx] = p->E;
    the_stack->wt[np_idx] = new_wt;;
    the_stack->iq[np_idx] = p->q;
    the_stack->x[np_idx] = new_loc.x;
    the_stack->y[np_idx] = new_loc.y;
    the_stack->z[np_idx] = new_loc.z;
    the_stack->u[np_idx] = new_dir.x;
    the_stack->v[np_idx] = new_dir.y;
    the_stack->w[np_idx] = new_dir.z;
    the_stack->dnear[np_idx] = 0; // set to 0 because this move happens at boundary

    the_stack->np += 1;
    the_stack->npold = cur_np;

    // When this function is called from ausgab, the last copy put on the
    // stack is the particle that EGSnrc goes on with, at the point where it
    // was with the original particle: after a step, in PHOTON or ELECTR. The
    // region change of that step is done by then (medium = medium_new and so
    // on) and egsStartParticle() is not called for this copy. So set here
    // what egsStartParticle() sets, for the region the copy is in: the
    // medium, the relative density, the magnetic field scaling, the
    // cut-off energies and the range rejection. Without this, the copy takes
    // its first step with those of the region that the original particle
    // entered when it left its source. Any other copy is started with
    // egsStartParticle() when its turn comes, which sets them again.
    if (new_reg >= 0) {
        the_useful->medium = new_med+1;
        startNewParticle();
    }

    the_epcont->irnew = new_reg+2;
    the_useful->medium_new = new_med+1;

    enterNewRegion();

    if (kill_orig) {
        the_stack->wt[np_idx-1] = 0;
        p->wt = 0;
    }
}

void EB_Application::setRangeRejection(int ireg) {

    if (ginfo.isSource(ireg)) {
        the_egsvr->i_do_rr = source_i_do_rr;
        the_egsvr->e_max_rr = source_e_max_rr;
    } else {
        the_egsvr->i_do_rr = global_i_do_rr;
        the_egsvr->e_max_rr = global_e_max_rr;
    }
}

void EB_Application::startNewParticle() {

    EGS_AdvancedApplication::startNewParticle();

    int ireg = the_stack->ir[the_stack->np-1] - 2;
    if (ginfo.isSource(ireg)) {
        the_bounds->ecut = source_ecut;
        the_bounds->pcut = source_pcut;
    } else {
        the_bounds->ecut = global_ecut;
        the_bounds->pcut = global_pcut;
    }

    // the last particle can have ended in a region with another setting
    setRangeRejection(ireg);

}

void EB_Application::enterNewRegion() {

    EGS_AdvancedApplication::enterNewRegion();

    int ireg = the_epcont->irnew-2;
    if (ginfo.isSource(ireg)) {
        the_bounds->ecut_new = source_ecut;
        the_bounds->pcut_new = source_pcut;
    } else {
        the_bounds->ecut_new = global_ecut;
        the_bounds->pcut_new = global_pcut;
    }

    setRangeRejection(ireg);

}

void EB_Application::discardTopParticle(int idisc) {

    top_p.wt = 0;
    the_stack->wt[the_stack->np-1] = 0;
    the_epcont->idisc = idisc;

}

EGS_Float EB_Application::historyWeight() {

    if (recycle_opts && run_mode != RM_SUPERPOSITION) {
        return mean_source_weight;
    }

    return source_weights[active_source];
}

void EB_Application::addRecycledParticlesToStack(EGS_Particle *p, bool new_hist) {

    if (!recycle_opts) {
        return;
    }

    // In a superposition run the copies stay with the active source, whose
    // weight the particle has already. Otherwise take off the weight that the
    // history was started with; each copy gets that of the source it goes to.
    const bool superposition = run_mode == RM_SUPERPOSITION;
    const EGS_Float wt = superposition ? p->wt : p->wt/historyWeight();

    for (int recycle_idx=0; recycle_idx < recycle_opts->nrecycle; recycle_idx++) {

        int start_loc, stop_loc;

        if (superposition) {
            start_loc = active_source;
            stop_loc = start_loc + 1;
        } else {
            start_loc = 0;
            stop_loc = nsources;
        }

        for (int source_loc = start_loc; source_loc < stop_loc; source_loc++) {
            // we only want to kill the original particle if this is not
            // new history from phsp
            bool kill =  source_loc == start_loc && recycle_idx == 0 && !new_hist;
            EGS_Float new_wt = superposition ? wt : wt*source_weights[source_loc];
            copyParticleToSourceLoc(p, source_loc, kill, recycle_opts->rotate, new_wt);
        }
    }


}

bool EB_Application::isStuck() {

    /* if particle number has changed, reset the stuck particle counter so that
     * particles generated from splitting don't trigger same position error */
    bool same_particle = the_stack->npold == the_stack->np;
    if (!same_particle){
        steps_at_same_loc = 0;
        return false;
    }

    cur_R = top_p.x.length2();
    bool in_same_pos = fabs(cur_R - last_R) < SAME_POSITION_TOLERANCE;
    if (in_same_pos) {
        steps_at_same_loc++;
    }
    last_R = cur_R;

    if (steps_at_same_loc > NUM_STUCK_STEPS) {
        //PRINT_PARTICLE(top_p);
        egsWarning("Particle hasn't moved in %d steps. Discarding particle\n", NUM_STUCK_STEPS);
        printParticleWithSpherical(top_p);
        n_stuck++;
        discardTopParticle();

        return true;
    }
    return false;

}

/* Whether an ausgab call is for an interaction that counts as a scatter: those
 * of photons, and the annihilation of positrons. Other calls can be on for
 * variance reduction, e.g. before and after bremsstrahlung, and do not count. */
static bool isScatterCall(int iarg) {
    switch (iarg) {
    case EGS_Application::BeforeAnnihFlight:
    case EGS_Application::BeforeAnnihRest:
    case EGS_Application::BeforePair:
    case EGS_Application::BeforeCompton:
    case EGS_Application::BeforePhoto:
    case EGS_Application::BeforeRayleigh:
        return true;
    default:
        return false;
    }
}

/* The mass energy absorption coefficient at an energy outside of the data. The
 * energy is that of the photon of this step, gle its logarithm.
 *
 * Above the data, it is extrapolated, up to twice the highest energy. The
 * slope, in log-log scale, is that of the data from 82% of this energy on and
 * not that of the last interval, which is so narrow that the noise of the data
 * sets its slope. Further up, and below the data, the value would be a guess:
 * the run stops. */
EGS_Float EB_Application::muenOutsideData(const EGS_Interpolator *interp, EGS_Float gle) {

    const EGS_Float x1 = interp->getXmax();
    const EGS_Float max_extrapolation = log(2.);

    if (gle < interp->getXmin() || gle > x1 + max_extrapolation) {
        egsFatal("\n\nThe tracklength dose needs the muen data at %g MeV, the energy of a photon in the phantom.\n"
                 "The muen data of this medium are from %g to %g MeV. Use a muen file that covers the energies of\n"
                 "the photons. For a source of positrons, these include the annihilation photons of 0.511 MeV and\n"
                 "more. Or score the energy deposited:\n"
                 "    score tracklength dose = no\n"
                 "    score energy deposition = yes\n",
                 exp(gle), exp(interp->getXmin()), exp(x1));
    }

    n_above_muen++;
    if (gle > max_gle_above_muen) {
        max_gle_above_muen = gle;
        end_of_muen = x1;
    }

    const EGS_Float x0 = max(interp->getXmin(), x1 - 0.2);
    const EGS_Float muen0 = interp->interpolate(x0);
    const EGS_Float muen1 = interp->interpolate(x1);
    if (x0 >= x1 || muen0 <= 0 || muen1 <= 0) {
        return muen1;
    }
    return muen1*pow(muen1/muen0, (gle - x1)/(x1 - x0));
}

void EB_Application::initPhotonWalk(EGS_Input *vr) {

    vector<string> yn;
    yn.push_back("no");
    yn.push_back("yes");
    do_walk = vr->getInput("photon walk", yn, 0) == 1;
    egsInformation("Photon walk                                      = %s\n", do_walk ? "Yes" : "No");
    if (do_walk) {
        string problem = setupPhotonWalk();
        if (!problem.empty()) {
            egsFatal("\nThis simulation cannot use 'photon walk = yes': %s.\n"
                     "With 'photon walk = no', photons take a step for each voxel.\n", problem.c_str());
        }
        egsInformation("Photon walk, cylinder around the source          = radius %g cm, z from %g to %g cm\n",
                       sqrt(walk_src_r2), walk_src_z0, walk_src_z1);
    }
}

/* returns the reason why the simulation cannot use the photon walk, empty if it can */
string EB_Application::setupPhotonWalk() {

    if (run_mode != RM_NORMAL) {
        return "it needs 'run mode = normal'";
    }
    if (phantom_geoms.size() != 1) {
        return "it needs one phantom";
    }
    if (nsources != 1) {
        return "it needs one source location";
    }
    if (!score_tlen) {
        return "it needs 'score tracklength dose = yes'";
    }
    if (extra_scoring_reg.size()) {
        return "it has extra scoring regions";
    }
    if (spectrum_scorers.size()) {
        return "it scores a spectrum";
    }
    if (phsp) {
        return "it scores a phase space";
    }
    if (!walk_src_known) {
        return "it needs a source volume correction with a shape that is a box, a cylinder or a sphere\n"
               "and holds the whole source (a warning above tells if the shape does not)";
    }
    if (containsDynamic()) {
        return "it has moving geometries or sources";
    }

    EGS_BaseGeometry *g = phantom_geoms[0]->geometry;
    const string type = g->getType();
    if (type == "EGS_RZ") {
        walk_grid = WALK_RZ;
    }
    else if (type == "EGS_XYZGeometry") {
        walk_grid = WALK_XYZ;
    }
    else if (type == "EGS_cSpheres") {
        walk_grid = WALK_SPHERES;
    }
    else {
        return "it needs an rz, xyz or spherical phantom (egs_rz, EGS_XYZGeometry or egs_spheres)";
    }
    if (geometry->hasRhoScaling()) {
        return "it needs a phantom without density scaling";
    }
    const int ndir = walk_grid == WALK_RZ ? 2 : walk_grid == WALK_XYZ ? 3 : 1;
    walk_nreg = 1;
    for (int dir=0; dir<ndir; dir++) {
        const bool radius = walk_grid == WALK_SPHERES || (walk_grid == WALK_RZ && dir == 1);
        walk_n[dir] = g->getNRegDir(dir);
        walk_nreg *= walk_n[dir];
        walk_bounds[dir].clear();
        for (int i=0; i<=walk_n[dir]; i++) {
            const EGS_Float bound = g->getBound(dir, i);
            walk_bounds[dir].push_back(radius ? bound*bound : bound);
        }
    }

    // the walk relies on the center of the spheres, which a phantom does not tell
    if (walk_grid == WALK_SPHERES) {
        for (int ir=0; ir<walk_nreg; ir++) {
            const EGS_Float r0 = sqrt(walk_bounds[0][ir]), r1 = sqrt(walk_bounds[0][ir+1]), eps = 1e-6*(r1 - r0);
            for (int k=0; k<12; k++) {
                const EGS_Float r = (k < 6 ? r0 + eps : r1 - eps)*(k%2 ? 1 : -1);
                const int axis = (k/2)%3;
                if (g->isWhere(EGS_Vector(axis == 0 ? r : 0, axis == 1 ? r : 0, axis == 2 ? r : 0)) != ir) {
                    return "the center of a spherical phantom must be at the origin";
                }
            }
        }
    }

    // the walk relies on this numbering, at this position, and on one medium
    for (int ir=0; ir<walk_nreg; ir++) {
        const EGS_Vector x = walkPoint(ir, 0.5, 0.5, 0.5);
        if (g->isWhere(x) != ir || ginfo.phantomRegFromRegion(ir) != ir ||
                geometry->medium(ir) != geometry->medium(0) || (!inWalkCylinder(x) && geometry->isWhere(x) != ir)) {
            return "the phantom must be the envelope of the sources, of one medium, with nothing else in it";
        }
    }
    // everything that is not the phantom must be in the source
    for (int ir=walk_nreg; ir<geometry->regions(); ir++) {
        if (geometry->isRealRegion(ir) && !ginfo.isSource(ir)) {
            return "a geometry other than the phantom is not in 'source geometries'";
        }
    }

    // ... and in the cylinder. checkSourcesInShape() does not see a part that is
    // diagonal to the shape, so look at a million points or more, as many in each
    // voxel. What is too small for this is found by photonWalk().
    const int npoint = max(max(1, 1000000/walk_nreg), min(16, 10000000/walk_nreg));
    double f0 = 0, f1 = 0, f2 = 0;
    for (int ir=0; ir<walk_nreg; ir++) {
        for (int k=0; k<npoint; k++) {
            // additive sequence, more even than random numbers in most places
            f0 = fmod(f0 + 0.8191725133961645, 1.);
            f1 = fmod(f1 + 0.6710436067037893, 1.);
            f2 = fmod(f2 + 0.5497004779019703, 1.);
            const EGS_Vector x = walkPoint(ir, (k + f0)/npoint, f1, f2);
            if (!inWalkCylinder(x) && geometry->isWhere(x) >= walk_nreg) {
                return walkSourceOutside(x);
            }
        }
    }
    return "";
}

EGS_Vector EB_Application::walkPoint(int ir, EGS_Float f0, EGS_Float f1, EGS_Float f2) const {

    const vector<EGS_Float> *b = walk_bounds;
    if (walk_grid == WALK_XYZ) {
        const int ix = ir % walk_n[0], iy = (ir/walk_n[0]) % walk_n[1], iz = ir/(walk_n[0]*walk_n[1]);
        return EGS_Vector(b[0][ix] + (b[0][ix+1] - b[0][ix])*f0,
                          b[1][iy] + (b[1][iy+1] - b[1][iy])*f1,
                          b[2][iz] + (b[2][iz+1] - b[2][iz])*f2);
    }
    if (walk_grid == WALK_SPHERES) {
        const EGS_Float v0 = b[0][ir]*sqrt(b[0][ir]), v1 = b[0][ir+1]*sqrt(b[0][ir+1]);
        const EGS_Float r = cbrt(v0 + (v1 - v0)*f0), cost = 2*f1 - 1, sint = sqrt(1 - cost*cost);
        return EGS_Vector(r*sint*cos(2*M_PI*f2), r*sint*sin(2*M_PI*f2), r*cost);
    }
    const int iz = ir % walk_n[0], jr = ir/walk_n[0];
    const EGS_Float r = sqrt(b[1][jr] + (b[1][jr+1] - b[1][jr])*f0);
    return EGS_Vector(r*cos(2*M_PI*f1), r*sin(2*M_PI*f1), b[0][iz] + (b[0][iz+1] - b[0][iz])*f2);
}

bool EB_Application::inWalkCylinder(const EGS_Vector &x) const {
    return x.x*x.x + x.y*x.y < walk_src_r2 && x.z > walk_src_z0 && x.z < walk_src_z1;
}

string EB_Application::walkSourceOutside(const EGS_Vector &x) const {
    char text[256];
    snprintf(text, sizeof(text), "a part of the source geometries, at (%.4g, %.4g, %.4g) cm, is outside the\n"
             "shape of the source volume correction", x.x, x.y, x.z);
    return text;
}

/* The boundaries on the way of a photon in the walk. A path gives the distance
 * from the start to the next boundary, and the region behind it. */
namespace {

/* planes normal to an axis */
struct WalkPlanes {
    const EGS_Float *bounds;
    int n, i; ///< number of regions, current region
    EGS_Float x, uinv, t; ///< start, 1/(direction cosine), distance to the next plane
    int di, side;

    WalkPlanes(const vector<EGS_Float> &b, int nreg, int ireg, EGS_Float xstart, EGS_Float u):
        bounds(&b[0]), n(nreg), i(ireg), x(xstart), uinv(u != 0 ? 1/u : 0), t(veryFar),
        di(u > 0 ? 1 : -1), side(u > 0 ? 1 : 0) {
        if (u != 0) {
            next();
        }
    }
    void next() {
        t = (bounds[i+side] - x)*uinv;
    }
    bool leaves() const {
        return i + di < 0 || i + di >= n;
    }
    void cross() {
        i += di;
        next();
    }
};

/* cylinders around an axis, or spheres around a point. The square of the distance
 * to the axis or the point is a*t*t + 2*b*t + c */
struct WalkRadii {
    const EGS_Float *r2;
    int n, i;
    EGS_Float a, b, c, t;
    int di;
    bool inward;

    WalkRadii(const vector<EGS_Float> &bounds, int nreg, int ireg, EGS_Float a_, EGS_Float b_, EGS_Float c_):
        r2(&bounds[0]), n(nreg), i(ireg), a(a_), b(b_), c(c_), t(veryFar), di(1), inward(b_ < 0) {
        next();
    }
    // A photon that only grazes the inner surface, for less than 1E-9 cm, does
    // not enter it: if it did, the walk could end where it started.
    void next() {
        const EGS_Float min_chord = 1e-9;
        t = veryFar;
        di = 1;
        if (a <= 0) {
            return;
        }
        if (inward) {
            const EGS_Float q = c - r2[i], d = b*b - a*q;
            if (i > 0 && d > 0 && 2*sqrt(d) > min_chord*a) {
                di = -1;
                t = q/(sqrt(d) - b);
                return;
            }
            inward = false;
        }
        const EGS_Float q = r2[i+1] - c, d = sqrt(max((EGS_Float)0, b*b + a*q));
        t = b > 0 ? q/(b + d) : (d - b)/a;
    }
    bool leaves() const {
        return i + di >= n;
    }
    void cross() {
        i += di;
        next();
    }
};

struct WalkPathRZ {
    WalkPlanes z;
    WalkRadii r;
    bool plane; ///< the next boundary is a plane
    WalkPathRZ(const WalkPlanes &planes, const WalkRadii &radii): z(planes), r(radii), plane(z.t < r.t) {}
    EGS_Float distance() const {
        return plane ? z.t : r.t;
    }
    bool leaves() const {
        return plane ? z.leaves() : r.leaves();
    }
    void cross() {
        if (plane) {
            z.cross();
        }
        else {
            r.cross();
        }
        plane = z.t < r.t;
    }
    int region() const {
        return z.i + z.n*r.i;
    }
};

struct WalkPathXYZ {
    WalkPlanes p[3];
    int k; ///< direction of the next plane
    WalkPathXYZ(const WalkPlanes &x, const WalkPlanes &y, const WalkPlanes &z): p{x, y, z} {
        nearest();
    }
    void nearest() {
        k = p[0].t < p[1].t ? 0 : 1;
        if (p[2].t < p[k].t) {
            k = 2;
        }
    }
    EGS_Float distance() const {
        return p[k].t;
    }
    bool leaves() const {
        return p[k].leaves();
    }
    void cross() {
        p[k].cross();
        nearest();
    }
    int region() const {
        return p[0].i + p[0].n*(p[1].i + p[1].n*p[2].i);
    }
};

struct WalkPathSpheres {
    WalkRadii r;
    WalkPathSpheres(const WalkRadii &radii): r(radii) {}
    EGS_Float distance() const {
        return r.t;
    }
    bool leaves() const {
        return r.leaves();
    }
    void cross() {
        r.cross();
    }
    int region() const {
        return r.i;
    }
};

}

/* The free path of the photon is sampled as for normal steps, and the medium is
 * the same everywhere, so the photon goes straight to its next interaction. The
 * boundaries on the way are found from the equations of the line, and the
 * tracklength in each voxel is scored here instead of in ausgab. */
bool EB_Application::photonWalk() {

    walk_scored = false;
    if (!do_walk) {
        return false;
    }
    // these are set up after initPhotonWalk()
    if (a_objects_list.size() > 0) {
        egsFatal("\nThis simulation cannot use 'photon walk = yes': it has ausgab objects, which score step by step.\n"
                 "With 'photon walk = no', photons take a step for each voxel.\n");
    }

    const int np = the_stack->np-1;
    const int ireg = the_stack->ir[np]-2;
    if (ireg < 0 || ireg >= walk_nreg || the_stack->wt[np] <= 0 || the_useful->medium <= 0) {
        return false;
    }

    const EGS_Float x = the_stack->x[np], y = the_stack->y[np], z = the_stack->z[np];
    const EGS_Float u = the_stack->u[np], v = the_stack->v[np], w = the_stack->w[np];
    const EGS_Float a = u*u + v*v, b = x*u + y*v, c = x*x + y*y;
    const EGS_Float tend = the_epcont->ustep;

    // distance to the cylinder around the source: the walk ends before the
    // voxel in which the photon reaches it
    EGS_Float tsrc = veryFar;
    {
        EGS_Float t0 = 0, t1 = tend;
        bool hit = true;
        if (w != 0) {
            EGS_Float ta = (walk_src_z0 - z)/w, tb = (walk_src_z1 - z)/w;
            t0 = max(t0, min(ta, tb));
            t1 = min(t1, max(ta, tb));
        }
        else {
            hit = z >= walk_src_z0 && z <= walk_src_z1;
        }
        if (hit && t0 <= t1) {
            EGS_Float d = b*b - a*(c - walk_src_r2);
            if (a > 0 && d >= 0) {
                d = sqrt(d);
                t0 = max(t0, (-b - d)/a);
                t1 = min(t1, (-b + d)/a);
            }
            else {
                hit = c <= walk_src_r2;
            }
            if (hit && t0 <= t1) {
                tsrc = t0;
            }
        }
    }
    if (tsrc <= 0) {
        return false;
    }

    const int imed = the_useful->medium-1;
    EGS_Interpolator *interp = imed < (int)media_muen_by_index.size() ? media_muen_by_index[imed] : 0;
    // ausgab extrapolates the muen data or stops: leave it to a normal step
    if (interp && (the_epcont->gle > interp->getXmax() || the_epcont->gle < interp->getXmin() - 1E-6)) {
        return false;
    }
    const EGS_Float f = (interp ? interp->interpolateFast(the_epcont->gle) : 0)*the_stack->E[np]*the_stack->wt[np];

    const vector<EGS_Float> *bounds = walk_bounds;
    const int *n = walk_n;
    if (walk_grid == WALK_XYZ) {
        WalkPathXYZ path(WalkPlanes(bounds[0], n[0], ireg % n[0], x, u),
                         WalkPlanes(bounds[1], n[1], (ireg/n[0]) % n[1], y, v),
                         WalkPlanes(bounds[2], n[2], ireg/(n[0]*n[1]), z, w));
        return walkAlong(path, tend, tsrc, f);
    }
    if (walk_grid == WALK_SPHERES) {
        WalkPathSpheres path(WalkRadii(bounds[0], n[0], ireg, a + w*w, b + z*w, c + z*z));
        return walkAlong(path, tend, tsrc, f);
    }
    WalkPathRZ path(WalkPlanes(bounds[0], n[0], ireg % n[0], z, w),
                    WalkRadii(bounds[1], n[1], ireg/n[0], a, b, c));
    return walkAlong(path, tend, tsrc, f);
}

/* Takes the photon to its interaction at tend, or to the last boundary before a
 * voxel where it must take a normal step. tsrc is the distance to the cylinder
 * around the source, f the dose times the volume for a tracklength of 1 cm */
template <class Path>
bool EB_Application::walkAlong(Path &path, EGS_Float tend, EGS_Float tsrc, EGS_Float f) {

    const int np = the_stack->np-1;
    EB_Phantom *phant = phantom_geoms[0];
    EGS_Particle p;
    p.latch = the_stack->latch[np];

    EGS_Float t = 0;
    int nvox = 0;
    while (true) {
        const EGS_Float tnext = max(t, path.distance());
        const bool last = tnext >= tend;
        // leave these to a normal step, from the boundary where the photon is now
        if (min(tnext, tend) >= tsrc || (!last && path.leaves())) {
            if (!nvox) {
                return false;
            }
            the_epcont->ustep = t;
            break;
        }
        if (last && !nvox) {
            return false; // no boundary on the way
        }
        const int ir = path.region();
        const EGS_Float vol = phant->getScoringVolume(ir);
        if (vol > 0) {
            phant->scoreTlen(ir, f*((last ? tend : tnext) - t)/vol, &p);
        }
        nvox++;
        if (last) {
            break;
        }
        t = tnext;
        path.cross();
    }

    // nothing but the phantom may be on the way: see setupPhotonWalk()
    const EGS_Float ustep = the_epcont->ustep;
    const EGS_Vector end(the_stack->x[np] + the_stack->u[np]*ustep, the_stack->y[np] + the_stack->v[np]*ustep,
                         the_stack->z[np] + the_stack->w[np]*ustep);
    if (geometry->isWhere(end) >= walk_nreg) {
        egsFatal("\nThis simulation cannot use 'photon walk = yes': %s.\n"
                 "With 'photon walk = no', photons take a step for each voxel.\n", walkSourceOutside(end).c_str());
    }

    walk_count++;
    walk_voxels += nvox;
    walk_scored = true;
    const int inew = path.region();
    if (inew != the_stack->ir[np]-2) {
        the_epcont->irnew = inew + 2;
        the_useful->medium_new = the_useful->medium;
        enterNewRegion();
    }
    return true;
}

extern __extc__ void F77_OBJ_(eb_photon_howfar,EB_PHOTON_HOWFAR)() {
    EB_Application *app = static_cast<EB_Application *>(EGS_Application::activeApplication());
    if (!app->photonWalk()) {
        egsHowfar();
    }
}

int EB_Application::ausgab(int iarg) {

    bool is_photon = top_p.q == 0;
    bool is_before_transport = iarg == BeforeTransport;
    bool is_after_transport = iarg == AfterTransport;
    if (is_after_transport) {
        walk_scored = false;
    }

    if (is_after_transport && isStuck()) {
        the_stack->latch[the_stack->np - 1] = top_p.latch;
        return 1;
    }

    int global_ir = top_p.ir;
    int irnew = the_epcont->irnew-2;
    int irold = the_epcont->irold-2;

    bool in_phantom = ginfo.isPhantom(global_ir);
    bool in_source = ginfo.isSource(global_ir);

    /* extra scoring regions: the geometry name is not copied, because this
     * is done at every step */
    bool is_extra_scoring_reg = false;
    const string *local_geom_name = 0;
    int extra_reg_dose_index = -1;

    if (extra_scoring_reg.size() > 0 && global_ir >= 0){

        // local geom object info
        GeomRegT local = ginfo.globalToLocal(global_ir);
        int local_geom_ir = local.second;

        // check if the current geometry has extra scoring regions
        map<string, vector<int> >::iterator i = extra_scoring_reg.find(local.first->getName());
        if (i != extra_scoring_reg.end()){
            vector<int>::iterator it = find(i->second.begin(), i->second.end(), local_geom_ir);
            if (it != i->second.end()){
                is_extra_scoring_reg = true;
                local_geom_name = &i->first;
                extra_reg_dose_index = distance(i->second.begin(), it);
            }
        }
    }

    /* track number of steps */
    if (is_before_transport) {
        if (in_source) {
            steps_in_sources[top_p.q]++;
        } else if (in_phantom) {
            steps_in_phantoms[top_p.q]++;
        } else {
            steps_in_other[top_p.q]++;
        }
    }

    /* Fluorescent photon cutoff */
    bool discard_fluorescent = iarg == FluorescentEvent && top_p.E <= flu_cutoff;
    if (discard_fluorescent) {
        discardTopParticle();
        the_stack->latch[the_stack->np - 1] = top_p.latch;
        return 0;
    }

    /* track scattering with latch bits if required. The particle is flagged
     * just before it interacts: EGSnrc copies its latch to all the particles
     * that the interaction produces, fluorescent photons included, so each
     * interaction counts once. */
    if (score_scat && !in_source && isScatterCall(iarg)) {
        if (iarg == BeforeCompton) {
            compton_np = the_stack->np;
            compton_latch = top_p.latch;
            compton_E = top_p.E;
        }
        latch_control.addScatter(&top_p);
    }

    /* With `Bound Compton scattering = On`, EGSnrc can reject the event and
     * leave the photon as it was: it has not been scattered. */
    if (score_scat && !in_source && iarg == AfterCompton && is_photon &&
            the_stack->np == compton_np && top_p.E == compton_E) {
        top_p.latch = compton_latch;
    }

    bool next_is_source = ginfo.isSource(irnew);
    bool last_was_source = ginfo.isSource(irold);

    /* note a particle leaving source could be a particle that has re-entered a
     * source. escaping_source will only be true on first time leaving source*/
    bool leaving_source = is_before_transport && in_source && !next_is_source;
    bool escaping_source = leaving_source && !latch_control.hasEscaped(&top_p);

    /* same as leaving/escaping but for after transport rather than before*/
    bool left_source = is_after_transport && !in_source && last_was_source;
    bool escaped_source = left_source && !latch_control.hasEscaped(&top_p);

    bool escaping_geom = is_before_transport && irnew  < 0;
    bool escaped_geom = global_ir < 0;


    /* these notifications may be used by subscribers like spectrum
     * scoring objects, latch control etc */
    if (is_before_transport) {
        pevent_pub.notify(PARTICLE_TAKING_STEP, &top_p);
    }
    if (is_after_transport) {
        pevent_pub.notify(PARTICLE_TOOK_STEP, &top_p);
    }
    if (escaping_source) {
        pevent_pub.notify(PARTICLE_ESCAPING_SOURCE, &top_p);
    }
    if (escaped_source) {
        pevent_pub.notify(PARTICLE_ESCAPED_SOURCE, &top_p);
    }
    if (escaping_geom) {
        pevent_pub.notify(PARTICLE_ESCAPING_GEOM, &top_p);
    }
    if (escaped_geom) {
        pevent_pub.notify(PARTICLE_ESCAPED_GEOM, &top_p);
    }

    /* copy the top_p.latch bit to the stack before returning from ausgab.
     * Since top_p.latch gets reset every step */
    the_stack->latch[the_stack->np - 1] = top_p.latch;

    if (escaped_geom) {
        return 0;
    }

    /* move particles to new locations if single generator or recycling */
    if (escaped_source && is_after_transport) {

        EGS_Float wt = top_p.wt;

        if (run_mode == RM_SUPERPOSITION) {
            superpos_geom->setActiveByIndex(active_source);
        }

        if (recycle_opts) {
            addRecycledParticlesToStack(&top_p);
        } else if (single_generator && active_source > 0) {
            copyParticleToSourceLoc(&top_p, active_source, true, false, wt);
        }

        return 0;

    }

    /* handle bcse and splitting */
    doPhotonSplitting(iarg);


    /* And finally below here we handle dose scoring */
    bool in_vaccuum = the_useful->medium <= 0;
    bool score_tracklength = score_tlen && is_photon && is_before_transport && !walk_scored;
    bool score_interaction = score_edep && iarg <= ExtraEnergy;
    bool dose_scoring_not_needed = !is_extra_scoring_reg && (!in_phantom || in_vaccuum || !(score_tracklength || score_interaction));

    if (dose_scoring_not_needed) {
        return 0;
    }


    // which phantom/region are we in
    int phant_idx = ginfo.phantomFromRegion(global_ir);
    int phant_ir = ginfo.phantomRegFromRegion(global_ir);

    EB_Phantom *phant = phantom_geoms[phant_idx];

    // In a superposition run only the active source is present: the volume
    // of the region depends on which sources are in it.
    bool superposition = run_mode == RM_SUPERPOSITION;
    bool inactive_candidate = superposition && superpos_geom->hasInactiveGeom(global_ir - superpos_offset);


    if (score_tracklength) {

        int imed = the_useful->medium-1;
        EGS_Interpolator *interp = imed >= 0 && imed < (int)media_muen_by_index.size() ? media_muen_by_index[imed] : 0;
        EGS_Float muen_val = 0;
        if (interp) {
            const EGS_Float gle = the_epcont->gle;
            // the margin is for the rounding of the lowest energy of the data
            if (gle <= interp->getXmax() && gle >= interp->getXmin() - 1E-6) {
                muen_val = interp->interpolateFast(gle);
            } else {
                muen_val = muenOutsideData(interp, gle);
            }
        }
        EGS_Float tracklength_edep = the_epcont->tvstep*top_p.E*muen_val*top_p.wt;

        EGS_Float vol;

        if (in_phantom){
            if (superposition) {
                vol = phant->getSuperpositionVolume(phant_ir, active_source, inactive_candidate);
            } else {
                vol = phant->getScoringVolume(phant_ir);
            }

            if (vol > 0) {
                phant->scoreTlen(phant_ir, tracklength_edep / vol, &top_p);
            }
        }

        if (is_extra_scoring_reg){
            vol = extra_scoring_vols[*local_geom_name][extra_reg_dose_index];
            extra_scoring_doses[*local_geom_name]->score(extra_reg_dose_index, tracklength_edep / vol);
        }
    }

    if (score_interaction) {

        EGS_Float mass;

        EGS_Float edep = getEdep()*top_p.wt;

        if (in_phantom){

            if (superposition) {
                mass = phant->getSuperpositionMass(phant_ir, active_source, inactive_candidate);
            } else {
                mass = phant->getScoringMass(phant_ir);
            }

            if (mass > 0) {
                phant->scoreEdep(phant_ir, edep / mass);
            }
        }

        if (is_extra_scoring_reg){
            mass = extra_scoring_mass[*local_geom_name][extra_reg_dose_index];
            extra_scoring_doses[*local_geom_name]->score(extra_reg_dose_index, edep / mass);
        }
    }

    return 0;
}

void EB_Application::doPhotonSplitting(int iarg) {

    // A fat particle has the weight that its history was started with. Not
    // split are the fluorescent photons of recycled copies when the source
    // weights differ, since a copy has the weight of its own source, and those
    // of phase space particles with a weight other than 1. Their scores are
    // right, with a larger uncertainty.
    bool is_phat = false;
    if (iarg == FluorescentEvent) {
        const EGS_Float fat_wt = historyWeight();
        is_phat = fabs(top_p.wt - fat_wt) < EB_EPSILON*fat_wt;
    }

    if (do_bcse) {

        bool in_bcse_med = the_useful->medium - 1 == bcse_med_num;

        if (iarg == BeforeBrems) {
            the_egsvr->nbr_split = do_brem_split ? nbr_split : 1;
            if (!in_bcse_med) {
                /* standard UBS for brem photons OUTSIDE MED_BCSE */
                the_egsvr->nbr_split *= (int)bcse_factor;
            }
        } else if (iarg == AfterBrems) {
            if (in_bcse_med) {
                /* Just came back from a brem event in MED_BCSE, reduce photon weight
                and play Russian Roulette to whether or not reduce electron energy */
                for (int ip=the_stack->npold; ip < the_stack->np; ip++) {
                    the_stack->wt[ip] /= bcse_factor;
                }
                EGS_Float rnd = rndm->getUniform();
                if (rnd > 1./bcse_factor) {
                    the_stack->E[the_stack->npold-1] += top_p.E;
                }
            } else {
                /* Turn off UBS after splitting that one fat brem photons outside MED_BCSE */
                the_egsvr->nbr_split = 1;
            }

        } else if (iarg == FluorescentEvent && is_phat) {

            /* Uniformly splits fat relaxation photons that are descendents of either:
                1. eii in MED_BCSE (usually MED_BCSE is the target) or, 2.
                back-scattered fat electrons that escaped target and interacted
                elsewhere (eii and photo) This is done using UNIFORM_PHOTONS  */

            int nsplit = do_brem_split ? (int)(bcse_factor*nbr_split) : (int)(bcse_factor);
            the_stack->npold = the_stack->np;
            F77_OBJ_(egs_uniform_photons, EGS_UNIFORM_PHOTONS)(&nsplit, &top_p.E);

        }

    } else if (do_brem_split && iarg == FluorescentEvent && is_phat) {

        /* a fluorescent photon has just been put on the stack - split it */
        the_stack->npold = the_stack->np;
        F77_OBJ_(egs_uniform_photons, EGS_UNIFORM_PHOTONS)(&nbr_split, &top_p.E);
    }

}

void EB_Application::calcEffectiveHistories() {

    if (is_phsp_source) {
        effective_histories = source->getFluence();
    } else {
        effective_histories = last_case;
    }

    if (recycle_opts) {
        if (run_mode == RM_SUPERPOSITION) {
            // only recycle at 1 source location in superposition mode
            effective_histories *= recycle_opts->nrecycle;
        } else {
            effective_histories *= recycle_opts->nrecycle*nsources;
        }
    }
}

EGS_I64 EB_Application::independentHistories() const {

    if (!is_phsp_source) {
        return current_case;
    }
    // The original histories without a particle in the phase space count too:
    // their score is 0. If the file does not tell which particles belong
    // together, each particle is a history, and there can be more of them than
    // original histories.
    return max(current_case, (EGS_I64)(source->getFluence() + 0.5));
}


EB_JSONObject EB_Application::simulationMetadata() {

    EB_JSONObject simulation;
    simulation.add("input file", input_file);
    simulation.add("input file SHA-256", origin.input_sha256);
    simulation.add("resolved input SHA-256", origin.resolved_input_sha256);
    simulation.add("results written", currentTimeUTC());
    simulation.add("run mode", run_mode_name);
    simulation.add("source type", source->getObjectType());
    simulation.add("source description", source->getSourceDescription());
    simulation.add("source weights", source_weights);
    if (absolute_dose.requested) {
        simulation.add("absolute dose", absolute_dose.metadata());
    }
    simulation.add("histories", run->getNdone());
    simulation.add("independent histories", independentHistories());
    simulation.add("source fluence", source->getFluence());
    simulation.add("geometry errors", geometryErrors());
    simulation.add("stuck particles discarded", n_stuck);
    if (escoring) {
        simulation.add("energy started / MeV", escoring->totalEnergyInitialized(), EB_JSONObject::RESULT_DIGITS);
        simulation.add("energy escaping sources / MeV", escoring->energyEscapingSources(), EB_JSONObject::RESULT_DIGITS);
        simulation.add("energy escaping geometry / MeV", escoring->energyEscapingGeom(), EB_JSONObject::RESULT_DIGITS);
    }
    if (n_jobs_combined > 0) {
        simulation.add("parallel jobs combined", n_jobs_combined);
    } else if (i_parallel > 0) {
        simulation.add("parallel job", i_parallel);
    }

    EB_JSONObject result;
    result.add("simulation", simulation);
    result.add("transport parameters", transport_metadata);
    result.add("variance reduction", varianceReductionMetadata());
    EB_JSONObject volume_correction = volumeCorrectionMetadata();
    if (!volume_correction.empty()) {
        result.add("volume correction", volume_correction);
    }
    if (n_jobs_combined == 0) {
        // each of the combined jobs had other seeds, see the files of the jobs
        result.add("random number generator", rngMetadata(rndm));
    }
    result.add("performance", performanceMetadata());
    result.add("code", codeMetadata());
    if (n_egsdat_read > 0) {
        result.add("results read", resultsReadMetadata());
    }
    return result;
}

EB_JSONObject EB_Application::resultsReadMetadata() {

    bool known = true, code_known = origin.codeKnown(), same_input = true, same_code = true;
    vector<EB_JSONObject> origins;
    for (size_t i=0; i < origins_read.size(); i++) {
        const EB_Origin &o = origins_read[i];
        origins.push_back(o.metadata());
        if (!o.known()) {
            known = code_known = false;
            continue;
        }
        code_known = code_known && o.codeKnown();
        same_input = same_input && o.resolved_input_sha256 == origin.resolved_input_sha256;
        same_code = same_code && o.sameCode(origin);
    }

    // a difference is certain, even if something else is not known
    EB_JSONObject read;
    read.add("egsdat files", n_egsdat_read);
    if (known || !same_input) {
        read.add("same input as this run", same_input);
    } else {
        read.addUnknown("same input as this run");
    }
    if (code_known || !same_code) {
        read.add("same code as this run", same_code);
    } else {
        read.addUnknown("same code as this run");
    }
    read.add("origins", origins);

    if (!same_input) {
        egsWarning(
            "\nThe input of the results in the egsdat files differs from the input of this run,\n"
            "apart from the run control block. The settings in the log%s are\n"
            "those of this run.\n",
            metadata_writer.isEnabled() ? " and in the json files" : ""
        );
    }
    if (!same_code) {
        egsWarning(
            "\nThe results in the egsdat files are from another version of egs_brachy or EGSnrc_CLRP\n"
            "than this run.%s\n",
            metadata_writer.isEnabled() ? " 'results read' in the json files has the versions." : ""
        );
    }
    return read;
}

EB_JSONObject EB_Application::varianceReductionMetadata() {

    EB_JSONObject vr;
    vr.add("global range rejection", global_i_do_rr != 0);
    if (global_i_do_rr) {
        vr.add("global range rejection max energy / MeV", global_e_max_rr);
    }
    vr.add("source range rejection", source_i_do_rr != 0);
    if (source_i_do_rr) {
        vr.add("source range rejection max energy / MeV", source_e_max_rr);
    }
    vr.add("brem cross section enhancement", do_bcse);
    if (do_bcse) {
        vr.add("brem cross section enhancement medium", EGS_BaseGeometry::getMediumName(bcse_med_num));
        vr.add("brem cross section enhancement factor", bcse_factor);
    }
    vr.add("brem splitting", do_brem_split);
    if (do_brem_split) {
        vr.add("brem splitting number", nbr_split);
    }
    vr.add("russian roulette", the_egsvr->i_play_RR != 0);
    if (the_egsvr->i_play_RR) {
        vr.add("russian roulette survival probability", the_egsvr->prob_RR);
    }
    vr.add("photon walk", do_walk);
    vr.add("particle recycling", recycle_opts != 0);
    if (recycle_opts) {
        vr.add("times recycled", recycle_opts->nrecycle);
        vr.add("recycled particles rotated", recycle_opts->rotate);
        if (source_symmetric >= 0) {
            vr.add("source symmetric about its axis", source_symmetric == 1);
        }
    }
    return vr;
}

EB_JSONObject EB_Application::volumeCorrectionMetadata() {

    EB_JSONObject result;
    EB_JSONObject source_correction = source_vc_results.metadata();
    EB_JSONObject extra_correction = gen_vc_results.metadata();
    EB_JSONObject file_correction = file_vc_results.metadata();
    if (!source_correction.empty()) {
        result.add("source", source_correction);
    }
    if (!extra_correction.empty()) {
        result.add("extra", extra_correction);
    }
    if (!file_correction.empty()) {
        result.add("precomputed", file_correction);
    }
    return result;
}

EB_JSONObject EB_Application::performanceMetadata() {

    EGS_I64 in_sources = 0, in_phantoms = 0, in_other = 0;
    for (int i=-1; i < 2; i++) {
        in_sources += steps_in_sources[i];
        in_phantoms += steps_in_phantoms[i];
        in_other += steps_in_other[i];
    }
    const EGS_Float cpu_time = run->getCPUTime();

    EB_JSONObject performance;
    performance.add("CPU time / s", cpu_time, EB_JSONObject::RESULT_DIGITS);
    if (cpu_time > 0) {
        performance.add("histories per CPU second", run->getNdone()/cpu_time, EB_JSONObject::RESULT_DIGITS);
    }
    performance.add("particle steps", in_sources + in_phantoms + in_other);
    performance.add("particle steps in sources", in_sources);
    performance.add("particle steps in phantoms", in_phantoms);
    performance.add("particle steps in other objects", in_other);
    return performance;
}

void EB_Application::outputResults() {
    timing_blocks.addTimer("egs_brachy::outputResults");

    calcEffectiveHistories();

    string sep(80, '=');
    egsInformation(
        "\n\nResults for egs_brachy run\n%s\n",
        string(80, '-').c_str()
    );

    if (!unknown_inputs.empty()) {
        egsWarning("\nThe input file has %d unknown input(s), see 'Unknown inputs' above\n", (int)unknown_inputs.size());
    }

    egsInformation("\n\nHistory Information\n%s\n",sep.c_str());
    egsInformation("Last case            = %llu\n", last_case);
    egsInformation("current case         = %llu\n", current_case);
    egsInformation("run->getNcase()      = %llu\n", run->getNcase());
    egsInformation("source->getFluence() = %f\n", source->getFluence());
    if (recycle_opts) {
        egsInformation("Particles recycled  = %d\n", recycle_opts->nrecycle);
    }
    egsInformation("Independent histories = %llu (for the uncertainties)\n", independentHistories());
    egsInformation("Effective histories  = %.5G\n", effective_histories);
    if (absolute_dose.requested) {
        egsInformation("Doses are absolute doses in Gy: doses per effective history per source\n"
                       "multiplied by %.6G (see 'Absolute dose' above).\n", absolute_dose.factor);
    }
    egsInformation(
        "%s in Gy per effective history per source (number of sources = %d);\n"
        "an effective history is %s%s.\n"
        "Unlike other EGSnrc applications, doses are not divided by source->getFluence()\n"
        "except for phase space sources.\n",
        absolute_dose.requested ? "Before that factor, doses are" : "Doses are",
        nsources,
        is_phsp_source ? "an original history of the phase space file" : "a history started by the source",
        recycle_opts ? ", counted once per recycled particle" : ""
    );


    egsInformation("\n\nGeometry Errors\n%s\n", sep.c_str());
    egsInformation("Number of geometry errors (/max allowed) = %lld / %d%s\n", geometryErrors(), run->geomErrorMax,
                   n_jobs_combined > 0 ? " (total of all jobs / max of each job)" : "");
    egsInformation("Number of 'stuck' particles discarded    = %llu\n", n_stuck);

    if (n_above_muen > 0) {
        egsWarning("\n\nThe tracklength dose was scored with extrapolated muen data in %lld photon steps of this\n"
                   "job, for photons of up to %.4g MeV: the muen data end at %.4g MeV. Only the photons of positrons\n"
                   "that annihilate have more energy than the source. The closer the two energies, the better the\n"
                   "extrapolation. A muen file that reaches the higher one avoids it.\n",
                   n_above_muen, exp(max_gle_above_muen), exp(end_of_muen));
    }


    // tell scoring objects how many histories were actually run
    // (needed for parallel run normalization)
    EGS_I64 hist_norm = independentHistories();
    pevent_pub.notify(NEW_HISTORY, &hist_norm);

    if (!single_generator) {
        egsInformation(
            "Warning: Stats about energy escaping source may not be accurate when "
            "not using a single source generator\n"
        );
    }

    metadata_writer.setSimulation(simulationMetadata());

    // not if the phase spaces are combined later than the doses
    if (phsp && combine_phsp) {
        phsp->outputResults(metadata_writer);
    }

    if (escoring) {
        escoring->outputResults();
    }

    if (spectrum_scorers.size() > 0) {
        egsInformation("\nSpectrum scoring results\n%s\n",sep.c_str());
        string root = constructIOFileName("", true);
        vector<BaseSpectrumScorer *>::iterator it = spectrum_scorers.begin();
        for (; it != spectrum_scorers.end(); it++) {
            (*it)->setEffectiveHistories(effective_histories);
            (*it)->setNumberOfSources(nsources);
            (*it)->outputResults(root, metadata_writer);
        }
    }

    if (record_n_init > 0) {

        string fname = constructIOFileName("", true)+".pinit";
        ofstream out;
        out.open(fname.c_str());
        out << std::fixed << std::showpoint << std::setprecision(6);
        for (vector<EGS_Vector>::iterator it = p_init_locs.begin(); it != p_init_locs.end(); ++it) {
            out << (*it).x << "\t" << (*it).y << "\t" << (*it).z << "\n";
        }
        out.close();
        egsInformation("\nInitial Particle Positions\n%s\n",sep.c_str());
        egsInformation("%d Initial particle positions written to .pinit file\n", p_init_locs.size());

        EB_JSONObject positions;
        positions.add("content", "x, y and z in cm of the first particles started, in the simulation geometry");
        positions.add("positions", (int)p_init_locs.size());
        metadata_writer.write(".pinit", "initial particle positions", positions);
    }

    timing_blocks.addTimer("egs_brachy::outputPhantomResults");
    for (vector<EB_Phantom *>::iterator p = phantom_geoms.begin(); p != phantom_geoms.end(); p++) {
        (*p)->setEffectiveHistories(effective_histories);
        (*p)->setMetadataWriter(&metadata_writer);
        bool output_vc = find(output_volcor_phantoms.begin(), output_volcor_phantoms.end(),
                              (*p)->geometry->getName()) != output_volcor_phantoms.end();
        string dd_format = output_3ddose_files ? output_dose_format : "";
        string vc_format = output_vc ? output_volcor_format : "";
        string ep_format = output_egsphant ? output_egsphant_format : "";
        string vi_format = output_voxinfo ? output_voxinfo_format : "";
        (*p)->outputResults(20, dd_format, ep_format, vi_format, vc_format);
    }

    timing_blocks.stopTimer();

    if (do_walk) {
        egsInformation("\nPhoton walks (in this job): %lld, voxels: %lld\n", (long long)walk_count, (long long)walk_voxels);
    }
    egsInformation("\nStep Counts\n%s\n", sep.c_str());
    EGS_Float total_steps = 0;

    for (int i=-1; i < 2; i++) {
        total_steps += steps_in_sources[i];
        total_steps += steps_in_phantoms[i];
        total_steps += steps_in_other[i];
    }

    egsInformation("Total particle steps               : %20llu\n", (EGS_I64)total_steps);
    for (int i=-1; i < 2; i++) {
        if (steps_in_sources[i]  > 0) {
            egsInformation("q=%2d Steps taken in sources        : %20llu (%.2f%%)\n", i, steps_in_sources[i],
                           100*steps_in_sources[i]/total_steps);
        }
        if (steps_in_phantoms[i]  > 0) {
            egsInformation("q=%2d Steps taken in phantoms       : %20llu (%.2f%%)\n", i, steps_in_phantoms[i],
                           100*steps_in_phantoms[i]/total_steps);
        }
        if (steps_in_other[i]  > 0) {
            egsInformation("q=%2d Steps taken in other objects  : %20llu (%.2f%%)\n", i, steps_in_other[i],
                           100*steps_in_other[i]/total_steps);
        }
    }

    timing_blocks.stopTimer();
    timing_blocks.outputInfo();


}


void EB_Application::getCurrentResult(double &sum, double &sum2, double &norm, double &count) {

    EGS_I64 histories = independentHistories();
    count = histories;
    calcEffectiveHistories();
    gcr_phantom->setEffectiveHistories(effective_histories);
    gcr_phantom->getCurrentScore(gcr_phantom_reg, sum, sum2);
    norm=gcr_phantom->getTlenNorm(histories);

}

int EB_Application::runSimulation() {
    timing_blocks.addTimer("egs_brachy::runSimulation");
    int result = EGS_Application::runSimulation();

    // Complete the phase space file of this run now, with the histories of
    // this run: when the results of parallel jobs are combined later, the
    // counters hold the histories of all the jobs.
    // (result is 0 only if a simulation was run, not when results were only
    // analyzed or combined, or the simulation failed to start: the file,
    // which may be the phase space of an earlier run, is then left alone.)
    if (result == 0 && phsp && phsp->needsFinish()) {
        // number of histories simulated in this run (a restarted run starts
        // from the histories of the runs before it): for a phase space
        // source, the original histories of the part of its file that was
        // read in this run
        EGS_Float n_hist = (is_phsp_source ? source->getFluence() : (EGS_Float)current_case) - phsp_hist_start;
        phsp->finish(phsp_hist_start_set ? (EGS_I64)(n_hist + 0.5) : 0);
    }

    timing_blocks.stopTimer();
    return result;
}

/* \brief initialize a particle from source and then transform to next source */
int EB_Application::simulateSingleShower() {

    last_case = current_case;

    if (phsp && !phsp_hist_start_set) {
        // histories done before the first shower of this run
        phsp_hist_start = is_phsp_source ? source->getFluence() : (EGS_Float)current_case;
        phsp_hist_start_set = true;
    }

    current_case = source->getNextParticle(rndm, p.q, p.latch, p.E, p.wt, p.x, p.u);

    if (phsp) {
        phsp->setHistory(current_case);
    }

    int initial_source;
    if ((is_phsp_source && !recycle_opts) || !single_generator) {
        initial_source = active_source;
    } else {
        initial_source = 0;
    }

    p.wt *= historyWeight();

    if (run_mode == RM_SUPERPOSITION) {
        superpos_geom->setActiveByIndex(initial_source);
    }

    // transform particle to position of next source
    source_transforms[initial_source]->transform(p.x);
    source_transforms[initial_source]->rotate(p.u);

    p.ir = geometry->isWhere(p.x);

    if (p.ir < 0) {
        egsWarning("EB_Application::simulateSingleShower() - particle initiated at (x, y, z) = (%.2g, %.2g, %.2g)\n", p.x.x, p.x.y, p.x.z);
        egsFatal("EB_Application::simulateSingleShower() - Particle initiated outside "
                 "the geometry! Please check your source locations.\n");
    }

    if (is_phsp_source) {
        // we assume phase space particles are outside the source

        // The source gives the kinetic energy. Subscribers to this message
        // and the particle stack, which the recycled copies are put on,
        // expect the total energy of a charged particle.
        const EGS_Float kinetic_energy = p.E;
        if (p.q != 0) {
            p.E += getRM();
        }
        pevent_pub.notify(PARTICLE_ESCAPED_SOURCE, &p);

        // set up stack with particles if recyling and phsp source
        if (recycle_opts) {
            // The particle from the file is at the first source location.
            // Its copies go to the active source: that source must be the
            // one present while they are placed and transported.
            if (run_mode == RM_SUPERPOSITION) {
                superpos_geom->setActiveByIndex(active_source);
            }
            addRecycledParticlesToStack(&p, true);
        }
        p.E = kinetic_energy;
    } else if (!ginfo.isSource(p.ir)) {

        GeomRegT r = ginfo.globalToLocal(p.ir);

        printParticleWithSpherical(p);
        egsFatal(
            "Particle started in region %d (%s reg %d) which is outside a source geometry. Please check your geometry\n",
            p.ir,
            r.first->getName().c_str(),
            r.second
        );

    }

    if (record_n_init > 0 && (int)p_init_locs.size() < record_n_init) {
        p_init_locs.push_back(p.x);
    }

    cur_R = p.x.length2();
    last_R = cur_R;
    steps_at_same_loc = 0;

    int err = startNewShower();
    if (err) {
        return err;
    }

    // shower() just resets the stack before calling egsShower() but when using
    // a phsp source with recycling, we've already set up stack so go straight
    // to egsShower() in that case;
    if (is_phsp_source && recycle_opts) {
        err = 0;
        egsShower();
    } else {
        err = shower();
    }

    active_source++;
    if (active_source == nsources) {
        active_source =0;
    }

    return err || finishShower();
}


int EB_Application::startNewShower() {


    // notify subscribers a valid particle has been initialized
    pevent_pub.notify(PARTICLE_INITIALIZED, &p);

    //  sets current case in ausgab objects
    int err = EGS_Application::startNewShower();

    if (err) {
        return err;
    }

    // now set current case in all phantom objects
    if (current_case != last_case) {

        pevent_pub.notify(NEW_HISTORY, &current_case);

        last_case = current_case;
    }

    return 0;
}


/* start of stop/restart functionality  ****************************************/
int EB_Application::egsApplicationOutputData(ostream *out) {
    /* adapted from egs_application.cpp::outputData */
    if (!run->storeState(*out)) {
        return 2;
    }
    if (!egsStoreI64(*out,current_case)) {
        return 3;
    }
    (*out) << "\n";
    if (!rndm->storeState(*out)) {
        return 4;
    }
    if (!source->storeState(*out)) {
        return 5;
    }
    for (size_t j=0; j<a_objects_list.size(); ++j) {
        if (!a_objects_list[j]->storeState(*out)) {
            return 6;
        }
    }

    return 0;
}

int EB_Application::egsAdvApplicationOutputData(ostream *out) {
    /* adapted from egs_advanced_application.cpp::outputData */
    EGS_I32 np, ip;
    egsGetRNGPointers(&np,&ip);
    if (np < 1) {
        return 11;
    }
    if (np > 10000000) {
        egsWarning("EGS_AdvancedApplication::outputData(): egsGetRNGPointers"
                   " returns a huge number? (%d)\n",np);
        return 12;
    }
    EGS_Float *array = new EGS_Float [np];
    egsGetRNGArray(array);
    (*out) << "  " << np << "  " << ip << "\n";
    for (int j=0; j<np; j++) {
        (*out) << array[j] << " ";
    }
    (*out) << "\n";
    double ch_steps, all_steps;
    egsGetSteps(&ch_steps,&all_steps);
    (*out) << ch_steps << "  " << all_steps << "\n";
    delete [] array;
    return out->good() ? 0 : 13;

}

int EB_Application::egsBrachyOutputData(ostream *out) {

    int err;

    (*out) << std::setprecision(9);

    for (int i=-1; i < 2; i++) {
        (*out) << steps_in_sources[i] << " ";
        (*out) << steps_in_phantoms[i] << " ";
        (*out) << steps_in_other[i] << "\n";
    }

    if (escoring) {
        err= escoring->outputData(out);
        if (err) {
            return err;
        }
    }

    vector<BaseSpectrumScorer *>::iterator spec_it = spectrum_scorers.begin();
    for (; spec_it != spectrum_scorers.end(); ++spec_it) {
        err = (*spec_it)->outputData(out);
        if (err) {
            return err;
        }
    }

    vector<EB_Phantom *>::iterator phant_it = phantom_geoms.begin();
    for (; phant_it != phantom_geoms.end(); phant_it++) {
        err = (*phant_it)->outputData(out);
        if (err) {
            return err;
        }
    }

    // last, so that egsdat files of older versions, which do not have these,
    // can still be read
    (*out) << "\n" << geometryErrors() << " " << n_stuck << "\n";
    writeOrigins(*out);

    return 0;

}

int EB_Application::outputDataHelper(ostream *out) {

    int err = egsApplicationOutputData(out);
    if (err) {
        return err;
    }
    err = egsAdvApplicationOutputData(out);
    if (err) {
        return err;
    }

    return egsBrachyOutputData(out);
}

int EB_Application::outputData() {

    timing_blocks.addTimer("egs_brachy::outputData");

    string extension(".egsdat");
    extension += (output_egsdat_format == "gzip" ? ".gz" : "");
    const string file = constructIOFileName(extension.c_str(), true);

    // The file of the previous batch, or of an earlier run that is resumed, can
    // be the only one with these results. It is replaced once the new file is
    // complete and closed, so that a run can be stopped at any time.
    const string new_file = file + ".new";

    int err;
    bool written;
    if (output_egsdat_format == "gzip") {
        ogzstream out(new_file.c_str());
        err = out.good() ? outputDataHelper(&out) : 1;
        out.close();
        written = out.good();
    } else {
        ofstream out(new_file.c_str());
        err = out.good() ? outputDataHelper(&out) : 1;
        out.close();
        written = out.good();
    }
    if (!err && !written) {
        err = 1;
    }

    if (!err) {
#ifdef _WIN32
        remove(file.c_str()); // rename does not replace a file on Windows
#endif
        err = rename(new_file.c_str(), file.c_str()) == 0 ? 0 : 1;
    } else {
        remove(new_file.c_str());
    }
    if (err) {
        egsWarning("\nEB_Application::outputData: failed to write %s\n"
                   "If this file exists, it has the results of an earlier batch or run.\n", file.c_str());
    }

    timing_blocks.stopTimer();
    return err;
}

int EB_Application::egsApplicationReadData(istream *in) {
    /* adapted from egs_application.cpp::readData */
    if (!run->setState(*in)) {
        return 2;
    }
    if (!egsGetI64(*in,current_case)) {
        return 3;
    }
    last_case = current_case;
    if (!rndm->setState(*in)) {
        return 4;
    }
    if (!source->setState(*in)) {
        return 5;
    }
    for (int j=0; j<a_objects_list.size(); ++j) {
        if (!a_objects_list[j]->setState(*in)) {
            return 6;
        }
    }
    return 0;
}

int EB_Application::egsAdvApplicationReadData(istream *in) {
    /* adapted from egs_advanced_application.cpp::readData */
    int np, ip;
    (*in) >> np >> ip;
    if (np < 1) {
        return 11;
    }
    if (np > 10000000) {
        egsWarning("EB_Application::egsAdvApplicationReadData(): got huge size "
                   "for the mortran random array? (%d)\n",np);
        return 12;
    }
    EGS_Float *array = new EGS_Float [np];
    for (int j=0; j<np; j++) {
        (*in) >> array[j];
    }
    if (!in->good()) {
        return 13;
    }
    egsSetRNGState(&ip,array);
    delete [] array;
    double ch_steps, all_steps;
    (*in) >> ch_steps >> all_steps;
    egsSetSteps(&ch_steps,&all_steps);
    return in->good() ? 0 : 13;

}

int EB_Application::egsBrachyReadData(istream *in) {
    int err;

    for (int i=-1; i < 2; i++) {
        (*in) >> steps_in_sources[i];
        (*in) >> steps_in_phantoms[i];
        (*in) >> steps_in_other[i];
    }

    if (escoring) {
        err= escoring->readData(in);
        if (err) {
            return err;
        }
    }

    vector<BaseSpectrumScorer *>::iterator spec_it = spectrum_scorers.begin();
    for (; spec_it != spectrum_scorers.end(); ++spec_it) {
        err = (*spec_it)->readData(in);
        if (err) {
            return err;
        }
    }

    vector<EB_Phantom *>::iterator phant_it = phantom_geoms.begin();
    for (; phant_it != phantom_geoms.end(); phant_it++) {
        err = (*phant_it)->readData(in);
        if (err) {
            return err;
        }
    }

    n_geom_errors_read = 0;
    n_stuck = 0;
    addErrorCounts(*in);

    n_egsdat_read = 0;
    origins_read.clear();
    addOrigins(*in);

    return 0;

}

int EB_Application::readDataHelper(istream *in) {

    int err = egsApplicationReadData(in);
    if (err) {
        return err;
    }
    err = egsAdvApplicationReadData(in);
    if (err) {
        return err;
    }

    return egsBrachyReadData(in);
}

/* start of stop/restart functionality  ****************************************/
int EB_Application::readData() {

    timing_blocks.addTimer("egs_brachy::readData");

    bool use_gz = output_egsdat_format == "gzip";
    string extension(".egsdat");
    extension += (use_gz ? ".gz" : "");
    string ifile = constructIOFileName(extension.c_str(), false);

    int err;
    if (use_gz) {
        if (gz_data_in) {
            delete gz_data_in;
        }
        gz_data_in = new igzstream(ifile.c_str());

        if (!(*gz_data_in)) {
            egsWarning("EGS_Application::readData: failed to open %s for reading\n", ifile.c_str());
            timing_blocks.stopTimer();
            return 1;
        }
        err = readDataHelper(gz_data_in);
        delete gz_data_in; // closes the file: it can be moved after this
        gz_data_in = 0;
    } else {

        if (data_in) {
            delete data_in;
        }
        data_in = new ifstream(ifile.c_str());
        if (!(*data_in)) {
            egsWarning("EGS_Application::readData: failed to open %s for reading\n",ifile.c_str());
            timing_blocks.stopTimer();
            return 1;
        }
        err = readDataHelper(data_in);
        delete data_in; // closes the file: it can be moved after this
        data_in = 0;
    }

    timing_blocks.stopTimer();
    return err;

}


// Highest job number looked for when combining, as in egs_application.cpp when
// the number of jobs is not known
static const int MAX_JOB_NUMBER = 8192;

// Print a message and a list of increasing job numbers, with consecutive ones
// as ranges: "2, 5-9". The list is printed line by line because egsWarning has
// a buffer of limited size.
static void warnAboutJobs(const string &message, const vector<int> &jobs) {
    egsWarning("%s\n", message.c_str());
    string line;
    for (size_t i=0; i < jobs.size(); ++i) {
        size_t last = i;
        while (last+1 < jobs.size() && jobs[last+1] == jobs[last]+1) {
            ++last;
        }
        string range = to_string(jobs[i]);
        if (last > i) {
            range += "-" + to_string(jobs[last]);
        }
        if (line.size() + range.size() > 70) {
            egsWarning("\t%s\n", line.c_str());
            line.clear();
        }
        line += (line.empty() ? "" : " ") + range + (last+1 < jobs.size() ? "," : "");
        i = last;
    }
    egsWarning("\t%s\n", line.c_str());
}

int EB_Application::combineResults() {
    /* Adapted from egs_application.cpp::combineResults */
    egsInformation(
        "\n                     Summing the following .egsdat files:\n"
        "=======================================================================\n");
    char buf[512];
    resetCounter();
    EGS_Float last_cpu = 0;
    EGS_I64 last_ncase = 0;
    int ndat = 0;
    bool ok = true;
    vector<int> jobs_added;
    vector<int> jobs_missing;
    vector<int> jobs_outside;
    n_jobs_combined = 0;

    // The jobs of the run are only known if their number is given on the
    // command line (-P). The files of other jobs are added all the same: they
    // can be jobs that were run later to add histories.
    bool range_known = n_parallel > 0;
    int last_parallel = first_parallel + n_parallel - 1;
    int last_found = 0;
    int last_job = range_known ? max(MAX_JOB_NUMBER, last_parallel) : MAX_JOB_NUMBER;

    for (int j=1; j <= last_job; j++) {

        bool in_range = !range_known || (j >= first_parallel && j <= last_parallel);

        bool use_gz = output_egsdat_format == "gzip";
        string name("%s_w%d.egsdat");
        name += (use_gz ? ".gz" : "");

        sprintf(buf, name.c_str(), output_file.c_str(), j);
        string dfile = egsJoinPath(output_dir,buf);
        istream *data;
        ifstream in;
        igzstream gzin;
        bool opened = false;
        if (use_gz) {
            gzin.open(dfile.c_str());
            opened = gzin.rdbuf()->is_open();
            data = &gzin;
        } else {
            in.open(dfile.c_str());
            opened = in.is_open();
            data = &in;
        }

        if (opened) {
            int err = addState(*data);
            ++ndat;
            last_found = j;
            if (!in_range) {
                jobs_outside.push_back(j);
            }
            if (!err) {
                EGS_I64 ncase = run->getNdone();
                EGS_Float cpu = run->getCPUTime();
                egsInformation("%2d %-30s ncase=%-14lld cpu=%-11.2f\n",
                               ndat,buf,ncase-last_ncase,cpu-last_cpu);
                last_ncase = ncase;
                last_cpu = cpu;
                jobs_added.push_back(j);
                n_jobs_combined++;
            } else {
                ok = false;
                egsWarning("%2d %-30s error %d\n",ndat,buf,err);
            }
        } else if (in_range) {
            jobs_missing.push_back(j);
        }
    }

    // Without the number of jobs, those after the last file may not exist
    while (!range_known && jobs_missing.size() > 0 && jobs_missing.back() > last_found) {
        jobs_missing.pop_back();
    }
    string files = egsJoinPath(output_dir, output_file + "_w*.egsdat") + (output_egsdat_format == "gzip" ? ".gz" : "");
    if (ndat == 0) {
        egsWarning("No egsdat file to combine could be opened:\n\t%s\n", files.c_str());
    } else {
        if (jobs_missing.size() > 0) {
            warnAboutJobs("The combined results do not include these jobs, whose egsdat file could not be opened (" + files + "):", jobs_missing);
        }
        if (jobs_outside.size() > 0) {
            warnAboutJobs("The combined results include these jobs, which are outside the range of this run (" +
                          to_string(first_parallel) + "-" + to_string(last_parallel) + "):", jobs_outside);
        }
    }
    if (ndat > 0) {
        egsInformation(
            "=======================================================================\n");
        egsInformation("%40s%-14lld cpu=%-11.2f\n\n","Total ncase=",last_ncase,
                       last_cpu);
    }

    // Combine the phase space files of the jobs whose results were added.
    // This is only done for the final results: by the last job of a parallel
    // run, or when combining the results of a finished run (no job index).
    // A watcher job does it again when all the jobs have finished.
    if (phsp && (final_job || i_parallel == 0)) {
        if (ok && !combine_phsp) {
            egsInformation("The phase space files are combined when all the jobs have finished, or at the last check\n\n");
        } else if (ok) {
            phsp->combine(jobs_added);
        } else {
            egsWarning("The phase space files of the jobs were not combined because of the errors above\n");
        }
    }

    if (ndat > 0) {
        return ok ? 0 : -1;
    } else {
        return 1;
    }
}

void EB_Application::resetCounter() {
    // Reset everything in the base class
    EGS_AdvancedApplication::resetCounter();
    // Reset our own data to zero.
    n_geom_errors_read = 0;
    n_stuck = 0;
    n_egsdat_read = 0;
    origins_read.clear();
    if (run) {
        run->geomErrorCount = 0;
    }

    for (int i=-1; i < 2; i++) {
        steps_in_sources[i] = 0;
        steps_in_phantoms[i] = 0;
        steps_in_other[i] = 0;
    }

    if (escoring) {
        escoring->resetCounter();
    }

    vector<BaseSpectrumScorer *>::iterator spec_it = spectrum_scorers.begin();
    for (; spec_it != spectrum_scorers.end(); ++spec_it) {
        (*spec_it)->resetCounter();
    }

    vector<EB_Phantom *>::iterator phant_it = phantom_geoms.begin();
    for (; phant_it != phantom_geoms.end(); phant_it++) {
        (*phant_it)->resetCounter();
    }

}

void EB_Application::addErrorCounts(istream &data) {
    EGS_I64 geom_errors, stuck;
    if (data >> geom_errors >> stuck) {
        n_geom_errors_read += geom_errors;
        n_stuck += stuck;
    } else {
        egsWarning(
            "The egsdat file has no numbers of geometry errors and stuck particles: it was\n"
            "written by an older version of egs_brachy. They are not in the totals.\n"
        );
    }
}

void EB_Application::writeOrigins(ostream &data) const {

    // the results of a restarted run also come from the earlier runs
    vector<EB_Origin> origins = origins_read;
    if (std::find(origins.begin(), origins.end(), origin) == origins.end()) {
        origins.push_back(origin);
    }
    data << origins.size() << "\n";
    for (size_t i=0; i < origins.size(); i++) {
        origins[i].write(data);
    }
}

void EB_Application::addOrigins(istream &data) {

    n_egsdat_read++;

    // a file of an older version has none: it adds one that is not known
    vector<EB_Origin> origins;
    int n = 0;
    string rest_of_line;
    if (data >> n) {
        getline(data, rest_of_line);
    }
    EB_Origin o;
    for (int i=0; i < n && o.read(data); i++) {
        origins.push_back(o);
    }
    if (origins.empty()) {
        origins.push_back(EB_Origin());
    }
    for (size_t i=0; i < origins.size(); i++) {
        if (std::find(origins_read.begin(), origins_read.end(), origins[i]) == origins_read.end()) {
            origins_read.push_back(origins[i]);
        }
    }
}

int EB_Application::addState(istream &data) {
    // Call first the base class addState() function to read and add
    // all data related to source, RNG, CPU time, etc.
    int err = EGS_AdvancedApplication::addState(data);
    if (err) {
        return err;
    }

    for (int i=-1; i < 2; i++) {
        EGS_I64 steps_in_sources_tmp;
        EGS_I64 steps_in_phantoms_tmp;
        EGS_I64 steps_in_other_tmp;

        data >> steps_in_sources_tmp;
        data >> steps_in_phantoms_tmp;
        data >> steps_in_other_tmp;

        steps_in_sources[i] += steps_in_sources_tmp;
        steps_in_phantoms[i] += steps_in_phantoms_tmp;
        steps_in_other[i] += steps_in_other_tmp;
    }

    if (escoring) {
        err = escoring->addState(data);
        if (err) {
            return err;
        }
    }

    vector<BaseSpectrumScorer *>::iterator spec_it = spectrum_scorers.begin();
    for (; spec_it != spectrum_scorers.end(); ++spec_it) {
        err = (*spec_it)->addState(data);
        if (err) {
            return err;
        }
    }

    vector<EB_Phantom *>::iterator phant_it = phantom_geoms.begin();
    for (; phant_it != phantom_geoms.end(); phant_it++) {
        err = (*phant_it)->addState(data);
        if (err) {
            return err;
        }
    }

    addErrorCounts(data);
    addOrigins(data);

    return 0;

}
/* end of stop/restart functionality  ****************************************/

int EB_Application::howManyJobsDone() {

    char buf[512];
    int  n_of_egsdat = 0;

    bool use_gz = output_egsdat_format == "gzip";
    string name("%s_w%d.egsdat");
    name += (use_gz ? ".gz" : "");

    for (int i = first_parallel; i < first_parallel + n_parallel; i++) {
        sprintf(buf,name.c_str(),final_output_file.c_str(),i);
        string dfile = egsJoinPath(output_dir,buf);
        if (fileExists(dfile)) {
            n_of_egsdat++;
        }
    }

    return n_of_egsdat;
}

EB_UniformRunControl::EB_UniformRunControl(EB_Application *a, string egsdat_format) :
    EGS_RunControl(a), app(a), output_egsdat_format(egsdat_format), milliseconds(1000), check_intervals(5),
    njob(0), npar(app->getNparallel()), ipar(app->getIparallel()), ifirst(app->getFirstParallel()),
    check_egsdat(true), watcher_job(false) {

    rco_type = uniform;

    if (input) {

        /*Change waiting time to check for parallel run completion*/
        int dummy;
        int err = input->getInput("interval wait time", dummy);
        if (!err) {
            milliseconds = dummy;
        }

        /*Change how many times to check for parallel run completion*/
        err = input->getInput("number of intervals", dummy);
        if (!err) {
            check_intervals = dummy;
        }

        /* Define watcher jobs to check for parallel run completion*/
        vector<int> w_jobs;
        err = input->getInput("watcher jobs", w_jobs);
        if (!err) {
            for (int i = 0; i < w_jobs.size(); i++) {
                if (ipar == w_jobs[i]) {
                    watcher_job = true;
                    break;
                }
            }
        }
        else { // use defaults
            /* last job is watcher job */
            if (ipar == ifirst + npar - 1) {
                watcher_job = true;
            }
            else {
                watcher_job = false;
            }
        }

        /* Request checking parallel run completion */
        vector<string> check_options;
        check_options.push_back("yes");
        check_options.push_back("no");
        int ichk = input->getInput("check jobs completed",check_options,0);
        if (ichk != 0) {
            check_egsdat = false;    // true by default
        }

    }
    else { // use defaults if no RCO input found
        /* last job is watcher job */
        if (ipar == ifirst + npar - 1) {
            watcher_job = true;
        }
    }
}

int EB_UniformRunControl::startSimulation() {

    // The watcher jobs count the egsdat files in the output directory to know
    // how many jobs have finished: the file of an earlier run of this job must
    // not be there during the simulation.
    const bool counted = check_egsdat && npar > 0 && ipar > 0;
    string extension(".egsdat");
    extension += (output_egsdat_format == "gzip" ? ".gz" : "");
    const string dat_file = app->constructIOFileName(extension.c_str(), false);

    // a new simulation does not need the earlier results
    if (counted && resume == 0 && remove(dat_file.c_str()) == 0) {
        egsWarning("EB_UniformRunControl: %s deleted\n", dat_file.c_str());
    }

    int err = EGS_RunControl::startSimulation();

    // The simulation continues from the results in the file, which have been
    // read. Move the file to the working directory, where this run writes its
    // own: it is replaced at the end of each batch, and is still there if the
    // run is stopped. It is left in place if the results are only
    // analyzed or combined (err > 0), or could not be read (err < 0).
    if (counted && resume != 0 && err == 0) {
        const string run_file = app->constructIOFileName(extension.c_str(), true);
        if (run_file == dat_file) {
            return err;
        }
        if (rename(dat_file.c_str(), run_file.c_str()) == 0) {
            egsInformation("The earlier results were moved to %s\n"
                           "until this job ends.\n\n", run_file.c_str());
        } else {
            egsWarning("\nEB_UniformRunControl: failed to move %s to\n%s\n"
                       "A watcher job can count this job as finished before it ends.\n\n",
                       dat_file.c_str(), run_file.c_str());
        }
    }

    return err;
}

void EB_UniformRunControl::describeRCO() {

    EGS_RunControl::describeRCO();

    if (watcher_job) {
        if (check_egsdat) {
            egsInformation(
                "   Watcher job: remains running after completion checking\n"
                "                for other jobs finishing every %d s for %d s!\n",
                milliseconds/1000, check_intervals*milliseconds/1000);
        }
        else {
            egsInformation(
                "   Option to check for finishing jobs is OFF!\n\n");
        }
    }

}

void rco_sleep(const int &mscnds) {
#ifdef WIN32
    Sleep(mscnds);
#else
    usleep(mscnds * 1000);
#endif
}

int EB_UniformRunControl::finishSimulation() {
    int err = EGS_RunControl::finishSimulation();
    if (err < 0) {
        return err;
    }
    /*I am not a watcher job, do not combine results yet!*/
    if (!watcher_job) {
        return 0;
    }

    // A watcher job waits here twice, unless all the jobs finish during the
    // first wait: before its own results are written, and after the results of
    // all the jobs finished by then, including its own, were combined.
    // Combining results replaces those in memory, so during the first wait the
    // finished jobs are only counted. During the second one the results are
    // combined and written at the first check, and again each time that more
    // jobs have finished. The whole phase space file is copied each time that
    // files are added to it, which can take minutes: this is only done when all
    // the jobs have finished, or at the last check.
    bool combined = app->isFinalJob();
    int njobs_expected = combined ? npar : npar - 1;
    int njobs_done = 0;
    bool failed = false;
    bool phsp_left = false;

    /* Check and wait for all jobs to finish */
    for (int interval = 0; interval < check_intervals; interval++) {
        rco_sleep(milliseconds);
        if (!check_egsdat) {
            continue;
        }
        int njobs = app->howManyJobsDone();
        bool last_check = njobs >= njobs_expected || interval == check_intervals - 1;
        if (failed || njobs > njobs_done || (last_check && phsp_left)) {
            if (combined) {
                egsInformation("=> Combining %d jobs ...\n",njobs);
                app->setCombinePhaseSpaces(last_check);
                failed = app->combinePartialResults() != 0;
                phsp_left = app->scoresPhaseSpace() && !last_check;
            } else {
                egsInformation("=> %d of the %d other jobs finished\n",njobs,njobs_expected);
            }
        }
        // a file that cannot be read may not be complete yet: try again at the
        // next check
        if (failed) {
            continue;
        }
        njobs_done = njobs;
        if (njobs_done >= njobs_expected) {
            watcher_job=false;//don't enter this after all jobs done!
            break;
        }
    }
    if (failed) {
        egsFatal("\nThe results of all the finished jobs could not be combined, because of the errors above.\n"
                 "The files with combined results, if there are any, are from an earlier combination.\n");
    }
    return 1;
}

/* Input definitions for the egs_view input editor (autocompletion, tooltips
 * and validation). egs_view loads the egs_brachy library and calls these when
 * egs_brachy is selected in the editor's Application menu. Keep them in step
 * with the inputs read above when adding or changing an input. */
namespace {

const vector<string> eb_yes_no = {"yes", "no"};
const vector<string> eb_file_formats = {"text", "gzip"};

/* the inputs common to the Monte Carlo volume calculations: the two volume
 * correction blocks and the source overlap check */
void addBoundingShapeInputs(shared_ptr<EGS_BlockInput> block) {
    block->addSingleInput("density of random points (cm^-3)", false, "The number of random points per cm^3 of the bounding shape.");

    auto shapePtr = block->addBlockInput("shape");
    setShapeInputs(shapePtr);
    shapePtr->addSingleInput("shape volume", false, "The volume of the bounding shape, in cm^3. If given, it is used instead of the volume calculated from the shape inputs; it is needed for shapes other than a box, a cylinder, a sphere or a spherical shell.");
}

void addVolumeCorrectionInputs(shared_ptr<EGS_BlockInput> block, bool extra=false) {
    block->addSingleInput("correction type", false, "What to do with the voxels that overlap other geometries: correct their volume, set their dose to zero, or nothing. Defaults to none.", {"none", "correct", "zero dose"});
    addBoundingShapeInputs(block);
    block->addSingleInput("total coverage threshold %", false, "A voxel covered by more than this percentage is treated as fully covered: its volume is set to zero and no dose is scored there. Given as a percentage, or as a fraction between 0 and 1. Defaults to 99.9.");

    auto rngPtr = block->addBlockInput("rng definition");
    auto typePtr = rngPtr->addSingleInput("type", false, "The random number generator used to sample points. Defaults to ranmar. Without an rng definition block, a Sobol sequence is used for a box shape and ranmar for other shapes. A Sobol sequence can only be used for a box shape.", {"sobol", "ranmar"});
    rngPtr->addSingleInput("initial seed", false, "The initial seed of the Sobol sequence.")->addDependency(typePtr, "sobol");
    rngPtr->addSingleInput("dimension", false, "The number of dimensions of the Sobol sequence, from 0 to 3. Defaults to 3.")->addDependency(typePtr, "sobol");
    rngPtr->addSingleInput("initial seeds", false, "The two initial seeds of the ranmar generator.")->addDependency(typePtr, "ranmar");
    rngPtr->addSingleInput("high resolution", false, "Whether the ranmar generator uses high resolution. Defaults to no.", {"no", "yes"})->addDependency(typePtr, "ranmar");

    if (extra) {
        auto methodPtr = block->addSingleInput("method", false, "How the covered part of each voxel is found. random points: sample points in the bounding shape. voxel rays: trace rays along the voxel rows, which is much faster for large objects; it needs a bounding shape of type box and phantoms of type EGS_XYZGeometry. Defaults to random points.", {"random points", "voxel rays"});
        block->addSingleInput("rays per voxel edge", false, "For method = voxel rays: the square of this is the number of rays per voxel, direction and subset. More rays give a smaller uncertainty on the corrected volumes. At least 2. Defaults to 8.")->addDependency(methodPtr, "voxel rays");
        block->addSingleInput("ray subsets", false, "For method = voxel rays: the number of independent sets of rays, whose spread gives the uncertainty on the corrected volumes. Between 2 and 8. Defaults to 8.")->addDependency(methodPtr, "voxel rays");
    }
}

}

extern "C" {

    APP_EXPORT shared_ptr<EGS_InputStruct> getAppSpecificInputs() {
        shared_ptr<EGS_InputStruct> appInput = make_shared<EGS_InputStruct>();
        const string app = "egs_brachy";

        // Run control: the inputs egs_brachy adds to the standard block
        auto runPtr = appInput->addBlockInput("run control");
        runPtr->setAppName(app);
        runPtr->addSingleInput("strict input", false, "Whether the simulation stops if the input file has unknown inputs, e.g. misspelled ones. They are listed in the log file in both cases. Defaults to yes.", eb_yes_no);
        runPtr->addSingleInput("egsdat file format", false, "Whether the egsdat file is written as text or gzipped. Defaults to text.", eb_file_formats);
        runPtr->addSingleInput("interval wait time", false, "For parallel runs, the time in ms between checks for the completion of the other jobs. Defaults to 1000.");
        runPtr->addSingleInput("number of intervals", false, "For parallel runs, the number of times to check for the completion of the other jobs. Defaults to 5.");
        runPtr->addSingleInput("watcher jobs", false, "For parallel runs, the indices of the jobs that wait for the others and combine the results. Defaults to the last job.");
        runPtr->addSingleInput("check jobs completed", false, "For parallel runs, whether a watcher job checks that the other jobs have completed before combining the results. Defaults to yes.", eb_yes_no);

        // Run mode
        auto modePtr = appInput->addBlockInput("run mode");
        modePtr->setAppName(app);
        modePtr->addSingleInput("run mode", false, "The type of simulation. superposition: only one source of the EGS_ASwitchedEnvelope simulation geometry is active for each history (TG-43 style superposition, no intersource attenuation). volume correction only: run the volume corrections, print the results and quit. Defaults to normal.", {"normal", "superposition", "volume correction only"});
        modePtr->addSingleInput("single generator", false, "Whether all particles are initiated in the first source and moved to the other sources as they escape it. Defaults to yes; always enabled in some situations, e.g. with particle recycling.", eb_yes_no);

        // Geometry definition: the inputs egs_brachy adds to the standard block
        auto geomPtr = appInput->addBlockInput("geometry definition");
        geomPtr->setAppName(app);
        geomPtr->addSingleInput("source geometries", true, "The names of all the geometries that make up the source. A single name when the source is loaded with egs_glib, or the list of sub-geometries when it is defined inline.");
        geomPtr->addSingleInput("phantom geometries", true, "The names of the geometries to score dose in. They must be of type EGS_XYZGeometry, EGS_RZGeometry or EGS_cSpheres.");
        geomPtr->addSingleInput("source envelope geometry", false, "The name of the EGS_ASwitchedEnvelope geometry that contains the sources. Only required for the superposition run mode.");

        // Volume correction
        auto vcPtr = appInput->addBlockInput("volume correction");
        vcPtr->setAppName(app);

        auto srcVCPtr = vcPtr->addBlockInput("source volume correction");
        addVolumeCorrectionInputs(srcVCPtr);

        auto extraVCPtr = vcPtr->addBlockInput("extra volume correction");
        addVolumeCorrectionInputs(extraVCPtr, true);

        auto fileVCPtr = vcPtr->addBlockInput("volume correction from file");
        fileVCPtr->addSingleInput("phantom file", true, "The name of a phantom followed by the path to a file of precomputed volumes for it (text or gzip). This input can be repeated.");

        auto regVolPtr = vcPtr->addBlockInput("phantom region volumes");
        regVolPtr->addSingleInput("phantom name", true, "The name of the phantom to set region volumes for.");
        regVolPtr->addSingleInput("region numbers", true, "A list of region numbers of the phantom.");
        regVolPtr->addSingleInput("region volumes", true, "The volume in cm^3 of each of the regions listed in 'region numbers'.");

        // Source definition: the inputs egs_brachy adds to the standard block
        auto srcPtr = appInput->addBlockInput("source definition");
        srcPtr->setAppName(app);
        srcPtr->addSingleInput("source weights", false, "A list of relative weights, one per source: relative activities, or relative dwell times in superposition run mode. Missing weights are set to 1.");

        auto srcLocPtr = srcPtr->addBlockInput("transformations");
        addTransformationBlock(srcLocPtr);

        auto coordPtr = srcPtr->addBlockInput("source coordinate transform");
        addTransformationBlock(coordPtr);

        auto overlapPtr = srcPtr->addBlockInput("source overlap check");
        overlapPtr->addSingleInput("check source overlaps", false, "Whether to check for overlapping sources before the simulation starts. Defaults to no.", eb_yes_no);
        overlapPtr->addSingleInput("warning mode", false, "Whether overlapping sources stop the simulation (fatal) or only print a warning. Defaults to fatal.", {"fatal", "warning"});
        overlapPtr->addSingleInput("excluded geometries", false, "The names of geometries to leave out of the overlap check.");
        addBoundingShapeInputs(overlapPtr);

        // Scoring options
        auto scorePtr = appInput->addBlockInput("scoring options");
        scorePtr->setAppName(app);
        scorePtr->addSingleInput("muen file", false, "The path to the file with the mass energy absorption coefficients for the media that dose is scored in. Required for tracklength scoring.");
        scorePtr->addSingleInput("muen for media", false, "A list of the media to load muen data for. Dose is set to zero in phantom media that have no muen data.");
        scorePtr->addSingleInput("score tracklength dose", false, "Whether to score dose with a tracklength estimator (collision kerma). Defaults to yes.", eb_yes_no);
        scorePtr->addSingleInput("score energy deposition", false, "Whether to score dose from the energy deposited in interactions. Defaults to no.", eb_yes_no);
        scorePtr->addSingleInput("score scatter dose", false, "Whether to score primary and scatter dose separately (normalized to the total radiant energy). Only for single source simulations without recycling and with particles initiated inside the source. Defaults to no.", eb_yes_no);
        scorePtr->addSingleInput("dose file format", false, "Whether the 3ddose files are written as text or gzipped. Defaults to text.", eb_file_formats);
        scorePtr->addSingleInput("output egsphant files", false, "Whether to write an egsphant file for each phantom. Defaults to no.", eb_yes_no);
        scorePtr->addSingleInput("egsphant file format", false, "Whether the egsphant files are written as text or gzipped. Defaults to text.", eb_file_formats);
        scorePtr->addSingleInput("output voxel info files", false, "Whether to write a voxel info file for each phantom. Defaults to no.", eb_yes_no);
        scorePtr->addSingleInput("voxel info file format", false, "Whether the voxel info files are written as text or gzipped. Defaults to text.", eb_file_formats);
        scorePtr->addSingleInput("output volume correction files for phantoms", false, "The names of the phantoms to write a file of corrected region volumes for.");
        scorePtr->addSingleInput("volume correction file format", false, "Whether the volume correction files are written as text or gzipped. Defaults to text.", eb_file_formats);
        scorePtr->addSingleInput("record initial particle positions", false, "The number of initial particle positions to write to a .pinit file. Defaults to 0.");
        scorePtr->addSingleInput("output metadata files", false, "Whether to write a JSON file beside each output file except the egsdat file, which describes the file and the run that it comes from. Defaults to yes.", eb_yes_no);
        scorePtr->addSingleInput("current result phantom region", false, "The phantom name and region number used for the result shown after each batch and for the statistical accuracy sought. Defaults to region 0 of the first phantom.");
        scorePtr->addSingleInput("dose scaling factor", false, "A constant factor applied to all the dose files. Defaults to 1.");
        scorePtr->addSingleInput("scale xcc", false, "A medium name and a factor to scale its xcc (multiple scattering) parameter by. This input can be repeated.");
        scorePtr->addSingleInput("scale bc", false, "A medium name and a factor to scale its bc (multiple scattering) parameter by. This input can be repeated.");

        auto absPtr = scorePtr->addBlockInput("absolute dose");
        absPtr->addSingleInput("air kerma strength", true, "The air-kerma strength, in U, of the source with the largest weight at the start of the treatment.");
        absPtr->addSingleInput("treatment time", true, "One of: permanent; dwell times (superposition mode, with the source weights as dwell times in seconds); or a number followed by a unit (s, min, h or d).");
        absPtr->addSingleInput("air kerma per history", false, "The air-kerma strength per history of the source, in Gy cm^2. Defaults to the value in the source data block of the source model.");
        absPtr->addSingleInput("half-life", false, "The half-life of the nuclide, followed by an optional unit (s, min, h, d or y; d if left out). Defaults to the value for the nuclide of the source model in the half-life file.");
        absPtr->addSingleInput("half-life file", false, "The path to a file of half-lives. Defaults to $EGS_HOME/egs_brachy/lib/nuclides/half_lives.dat.");

        auto muenMedPtr = scorePtr->addBlockInput("muen for medium");
        muenMedPtr->addSingleInput("transport medium", true, "The name of a medium that particles are transported in.");
        muenMedPtr->addSingleInput("scoring medium", true, "The name of the medium whose muen data is used to score dose in the transport medium (e.g. dose to water in tissue).");

        auto specPtr = scorePtr->addBlockInput("spectrum scoring");
        auto specTypePtr = specPtr->addSingleInput("type", false, "The type of spectrum to score. Defaults to surface count.", {"surface count", "energy weighted surface", "fluence in region", "energy fluence in region"});
        specPtr->addSingleInput("particle type", false, "The type of particle to score. Defaults to photon.", {"photon", "electron", "positron"});
        specPtr->addSingleInput("minimum energy", false, "The lower bound of the spectrum, in MeV. Defaults to 0.001.");
        specPtr->addSingleInput("maximum energy", false, "The upper bound of the spectrum, in MeV. Defaults to the maximum energy of the source.");
        specPtr->addSingleInput("number of bins", false, "The number of energy bins. Defaults to 100.");
        auto specFmtPtr = specPtr->addSingleInput("output format", false, "The format of the spectrum file. Defaults to xmgr.", {"xmgr", "csv", "egsnrc"});
        specPtr->addSingleInput("file extension", false, "A custom extension for the spectrum file.");
        specPtr->addSingleInput("egsnrc format mode", false, "The mode of the egsnrc spectrum format.", {"0", "1", "2"})->addDependency(specFmtPtr, "egsnrc");
        auto specGeomPtr = specPtr->addSingleInput("geometry", true, "The name of the geometry that contains the scoring region. It must not overlap other geometries.");
        specGeomPtr->addDependency(specTypePtr, "fluence in region");
        specGeomPtr->addDependency(specTypePtr, "energy fluence in region");
        auto specRegPtr = specPtr->addSingleInput("scoring region", false, "The region of the geometry to score the fluence in. Defaults to 0.");
        specRegPtr->addDependency(specTypePtr, "fluence in region");
        specRegPtr->addDependency(specTypePtr, "energy fluence in region");

        auto phspPtr = scorePtr->addBlockInput("phsp scoring");
        phspPtr->addSingleInput("phsp output directory", false, "The directory the .IAEAheader and .IAEAphsp files are written to. Defaults to the directory the other output files of the run are written to, in $EGS_HOME/egs_brachy.");
        phspPtr->addSingleInput("access mode", false, "Whether to write a new phase space file or append to an existing one. Defaults to append.", {"append", "write"});
        phspPtr->addSingleInput("kill after scoring", false, "Whether particles are discarded once they are scored, which speeds up phase space generation. Defaults to no.", eb_yes_no);
        phspPtr->addSingleInput("delete job files after combining", false, "For parallel runs, whether the phase space files of the jobs are deleted once they are combined in a single file. Defaults to no.", eb_yes_no);
        phspPtr->addSingleInput("print header", false, "Whether to print the IAEA header when the results are output. Defaults to no.", eb_yes_no);
        phspPtr->addSingleInput("boundary step", false, "The distance in cm that a particle is moved along its direction before it is scored, so that it does not start on the source surface. Defaults to 1E-4.");

        // Variance reduction
        auto vrPtr = appInput->addBlockInput("variance reduction");
        vrPtr->setAppName(app);
        vrPtr->addSingleInput("photon walk", false, "Whether photons cross several voxels of an rz, xyz or spherical phantom in one step, which is faster. The phantom must be of one medium, with one source location in it. Defaults to no.", eb_yes_no);
        auto globalRRPtr = vrPtr->addSingleInput("global range rejection", false, "Whether to use range rejection outside of the sources. Defaults to yes.", eb_yes_no);
        vrPtr->addSingleInput("global range rejection max energy", false, "The maximum total energy in MeV (including rest mass) of electrons that range rejection is applied to outside of the sources. At least 0.512; defaults to 2.511.")->addDependency(globalRRPtr, "yes");
        auto sourceRRPtr = vrPtr->addSingleInput("source range rejection", false, "Whether to use range rejection inside the sources. Defaults to no.", eb_yes_no);
        vrPtr->addSingleInput("source range rejection max energy", false, "The maximum total energy in MeV (including rest mass) of electrons that range rejection is applied to inside the sources. At least 0.512; defaults to 2.511.")->addDependency(sourceRRPtr, "yes");
        vrPtr->addSingleInput("split brem photons", false, "The number of photons each bremsstrahlung photon is split into. Splitting is used if greater than 1.");
        vrPtr->addSingleInput("bcse medium", false, "A medium name and an enhancement factor for bremsstrahlung cross section enhancement in that medium.");
        vrPtr->addSingleInput("russian roulette", false, "Whether to play Russian roulette with charged particles, with a survival probability set by the brem splitting number and the BCSE factor. Defaults to no.", eb_yes_no);

        auto recyclePtr = vrPtr->addBlockInput("particle recycling");
        recyclePtr->addSingleInput("times to reuse recycled particles", false, "The number of times a particle escaping the source is reused at each source location. Defaults to 1.");
        recyclePtr->addSingleInput("rotate recycled particles", false, "Whether each reused particle is rotated by a random angle about the z-axis. Enforced when particles are reused more than once. Defaults to no.", eb_yes_no);
        recyclePtr->addSingleInput("allow asymmetric source", false, "Whether recycled particles can be rotated if the source geometries are not symmetric about the z-axis. The dose is then an average over all angles of the source. Defaults to no: the simulation stops.", eb_yes_no);

        // The editor looks up a nested block without a library by its title
        // alone and finds the egs++ block of that title first, so the inputs
        // that egs_brachy adds to these two blocks are added to the egs++ ones
        auto rngPtr = appInput->addBlockInput("rng definition");
        rngPtr->setAppName(app);
        rngPtr->addSingleInput("initial seed", false, "The initial seed of the Sobol sequence (type = sobol), for the random points of volume corrections and region discovery.");
        rngPtr->addSingleInput("dimension", false, "The number of dimensions of the Sobol sequence, from 0 to 3. Defaults to 3.");

        auto shapePtr = appInput->addBlockInput("shape");
        shapePtr->setAppName(app);
        shapePtr->addSingleInput("shape volume", false, "For the bounding shape of a volume correction: its volume in cm^3. If given, it is used instead of the volume calculated from the shape inputs.");

        // Transport parameters: the inputs egs_brachy adds to the standard block
        auto mcPtr = appInput->addBlockInput("MC transport parameter");
        mcPtr->setAppName(app);
        mcPtr->addSingleInput("Fluorescent Photon Cutoff", false, "Fluorescent photons with an energy at or below this value, in MeV, are discarded. Defaults to 0.001.");
        mcPtr->addSingleInput("Source ECUT", false, "The electron cutoff energy in MeV (including rest mass) inside the sources. Defaults to Global ECUT.");
        mcPtr->addSingleInput("Source PCUT", false, "The photon cutoff energy in MeV inside the sources. Defaults to Global PCUT.");

        return appInput;
    }

    APP_EXPORT string getAppSpecificExample() {
        string example;
        example = {
            R"(
# The egs_brachy input blocks. Complete input files are in
# $EGS_HOME/egs_brachy/lib/examples

:start run mode:
    run mode = normal # normal, superposition, volume correction only
:stop run mode:

:start geometry definition:

    # the phantom that dose is scored in
    :start geometry:
        name = phantom
        library = egs_glib
        include file = $EGS_HOME/egs_brachy/lib/geometry/phantoms/2.0cmx2.0cmx2.0cm_1mm_xyz_water.geom
    :stop geometry:

    # the source
    :start geometry:
        name = seed
        library = egs_glib
        include file = $EGS_HOME/egs_brachy/lib/geometry/sources/I125_LDR/OncoSeed_6711/OncoSeed_6711.geom
    :stop geometry:

    # the sources inscribed in the phantom
    :start geometry:
        name = phantom_and_seeds
        library = egs_autoenvelope
        base geometry = phantom

        :start inscribed geometry:
            inscribed geometry name = seed

            :start transformations:
                include file = $EGS_HOME/egs_brachy/lib/geometry/transformations/single_seed_at_origin
            :stop transformations:

            :start region discovery:
                action = discover
                density of random points (cm^-3) = 1E8
                include file = $EGS_HOME/egs_brachy/lib/geometry/sources/I125_LDR/OncoSeed_6711/boundary.shape
            :stop region discovery:
        :stop inscribed geometry:
    :stop geometry:

    source geometries = seed
    phantom geometries = phantom
    simulation geometry = phantom_and_seeds

:stop geometry definition:

:start volume correction:
    :start source volume correction:
        correction type = correct # none, correct, zero dose
        density of random points (cm^-3) = 1E8
        include file = $EGS_HOME/egs_brachy/lib/geometry/sources/I125_LDR/OncoSeed_6711/boundary.shape
    :stop source volume correction:
:stop volume correction:

:start source definition:

    :start source:
        name = 6711
        library = egs_isotropic_source
        charge = 0
        include file = $EGS_HOME/egs_brachy/lib/geometry/sources/I125_LDR/OncoSeed_6711/OncoSeed_6711.shape

        :start spectrum:
            type = tabulated spectrum
            spectrum file = $EGS_HOME/egs_brachy/lib/spectra/I125_NCRP_line.spectrum
        :stop spectrum:
    :stop source:

    # one transformation per source, the same as for the inscribed geometry
    :start transformations:
        include file = $EGS_HOME/egs_brachy/lib/geometry/transformations/single_seed_at_origin
    :stop transformations:

    simulation source = 6711

:stop source definition:

:start scoring options:
    score tracklength dose = yes
    score energy deposition = no
    muen file = $EGS_HOME/egs_brachy/lib/muen/materials_1500keV.muendat
    muen for media = WATER_0.998
:stop scoring options:

:start variance reduction:
    :start particle recycling:
        times to reuse recycled particles = 1
        rotate recycled particles = no
    :stop particle recycling:
:stop variance reduction:

# transport parameters for low energy sources
include file = $EGS_HOME/egs_brachy/lib/transport/low_energy_default
)"};
        return example;
    }

}

#ifdef BUILD_APP_LIB
APP_LIB(EB_Application);
#else
// As APP_MAIN, except that a "volume correction only" run, which is complete
// when initSimulation returns, ends with exit status 0.
int main(int argc, char **argv) {
    EB_Application app(argc,argv);
    int err = app.initSimulation();
    if (err) {
        return app.volumeCorrectionOnlyDone() ? 0 : err;
    }
    err = app.runSimulation();
    if (err < 0) {
        return err;
    }
    return app.finishSimulation();
}
#endif
