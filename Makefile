ifneq ($(strip $(DEVKITPPC)),)
export PATH := $(DEVKITPPC)/bin:$(PATH)
endif

DEVKITPRO   ?= /opt/devkitpro
WUT_ROOT    ?= $(DEVKITPRO)/wut
WUPS_ROOT   ?= $(DEVKITPRO)/wups
WUMS_ROOT   ?= $(DEVKITPRO)/wums

# devkitPro / wut 側のツール（環境に合わせて調整）
CC          := powerpc-eabi-gcc
CXX         := powerpc-eabi-g++
ELF2RPL     ?= $(DEVKITPRO)/tools/bin/elf2rpl
WUPS_SPECS  ?= $(WUT_ROOT)/share/wups.specs

TARGET      := splatoon_coords_reader
BUILD       := build
SOURCES     := src
INCLUDES    := include src $(WUT_ROOT)/include $(WUPS_ROOT)/include $(WUMS_ROOT)/include

PROJ_TITLE  := SplatoonCoordsReader
PROJ_AUTHOR := LocalDev
PROJ_DESC   := ReadCoords verification plugin for Splatoon JPN

# wups.specs がある環境では specs を優先、無ければフォールバック
SPECS_FLAG  := $(if $(wildcard $(WUPS_SPECS)),-specs=$(WUPS_SPECS),)

LIBS        := -lwups -lnotifications -lwut
LDFLAGS     := $(SPECS_FLAG) -L$(WUT_ROOT)/lib -L$(WUPS_ROOT)/lib -L$(WUMS_ROOT)/lib

CFLAGS      := -O2 -Wall -Wextra -fno-exceptions -fno-rtti -D__WIIU__ -D__WUT__ \
               $(addprefix -I,$(INCLUDES))
CXXFLAGS    := $(CFLAGS) -std=c++17

CFILES      := $(wildcard $(SOURCES)/*.c)
CPPFILES    := $(wildcard $(SOURCES)/*.cpp)
OBJS        := $(patsubst $(SOURCES)/%.c,$(BUILD)/%.o,$(CFILES)) \
               $(patsubst $(SOURCES)/%.cpp,$(BUILD)/%.o,$(CPPFILES))

ELF         := $(BUILD)/$(TARGET).elf
RPL         := $(BUILD)/$(TARGET).rpl
WPS         := $(BUILD)/$(TARGET).wps

.PHONY: all clean check-tools

all: $(WPS)

$(WPS): $(RPL)
	@cp $< $@

$(RPL): $(ELF)
	@mkdir -p $(dir $@)
	$(ELF2RPL) $< $@

$(ELF): $(OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(OBJS) $(LDFLAGS) $(LIBS) -o $@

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
	@find "$(DEVKITPRO)" -name '*.specs' 2>/dev/null || true

clean:
	rm -rf $(BUILD)
