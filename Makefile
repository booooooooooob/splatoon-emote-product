ifneq ($(strip $(DEVKITPRO)),)
export DEVKITPRO := $(DEVKITPRO)
endif

export DEVKITPPC := $(DEVKITPRO)/devkitPPC

ifeq ($(strip $(DEVKITPPC)),)
$(error "Please set DEVKITPPC in your environment. export DEVKITPPC=<path to>devkitPPC")
endif

include $(DEVKITPPC)/base_rules

WUPS_ROOT ?= $(DEVKITPRO)/wups
WUMS_ROOT ?= $(DEVKITPRO)/wums
WUT_ROOT  := $(DEVKITPRO)/wut

TARGET		:=	$(notdir $(CURDIR))
BUILD		:=	build
SOURCES		:=	src
DATA		:=	data
# INCLUDES is a list of directories containing header files
INCLUDES	:=	src

ifneq ($(BUILD),$(notdir $(CURDIR)))
export OUTPUT	:=	$(CURDIR)/$(BUILD)
export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
			$(foreach dir,$(DATA),$(CURDIR)/$(dir))
export DEPSDIR	:=	$(OUTPUT)

CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

LIBDIRS		:=	$(PORTLIBS) $(WUPS_ROOT) $(WUMS_ROOT) $(WUT_ROOT)

WUPS_INCLUDES	:=	$(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) \
			$(foreach dir,$(LIBDIRS),-I$(dir)/include)

WUPS_LIBPATHS	:=	$(foreach dir,$(LIBDIRS),-L$(dir)/lib)

ARCH		:=	-mcpu=750 -meabi -mhard-float

CFLAGS		+=	-D__WIIU__ -D__WUT__ -D__WUPS__ -O2 -Wall
CXXFLAGS	+=	$(CFLAGS) -std=gnu++17

ASFLAGS		:=	-g $(ARCH)
RPXSPECS	:=	-T $(WUT_ROOT)/share/rpx.ld
WUPSSPECS	:=	-T $(WUPS_ROOT)/share/wups.ld -specs=$(WUPS_ROOT)/share/wups.specs

LDFLAGS		=	-g $(ARCH) $(RPXSPECS) -Wl,-Map,$(notdir $*.map) $(WUPSSPECS)

LIBS		:=	-lnotifications -lwups -lwut

export OFILES	:=	$(addsuffix .o,$(BINFILES)) \
			$(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)

export _PATH	:=	$(DEVKITPPC)/bin:$(PATH)

.PHONY: all clean build

all: build

build:
	@[ -d $(BUILD) ] || mkdir -p $(BUILD)
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@echo clean ...
	@rm -rf $(BUILD) $(TARGET).elf $(TARGET).wps $(TARGET).map

else

$(OUTPUT)/%.o: %.cpp
	@echo $(notdir $<)
	@$(CXX) -MMD -MP -MF $(DEPSDIR)/$*.d $(WUPS_INCLUDES) $(CXXFLAGS) -c $< -o $@

$(OUTPUT)/%.o: %.c
	@echo $(notdir $<)
	@$(CC) -MMD -MP -MF $(DEPSDIR)/$*.d $(WUPS_INCLUDES) $(CFLAGS) -c $< -o $@

$(OUTPUT)/%.o: %.s
	@echo $(notdir $<)
	@$(CC) -MMD -MP -MF $(DEPSDIR)/$*.d $(ASFLAGS) -c $< -o $@

$(OUTPUT)/%.o: %.*
	@echo $(notdir $<)
	@$(bin2o)

$(CURDIR)/$(TARGET).elf: $(OFILES)
	@echo linking $(notdir $@)
	@$(LD) $(LDFLAGS) $(OFILES) $(WUPS_LIBPATHS) $(LIBS) -o $@

$(CURDIR)/$(TARGET).wps: $(CURDIR)/$(TARGET).elf
	@echo creating $(notdir $@)
	@wups-elf2wps $< $@

build: $(CURDIR)/$(TARGET).wps

-include $(DEPSDIR)/*.d

endif
