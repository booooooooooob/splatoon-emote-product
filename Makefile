ifneq ($(strip $(DEVKITPPC)),)
export PATH := $(DEVKITPPC)/bin:$(PATH)
endif

TARGET      := splatoon_coords_reader
BUILD       := build
SOURCES     := src
INCLUDES    := include src

PROJ_TITLE  := SplatoonCoordsReader
PROJ_AUTHOR := LocalDev
PROJ_DESC   := ReadCoords verification plugin for Splatoon JPN

LIBS        := -lwut

# WUPS_ROOT が環境変数にある場合はそちらを優先
WUPS_ROOT   ?= $(WUT_ROOT)/wups

CFLAGS      := -O2 -Wall -Wextra -fno-exceptions -fno-rtti -D__WIIU__ -D__WUT__
CXXFLAGS    := $(CFLAGS) -std=c++17
LDFLAGS     := -L$(WUPS_ROOT)/lib

CFILES      := $(wildcard $(SOURCES)/*.c)
CPPFILES    := $(wildcard $(SOURCES)/*.cpp)
OBJS        := $(patsubst $(SOURCES)/%.c,$(BUILD)/%.o,$(CFILES)) \
               $(patsubst $(SOURCES)/%.cpp,$(BUILD)/%.o,$(CPPFILES))

ELF         := $(BUILD)/$(TARGET).elf
WPS         := $(BUILD)/$(TARGET).wps

.PHONY: all clean

all: $(WPS)

$(WPS): $(ELF)
	@mkdir -p $(dir $@)
	$(DEVKITPPC)/bin/powerpc-eabi-objcopy -O binary $< $@

$(ELF): $(OBJS)
	@mkdir -p $(dir $@)
	$(DEVKITPPC)/bin/powerpc-eabi-g++ $(CXXFLAGS) $(OBJS) $(LDFLAGS) $(LIBS) -o $@

$(BUILD)/%.o: $(SOURCES)/%.cpp
	@mkdir -p $(dir $@)
	$(DEVKITPPC)/bin/powerpc-eabi-g++ $(CXXFLAGS) $(addprefix -I,$(INCLUDES)) -c $< -o $@

$(BUILD)/%.o: $(SOURCES)/%.c
	@mkdir -p $(dir $@)
	$(DEVKITPPC)/bin/powerpc-eabi-gcc $(CFLAGS) $(addprefix -I,$(INCLUDES)) -c $< -o $@

clean:
	rm -rf $(BUILD)
