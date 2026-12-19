ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=<path to>/devkitPro")
endif

export WUT_ROOT  := $(DEVKITPRO)/wut
export WUPS_ROOT := $(DEVKITPRO)/wups

TARGET      := silverlight_lhold
BUILD       := build
SOURCES     := src
INCLUDES    := include
DATA        := data

ifneq ($(strip $(LIBNOTIFICATIONS_ROOT)),)
INCLUDES    += $(LIBNOTIFICATIONS_ROOT)/include
LIBDIRS     += $(LIBNOTIFICATIONS_ROOT)/lib
endif

LIBS        := -lwups -lnotifications -lwhb -lwut -lm

include $(DEVKITPRO)/wups/share/wups_rules

ifneq ($(strip $(LIBNOTIFICATIONS_ROOT)),)
CFLAGS      += -I$(LIBNOTIFICATIONS_ROOT)/include
CXXFLAGS    += -I$(LIBNOTIFICATIONS_ROOT)/include
LDFLAGS     += -L$(LIBNOTIFICATIONS_ROOT)/lib
endif

.PHONY: clean
clean:
	rm -rf $(BUILD) $(TARGET).wps $(TARGET).elf
