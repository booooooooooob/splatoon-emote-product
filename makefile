DEVKITPPC ?= /opt/devkitpro/devkitPPC
PREFIX    := $(DEVKITPPC)/bin/powerpc-eabi-

WUPS_ROOT ?= /opt/devkitpro/wups
WUPS_INC  := $(WUPS_ROOT)/include
WUPS_LIB  := $(WUPS_ROOT)/lib

CC        := $(PREFIX)gcc
CXX       := $(PREFIX)g++
OBJCOPY   := $(PREFIX)objcopy

TARGET    := silverlight_lhold
BUILD_DIR := build
SRC_DIR   := src
INC_DIR   := include

SRCS      := $(wildcard $(SRC_DIR)/*.cpp) $(wildcard $(SRC_DIR)/*.c)
OBJS      := $(patsubst $(SRC_DIR)/%,$(BUILD_DIR)/%.o,$(SRCS))

CFLAGS    := -O2 -Wall -Wextra -I$(INC_DIR) -I$(WUPS_INC)
CXXFLAGS  := $(CFLAGS) -std=gnu++17
LDFLAGS   := -nostdlib -L$(WUPS_LIB)
LDLIBS    := -lwups

.PHONY: all clean

all: $(TARGET).wps

$(BUILD_DIR)/%.cpp.o: $(SRC_DIR)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR)/%.c.o: $(SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(CXX) $(LDFLAGS) $(OBJS) $(LDLIBS) -o $@

# WUPS 0.9.1 の仕様・配布ツールに合わせて .wps 生成コマンドを調整してください
$(TARGET).wps: $(TARGET).elf
	cp $< $@

clean:
	rm -rf $(BUILD_DIR) $(TARGET).elf $(TARGET).wps
