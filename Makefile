ifneq ($(strip $(DEVKITPPC)),)
export PATH := $(DEVKITPPC)/bin:$(PATH)
endif

DEVKITPRO   ?= /opt/devkitpro
WUT_ROOT    ?= $(DEVKITPRO)/wut
WUPS_ROOT   ?= $(DEVKITPRO)/wups
WUMS_ROOT   ?= $(DEVKITPRO)/wums

TARGET      := splatoon_coords_reader
BUILD       := build
SOURCES     := src
INCLUDES    := include src $(WUT_ROOT)/include $(WUPS_ROOT)/include $(WUMS_ROOT)/include

PROJ_TITLE  := SplatoonCoordsReader
PROJ_AUTHOR := LocalDev
PROJ_DESC   := ReadCoords verification plugin for Splatoon JPN

CC          := powerpc-eabi-gcc
CXX         := powerpc-eabi-g++
ELF2RPL     ?= $(DEVKITPRO)/tools/bin/elf2rpl

WUT_SPECS   := $(WUT_ROOT)/share/wut.specs
WUPS_SPECS  := $(WUPS_ROOT)/share/wups.specs

MACHDEP     := -mcpu=750 -meabi -mhard-float

# 通知ライブラリ（環境に合わせて -lnotifications 等を調整）
NOTIF_LIBS  := -lnotifications
LIBS        := -lwups $(NOTIF_LIBS) -lwut

SPECS_FLAGS := $(if $(wildcard $(WUT_SPECS)),-specs=$(WUT_SPECS),) \
               $(if $(wildcard $(WUPS_SPECS)),-specs=$(WUPS_SPECS),)

CFLAGS      := $(MACHDEP) -O2 -Wall -Wextra -fno-exceptions -fno-rtti \
               -D__WIIU__ -D__WUT__ $(addprefix -I,$(INCLUDES))
CXXFLAGS    := $(CFLAGS) -std=c++17
LDFLAGS     := $(MACHDEP) $(SPECS_FLAGS) -Wl,--emit-relocs \
               -L$(WUT_ROOT)/lib -L$(WUPS_ROOT)/lib -L$(WUMS_ROOT)/lib

CFILES      := $(wildcard $(SOURCES)/*.c)
CPPFILES    := $(wildcard $(SOURCES)/*.cpp)
OBJS        := $(patsubst $(SOURCES)/%.c,$(BUILD)/%.o,$(CFILES)) \
               $(patsubst $(SOURCES)/%.cpp,$(BUILD)/%.o,$(CPPFILES))

ELF         := $(BUILD)/$(TARGET).elf
RPL         := $(BUILD)/$(TARGET).rpl
WPS         := $(BUILD)/$(TARGET).wps

.PHONY: all clean check-env

all: $(WPS)

$(WPS): $(RPL)
	@mkdir -p $(dir $@)
	@cp $< $@
	@python3 -c 'import sys; p=sys.argv[1]; data=bytearray(open(p,"rb").read()); data[8:10]=b"PL"; open(p,"wb").write(data)' $@

$(RPL): $(ELF)
	@mkdir -p $(dir $@)
	$(ELF2RPL) $< $@

$(ELF): $(OBJS)
	@mkdir -p $(dir $@)
	$(CXX) $(OBJS) $(LDFLAGS) $(LIBS) -o $@

$(BUILD)/%.o: $(SOURCES)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD)/%.o: $(SOURCES)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

check-env:
	@ls -la "$(WUT_SPECS)" "$(WUPS_SPECS)" "$(ELF2RPL)" 2>/dev/null || true
	@find "$(DEVKITPRO)" -maxdepth 4 \( -name '*wups*rules*' -o -name '*.specs' -o -name '*.ld' \) 2>/dev/null || true

clean:
	rm -rf $(BUILD)
