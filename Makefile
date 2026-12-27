#---------------------------------------------------------------------------------
# PS Cloud - native PS3 launcher (PSL1GHT + Cairo + FreeType)
#
#   make          -> pscloud.self + pscloud.fake.self
#   make pkg      -> pscloud.pkg (+ pscloud.gnpdrm.pkg)
#   make preview  -> PC preview renderer into build-preview/ (Linux + Cairo/FreeType)
#   make clean
#
# Environment (ps3dev nightly or ps3toolchain):
#   export PS3DEV=/usr/local/ps3dev
#   export PSL1GHT=$PS3DEV
#   export PATH=$PATH:$PS3DEV/bin:$PS3DEV/ppu/bin:$PS3DEV/spu/bin
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
# PC preview and asset baking do not need the PS3 toolchain at all.
ifeq ($(MAKECMDGOALS),preview)
.PHONY: preview
preview:
	@bash tools/build_preview.sh build-preview
else ifeq ($(MAKECMDGOALS),assets)
.PHONY: assets
assets:
	@bash tools/bake_assets.sh
else
#---------------------------------------------------------------------------------
PS3DEV   ?= /usr/local/ps3dev
PSL1GHT  ?= $(PS3DEV)
export PS3DEV
export PSL1GHT

ifeq ($(strip $(PSL1GHT)),)
$(error "PSL1GHT is not set. export PSL1GHT=/usr/local/ps3dev")
endif

include $(PSL1GHT)/ppu_rules

TARGET    := pscloud
BUILD     := build
SOURCES   := source
DATA      := data
INCLUDES  := include

TITLE     := PS Cloud
APPID     := PSCLOUD01
CONTENTID := UP0001-$(APPID)_00-0000000000000000

PKGFILES  := pkgfiles
SFOXML    := $(CURDIR)/sfo.xml
ICON0     := $(CURDIR)/pkgfiles/ICON0.PNG

CFLAGS    = -O2 -Wall -Wextra -std=gnu99 -mcpu=cell $(MACHDEP) $(INCLUDE) \
            -I$(PORTLIBS)/include -I$(PORTLIBS)/include/freetype2 \
            -I$(PORTLIBS)/include/cairo -I$(PORTLIBS)/include/pixman-1
CXXFLAGS  = $(CFLAGS)
LDFLAGS   = $(MACHDEP) -Wl,-Map,$(notdir $@).map

LIBS      := -lcairo -lfreetype -lpixman-1 -lpng -lz \
             -lgcm_sys -lrsx -lsysutil -lio -lnet -lnetctl -lsysmodule \
             -lrt -llv2 -lm
LIBDIRS   := $(PORTLIBS)

#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT   := $(CURDIR)/$(TARGET)

export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
                   $(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR  := $(CURDIR)/$(BUILD)
export BUILDDIR := $(CURDIR)/$(BUILD)

CFILES   := $(filter-out ui_static.c bake_assets.c pc_preview.c pc_runtime_preview.c preview_net.c,$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c))))
CPPFILES := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
BINFILES := $(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifeq ($(strip $(CPPFILES)),)
    export LD := $(CC)
else
    export LD := $(CXX)
endif

export OFILES := $(addsuffix .o,$(BINFILES)) $(CPPFILES:.cpp=.o) $(CFILES:.c=.o)

export INCLUDE := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
                  $(foreach dir,$(LIBDIRS),-I$(dir)/include) \
                  $(LIBPSL1GHT_INC) \
                  -I$(CURDIR)/$(BUILD)

export LIBPATHS := $(foreach dir,$(LIBDIRS),-L$(dir)/lib) $(LIBPSL1GHT_LIB)

.PHONY: all $(BUILD) clean pkg run

all: $(BUILD)

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $@ -f $(CURDIR)/Makefile

clean:
	@rm -fr $(BUILD) $(OUTPUT).elf $(OUTPUT).self $(OUTPUT).fake.self \
		$(OUTPUT).pkg $(OUTPUT).gnpdrm.pkg $(OUTPUT).elf.map \
		$(TARGET).elf.map build-preview

run: $(BUILD)
	ps3load $(OUTPUT).self

pkg: $(BUILD)
	@$(MAKE) --no-print-directory $(OUTPUT).pkg

#---------------------------------------------------------------------------------
else
#---------------------------------------------------------------------------------

DEPENDS := $(OFILES:.o=.d)

$(OUTPUT).self: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------
