default: build

U_SPI_HOME=..
include $(U_SPI_HOME)/makefiles/config/config.mk

PY_VERSION?=$(G_PY_VERSION)

CORE_RUNTIME_BUILD_DIRS=\
$(U_SPI_HOME)/zlib\
$(U_SPI_HOME)/spi_curl\
$(U_SPI_HOME)/spi_util\
$(U_SPI_HOME)/dll

RUNTIME_BUILD_DIRS=\
$(CORE_RUNTIME_BUILD_DIRS)\
$(U_SPI_HOME)/python\
$(U_SPI_HOME)/code-generators/spdoc\
$(U_SPI_HOME)/svo/spdoc\
$(U_SPI_HOME)/replay/config\
$(U_SPI_HOME)/replay/dll\
$(U_SPI_HOME)/replay/python

BUILD_DIRS=$(RUNTIME_BUILD_DIRS) $(U_SPI_HOME)/code-generators

core-runtime::
	+@$(call G_MAKE_BUILD_DIRS,$(CORE_RUNTIME_BUILD_DIRS))

runtime::
	+@$(call G_MAKE_BUILD_DIRS,$(RUNTIME_BUILD_DIRS))

clean-runtime::
	+@$(call G_MAKE_BUILD_DIRS,$(RUNTIME_BUILD_DIRS),clean,Cleaning)

# if somebody wants to generate code before building the runtime
# then they will likely use the code-generators target
# hence we must build gendep in this step
#
# note that the build target builds the code-generators first

code-generators::
	@$(MAKE) --no-print-directory -C $(U_SPI_HOME)/code-generators all

clean-code-generators::
	$(MAKE) -C $(U_SPI_HOME)/code-generators clean-all

pre-build::
	@$(MAKE) -C $(U_SPI_HOME) pre-build

build::
	@$(MAKE) --no-print-directory code-generators
	@$(MAKE) --no-print-directory runtime

clean::
	@$(MAKE) clean-code-generators
	@$(MAKE) clean-runtime

install-python::
	$(MAKE) build -j4 -s
	$(G_PYTHON) -m pip install --no-warn-script-location --upgrade pip
	$(G_PYTHON) -m pip install openpyxl
	$(MAKE) -C $(U_SPI_HOME)/svo/spdoc install
	$(MAKE) -C $(U_SPI_HOME)/replay/python install

U_VCPROJ=refresh-projects
U_VCPROJ_OPTIONS=-j1 -tvc-all
U_SRC_DIR=.
U_INC_DIR=.

include $(U_SPI_HOME)/makefiles/build/vcproj.mk

rebuild: clean build

