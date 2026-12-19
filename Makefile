ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitPro")
endif

include $(DEVKITPRO)/wups/share/wups_rules

TARGET      := $(notdir $(CURDIR))
BUILD       := build
SOURCES     := src
INCLUDES    := include
DATA        := data

ifneq ($(strip $(LIBNOTIFICATIONS_ROOT)),)
INCLUDES    += $(LIBNOTIFICATIONS_ROOT)/include
LIBDIRS     += $(LIBNOTIFICATIONS_ROOT)/lib
endif

export WUT_ROOT  := $(DEVKITPRO)/wut
export WUPS_ROOT := $(DEVKITPRO)/wups

CFLAGS      := -O2 -Wall -Wextra $(MACHDEP) $(INCLUDE)
CXXFLAGS    := -O2 -Wall -Wextra -std=c++20 $(MACHDEP) $(INCLUDE)
LDFLAGS     := $(MACHDEP)

LIBS        := -lwups -lnotifications -lwhb -lwut -lm

ifneq ($(strip $(LIBDIRS)),)
LIBDIRS_FLAGS := $(foreach dir,$(LIBDIRS),-L$(dir))
LDFLAGS       += $(LIBDIRS_FLAGS)
endif

ifneq ($(strip $(INCLUDES)),)
INCLUDES_FLAGS := $(foreach dir,$(INCLUDES),-I$(dir))
CFLAGS         += $(INCLUDES_FLAGS)
CXXFLAGS       += $(INCLUDES_FLAGS)
endif

# wups_rules 側の標準ターゲットへ委譲（環境により wps / elf ターゲット名が異なる場合は調整）
.PHONY: all clean build

all: $(TARGET).wps

$(TARGET).wps:
	$(MAKE) -f $(DEVKITPRO)/wups/share/wups_rules TARGET=$(TARGET) BUILD=$(BUILD) SOURCES=$(SOURCES) LIBS="$(LIBS)" LDFLAGS="$(LDFLAGS)"

clean:
	rm -rf $(BUILD) $(TARGET).wps $(TARGET).elf
