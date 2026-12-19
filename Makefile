ifneq ($(strip $(DEVKITPPC)),)
export PATH := $(DEVKITPPC)/bin:$(PATH)
endif

DEVKITPRO   ?= /opt/devkitpro
WUT_ROOT    ?= $(DEVKITPRO)/wut
WUPS_ROOT   ?= $(DEVKITPRO)/wups
WUMS_ROOT   ?= $(DEVKITPRO)/wums

CC          := powerpc-eabi-gcc
CXX         := powerpc-eabi-g++
OBJCOPY     := powerpc-eabi-objcopy
ELF2RPL     ?= $(DEVKITPRO)/tools/bin/elf2rpl

WUPS_SPECS  ?= $(firstword $(wildcard \
                 $(WUPS_ROOT)/share/wups.specs \
                 $(WUT_ROOT)/share/wups.specs \
                 $(DEVKITPRO)/wups/share/wups.specs \
                 $(DEVKITPRO)/wut/share/rpl.specs \
                 $(DEVKITPRO)/wut/share/wut.specs))

TARGET      := splatoon_coords_reader
BUILD       := build
SOURCES     := src
INCLUDES    := include src $(WUT_ROOT)/include $(WUPS_ROOT)/include $(WUMS_ROOT)/include

PROJ_TITLE  := SplatoonCoordsReader
PROJ_AUTHOR := LocalDev
PROJ_DESC   := ReadCoords verification plugin for Splatoon JPN

SPECS_FLAG  := $(if $(WUPS_SPECS),-specs=$(WUPS_SPECS),)

comma       := ,
GC_SECTIONS ?= 0
GC_CFLAGS   := $(if $(filter 1,$(GC_SECTIONS)),-ffunction-sections -fdata-sections,)
GC_LDFLAGS  := $(if $(filter 1,$(GC_SECTIONS)),-Wl$(comma)--gc-sections,)

# elf2rpl が .init_array (1295) で落ちる環境向けの切り分け/回避スイッチ
STRIP_INIT_ARRAY ?= 1

LIBS        := -lwups -lnotifications -lwut
LDFLAGS     := $(SPECS_FLAG) $(GC_LDFLAGS) -L$(WUT_ROOT)/lib -L$(WUPS_ROOT)/lib -L$(WUMS_ROOT)/lib

CFLAGS      := -O2 -Wall -Wextra -fno-exceptions -fno-rtti -D__WIIU__ -D__WUT__ $(GC_CFLAGS) \
               $(addprefix -I,$(INCLUDES))
CXXFLAGS    := $(CFLAGS) -std=c++17

CFILES      := $(wildcard $(SOURCES)/*.c)
CPPFILES    := $(wildcard $(SOURCES)/*.cpp)
OBJS        := $(patsubst $(SOURCES)/%.c,$(BUILD)/%.o,$(CFILES)) \
               $(patsubst $(SOURCES)/%.cpp,$(BUILD)/%.o,$(CPPFILES))

ELF         := $(BUILD)/$(TARGET).elf
ELF_CLEAN   := $(BUILD)/$(TARGET).clean.elf
RPL         := $(BUILD)/$(TARGET).rpl
WPS         := $(BUILD)/$(TARGET).wps

.PHONY: all clean check-tools

all: $(WPS)

$(WPS): $(RPL)
	@cp $< $@

$(ELF_CLEAN): $(ELF)
	@mkdir -p $(dir $@)
	$(OBJCOPY) --remove-section=.init_array $< $@

$(RPL): $(if $(filter 1,$(STRIP_INIT_ARRAY)),$(ELF_CLEAN),$(ELF))
	@mkdir -p $(dir $@)
	$(ELF2RPL) $< $@

$(ELF): $(OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(SPECS_FLAG) $(OBJS) -o $@ $(LDFLAGS) $(LIBS)

$(BUILD)/%.o: $(SOURCES)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/%.o: $(SOURCES)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

check-tools:
	@echo "ELF2RPL=$(ELF2RPL)"
	@ls -la "$(ELF2RPL)" 2>/dev/null || true
	@echo "WUPS_SPECS=$(WUPS_SPECS)"
	@ls -la "$(WUPS_SPECS)" 2>/dev/null || true
	@if [ -n "$(WUPS_SPECS)" ] && [ -f "$(WUPS_SPECS)" ]; then \
		echo "--- wups.specs ---"; \
		cat "$(WUPS_SPECS)"; \
	fi
	@find "$(DEVKITPRO)" -maxdepth 4 \( -name '*.specs' -o -name '*wups*.ld' -o -name '*rpl*.ld' \) 2>/dev/null || true

clean:
	rm -rf $(BUILD)
