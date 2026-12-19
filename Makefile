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

# 実在する .a に合わせて調整（例: -lwups -lnotifications -lwut）
LIBS        := -lwups -lnotifications -lwut
LDFLAGS     := -L$(WUT_ROOT)/lib -L$(WUPS_ROOT)/lib -L$(WUMS_ROOT)/lib

CFLAGS      := -O2 -Wall -Wextra -fno-exceptions -fno-rtti -D__WIIU__ -D__WUT__ \
               $(addprefix -I,$(INCLUDES))
CXXFLAGS    := $(CFLAGS) -std=c++17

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
	$(DEVKITPPC)/bin/powerpc-eabi-g++ $(CXXFLAGS) -c $< -o $@

$(BUILD)/%.o: $(SOURCES)/%.c
	@mkdir -p $(dir $@)
	$(DEVKITPPC)/bin/powerpc-eabi-gcc $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD)
