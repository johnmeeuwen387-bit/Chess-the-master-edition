DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
TOOLCHAIN_BIN := $(DEVKITARM)/bin

PREFIX := arm-none-eabi-
CC := $(TOOLCHAIN_BIN)/$(PREFIX)gcc
CXX := $(TOOLCHAIN_BIN)/$(PREFIX)g++
LD := $(CC)
OBJCOPY := $(TOOLCHAIN_BIN)/$(PREFIX)objcopy
3DSXTOOL := $(DEVKITPRO)/tools/bin/3dsxtool

TARGET := magician_boa
BUILD := build
SOURCES := source
DATA := data
SMDH := $(BUILD)/$(TARGET).smdh

# Optional metadata (override in env or Makefile if desired)
APP_TITLE ?= Magician & Boa
APP_AUTHOR ?= LinkHub Chess Studio
APP_DESCRIPTION ?= 3DS Homebrew Chess Studio
APP_ICON ?=

ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
SPECS := -specs=3dsx.specs

INCLUDES := -I$(BUILD) -I$(SOURCES) -I$(DEVKITPRO)/libctru/include -I$(DEVKITPRO)/portlibs/3ds/include
CFLAGS := -g -Wall -Wextra -O2 -ffunction-sections -fdata-sections $(ARCH) $(INCLUDES) -D__3DS__
CXXFLAGS := $(CFLAGS) -fno-rtti -fno-exceptions -std=gnu++17

# --start-group / --end-group prevents circular archive/library order errors in ld
LIBDIRS := -L$(DEVKITPRO)/libctru/lib -L$(DEVKITPRO)/portlibs/3ds/lib
LIBS := -Wl,--start-group -lcitro2d -lcitro3d -lctru -lm -Wl,--end-group

# Support nested subdirectories under source/ (both .c and .cpp)
C_SOURCES := $(shell find $(SOURCES) -type f -name '*.c' 2>/dev/null | sort)
CPP_SOURCES := $(shell find $(SOURCES) -type f -name '*.cpp' 2>/dev/null | sort)
OBJECTS := $(patsubst $(SOURCES)/%.c,$(BUILD)/%.o,$(C_SOURCES)) \
           $(patsubst $(SOURCES)/%.cpp,$(BUILD)/%.o,$(CPP_SOURCES))

# Note: keep -Wl,-Map and --gc-sections paired with 3dsx.specs
LDFLAGS := $(SPECS) -g $(ARCH) -Wl,-Map,$(TARGET).map -Wl,--gc-sections

# Link with g++ if any C++ sources exist, otherwise gcc
LINKER := $(if $(strip $(CPP_SOURCES)),$(CXX),$(CC))

.PHONY: all clean smdh

all: $(TARGET).3dsx

$(TARGET).3dsx: $(TARGET).elf
	@mkdir -p $(dir $@)
	@if [ -f "$(SMDH)" ]; then \
		$(3DSXTOOL) $< $@ --smdh=$(SMDH); \
	else \
		$(3DSXTOOL) $< $@; \
	fi

$(TARGET).elf: $(OBJECTS)
	$(LINKER) $(LDFLAGS) $(OBJECTS) $(LIBDIRS) $(LIBS) -o $@

$(BUILD)/%.o: $(SOURCES)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/%.o: $(SOURCES)/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -c $< -o $@

smdh: $(SMDH)

$(SMDH):
	@mkdir -p $(dir $@)
	@if [ -x "$(DEVKITPRO)/tools/bin/smdhtool" ]; then \
		if [ -n "$(APP_ICON)" ] && [ -f "$(APP_ICON)" ]; then \
			$(DEVKITPRO)/tools/bin/smdhtool --create "$(APP_TITLE)" "$(APP_DESCRIPTION)" "$(APP_AUTHOR)" "$(APP_ICON)" $@; \
		fi; \
	fi

-include $(OBJECTS:.o=.d)

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).3dsx $(TARGET).map
