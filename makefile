ifeq ($(strip $(DEVKITPRO)),)
$(error "Please set DEVKITPRO in your environment. export DEVKITPRO=/opt/devkitpro")
endif

include $(DEVKITPRO)/wut/share/wut.mk

export TARGET      := $(notdir $(CURDIR))
export BUILD       := build
export SOURCES     := src
export DATA        := data

export INCLUDES    := include $(BUILD)

export LIBDIRS     := $(WUT_ROOT)/lib
export LIBS        := -lwups -lwut -lm

# WUPS プラグイン (.wps) を生成するためのフラグ（環境に合わせて調整）
export WUPS_FLAGS  := -Wl,--wrap=VPADRead

# コンパイルフラグ
export CFLAGS      := -O2 -Wall -Wextra $(WUT_CFLAGS)
export CXXFLAGS    := $(CFLAGS) -std=gnu++17 $(WUT_CXXFLAGS)
export ASFLAGS     := $(WUT_ASFLAGS)
export LDFLAGS     := $(WUT_LDFLAGS) $(WUPS_FLAGS)

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT      := $(CURDIR)/$(TARGET)
export VPATH       := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
                      $(foreach dir,$(DATA),$(CURDIR)/$(dir))

CFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES    := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
SFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))

export OFILES_BIN  := $(addsuffix .bin,$(notdir $(wildcard $(DATA)/*)))
export OFILES_SRC  := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(SFILES:.s=.o)
export OFILES      := $(OFILES_SRC) $(OFILES_BIN)

.PHONY: all clean wps

all: wps

wps: $(OUTPUT).wps

$(OUTPUT).wps: $(OUTPUT).elf
	@echo "Packaging WUPS plugin -> $@"
	@wups-elf2wps $< $@ 2>/dev/null || cp $< $@

$(OUTPUT).elf: $(OFILES)
	@$(CXX) $(LDFLAGS) $(OFILES) $(LIBDIRS) $(LIBS) -o $@

clean:
	@echo "Cleaning $(BUILD)..."
	@rm -rf $(BUILD) $(OUTPUT).elf $(OUTPUT).wps

else

$(OFILES_SRC):
	@$(MAKE) -f $(CURDIR)/Makefile $(BUILD)/$@

$(BUILD)/%.o: %.cpp
	@mkdir -p $(dir $@)
	@echo "CXX $<"
	@$(CXX) $(CXXFLAGS) -I$(CURDIR)/include -I$(CURDIR)/$(BUILD) -c $< -o $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	@echo "CC $<"
	@$(CC) $(CFLAGS) -I$(CURDIR)/include -I$(CURDIR)/$(BUILD) -c $< -o $@

$(BUILD)/%.o: %.s
	@mkdir -p $(dir $@)
	@echo "AS $<"
	@$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/%.bin: %
	@mkdir -p $(dir $@)
	@echo "BIN $<"
	@$(OBJCOPY) -I binary -O elf32-powerpc -B powerpc:common $< $@

endif
