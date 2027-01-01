###############################################################################
#
#  This is the Makefile of the egs_brachy application.
#
###############################################################################

include $(EGS_CONFIG)
include $(SPEC_DIR)egspp1.spec
include $(SPEC_DIR)egspp_$(my_machine).conf

# Link-time optimisation of egs_brachy (off by default): make EB_LTO=yes
# EB_LTO can also be an environment variable. The compiler must support -flto.
#
ifeq ($(EB_LTO),yes)
opt += -flto
endif

# Specify the name of the user code.
# The name of the executable is determined from this variable.
#
USER_CODE = egs_brachy

# The following can be used to add user macros and mortran subroutines.
# The file(s) specified here are added after egsnrc.macros, machine.macros
# and egs_c_interface2.macros but before any files that have
# executable code.
#
EGSPP_USER_MACROS = egs_brachy.macros

# Specify from which base class this application is being derived.
# This has the effect of automatically compiling the base application
# class and including it into the list of object files.
#
EGS_BASE_APPLICATION = egs_advanced_application

# Specify the set of mortran sources used.
# Here we simply use the standard set defined in $HEN_HOUSE/specs/egspp1.spec
#
CPP_SOURCES = $(C_ADVANCED_SOURCES)

# Specify here other header files that your user code depends upon.
#

common_egspp_h = egs_vector.h egs_math.h egs_functions.h egs_constants.h


common_eb_deps = $(addprefix $(ABS_EGSPP), $(common_egspp_h))

extra_user_files := phantom eb_volcor latch spec_scoring pubsub ginfo recycle phsp phsp_combine gzstream sobol egs_sobol metadata absolute_dose input_check

egs_sources_dir = $(ABS_EGSPP)sources$(DSEP)

# This file holds the compiler and the options last used, so that the C++ files
# are compiled again when these change (EB_LTO, or a new configuration). In the
# rules below it must come after the source file, which has to be the first
# prerequisite of an object.
ifneq ($(OS), Windows_NT)
build_flags = build_flags_$(my_machine).txt
endif

# every header of egs_brachy: an object is compiled again when any of them changes
eb_deps = egs_brachy.h phantom.h ginfo.h eb_volcor.h recycle.h muen.h latch.h spec_scoring.h phsp.h phsp_combine.h pubsub.h timing.h metadata.h absolute_dose.h input_check.h gzstream$(DSEP)gzstream.h $(build_flags)
other_dep_user_code = $(source_deps) $(ABS_EGSPP)egs_transformations.h $(ABS_EGSPP)egs_scoring.h $(ABS_EGSPP)egs_rndm.h $(eb_deps)

egspp_geom_libs = $(link2_prefix)egs_autoenvelope$(link2_suffix) $(link2_prefix)egs_rz$(link2_suffix) $(link2_prefix)egs_spheres$(link2_suffix) $(link2_prefix)egs_ndgeometry$(link2_suffix)

user_libs = $(egspp_geom_libs) $(link2_prefix)iaea_phsp $(link2_prefix)z

include $(HEN_HOUSE)makefiles$(DSEP)cpp_makefile


INCL = -g -Wall -Wno-sign-compare -I. -I.$(DSEP)gzstream -I$(HEN_HOUSE)lib$(DSEP)$(my_machine) -I$(abs_egspp) -I$(abs_egspp)$(DSEP)geometry -I$(egs_interface) -I$(HEN_HOUSE)iaea_phsp -I.$(DSEP)zlib

gzstream_$(my_machine).$(obje): gzstream$(DSEP)gzstream.C gzstream$(DSEP)gzstream.h $(build_flags)
phsp_$(my_machine).$(obje): phsp.cpp $(common_eb_deps) $(eb_deps)
phsp_combine_$(my_machine).$(obje): phsp_combine.cpp $(common_eb_deps) phsp_combine.h metadata.h $(build_flags)
ginfo_$(my_machine).$(obje): ginfo.cpp $(common_eb_deps) $(eb_deps)
latch_$(my_machine).$(obje): latch.cpp $(common_eb_deps) $(eb_deps)
phantom_$(my_machine).$(obje): phantom.cpp $(common_eb_deps) $(eb_deps)
eb_volcor_$(my_machine).$(obje): eb_volcor.cpp $(common_eb_deps) $(eb_deps)
spec_scoring_$(my_machine).$(obje): spec_scoring.cpp $(common_eb_deps) $(eb_deps)
recycle_$(my_machine).$(obje): recycle.cpp $(common_eb_deps) $(eb_deps)
absolute_dose_$(my_machine).$(obje): absolute_dose.cpp $(common_eb_deps) $(eb_deps)
pubsub_$(my_machine).$(obje): pubsub.cpp pubsub.h $(build_flags)
input_check_$(my_machine).$(obje): input_check.cpp input_check.h $(ABS_EGSPP)egs_input.h $(ABS_EGSPP)egs_input_struct.h $(ABS_EGSPP)egs_shapes.h $(build_flags)
sobol_$(my_machine).$(obje): sobol.cpp sobol.h $(build_flags)
egs_sobol_$(my_machine).$(obje): egs_sobol.cpp egs_sobol.h sobol.h $(build_flags)

# The file with the compiler and its options, see build_flags above. The rules
# that compile these objects are in cpp_makefile. The sleep makes the file newer
# than every object: make 3.81 (macOS) compares times in whole seconds, and would
# not compile again an object made in the same second.
ifneq ($(build_flags),)
$(build_flags): FORCE
	@echo '$(CXX) $(opt)' | cmp -s - $@ || { sleep 1; echo '$(CXX) $(opt)' > $@; }

egs_advanced_application_$(my_machine).$(obje) egs_advanced_application_lib_$(my_machine).$(obje) egs_interface2_$(my_machine).$(obje): $(build_flags)

FORCE:
endif

# metadata.cpp records the release and the commits: it is compiled again when
# any other file of egs_brachy is
metadata_$(my_machine).$(obje): DEF_USER += $(EGS_RELEASE) $(EGS_CLRP_HASH) $(EGS_BRACHY_HASH)
metadata_$(my_machine).$(obje): metadata.cpp $(USER_CODE).cpp $(addsuffix .cpp, $(filter-out gzstream metadata, $(extra_user_files))) gzstream$(DSEP)gzstream.C sobol.h egs_sobol.h $(common_eb_deps) $(eb_deps)

sweep:
	$(make_prog)
	rm -f *_$(my_machine).o *_$(my_machine).mortlst mortjob.mortran egsnrc_$(my_machine).F

# Local HTML preview only (gitignored _site/). GitHub Pages is built by CI —
# do not commit generated HTML under docs/.
docs: _docs/egs_brachy.md
	cd _docs; python3 gen_docs.py
	cd _docs; doxygen ./egs_brachy.dox
	rm -rf ../_site
	mkdir -p ../_site
	cp -a docs/. ../_site/
	mkdir -p ../_site/lib
	cp -a lib/geometry ../_site/lib/
	mkdir -p ../_site/pdf
	cp -a ../docs/pdf/. ../_site/pdf/
	rm -rf docs/*
	@echo "Local docs preview written to ../_site/ (open ../_site/index.html)"

# Optional: build the Doxygen LaTeX technical manual PDF into _site/pdf/
docs-pdf: docs
	cd _docs; doxygen ./egs_brachy.dox
	cd docs/latex; $(make_prog) pdf
	mkdir -p ../_site/pdf
	mv docs/latex/refman.pdf ../_site/pdf/egs_brachy_technical_manual.pdf
	rm -rf docs/latex docs/*

ifeq ($(OS), Windows_NT)
eb_iaeaphsp:
	$(make_prog) -C eb_iaeaphsp_source
else
ifeq ($(shell uname), Darwin)
eb_iaeaphsp:
	$(make_prog) -C eb_iaeaphsp_source
	ln -sf ${HEN_HOUSE}/egs++/dso/${my_machine}/libeb_iaeaphsp_source.dylib ${HEN_HOUSE}/egs++/dso/${my_machine}/libeb_iaeaphsp_source.so
else
eb_iaeaphsp:
	$(make_prog) -C eb_iaeaphsp_source
endif
endif

test:
	python3 -m pytest

all: eb_iaeaphsp

.PHONY: clean library docs all sweep FORCE
