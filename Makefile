DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM

PREFIX := arm-none-eabi-
CC := $(DEVKITARM)/bin/$(PREFIX)gcc
LD := $(CC)
OBJCOPY := $(DEVKITARM)/bin/$(PREFIX)objcopy

TARGET := magician_boa
BUILD := build
SOURCES := source

ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
INCLUDES := -I$(DEVKITPRO)/libctru/include -I$(DEVKITPRO)/portlibs/3ds/include -I$(SOURCES)
CFLAGS := -g -Wall -O2 -ffunction-sections -fdata-sections $(ARCH) $(INCLUDES) -D__3DS__

SPECS_FILE := $(firstword $(wildcard $(DEVKITPRO)/devkitARM/arm-none-eabi/lib/3ds.specs $(DEVKITPRO)/libctru/3ds.specs $(DEVKITPRO)/devkitpro-pkgbuild/3ds.specs))
ifneq ($(SPECS_FILE),)
  SPECS_FLAG := -specs=$(SPECS_FILE)
else
  SPECS_FLAG :=
endif

LDFLAGS := $(SPECS_FLAG) -g $(ARCH) -Wl,-Map,$(TARGET).map -Wl,--gc-sections
LIBDIRS := -L$(DEVKITPRO)/libctru/lib -L$(DEVKITPRO)/portlibs/3ds/lib
LIBS := -lcitro2d -lcitro3d -lctru -lm

C_SOURCES := $(wildcard $(SOURCES)/*.c)
OBJECTS := $(patsubst $(SOURCES)/%.c,$(BUILD)/%.o,$(C_SOURCES))

.PHONY: all clean

all: $(TARGET).3dsx

$(TARGET).3dsx: $(TARGET).elf
	@mkdir -p $(dir $@)
	$(DEVKITPRO)/tools/bin/3dsxtool $< $@

$(TARGET).elf: $(OBJECTS)
	$(LD) $(LDFLAGS) $(OBJECTS) $(LIBDIRS) $(LIBS) -o $@

$(BUILD)/%.o: $(SOURCES)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).3dsx $(TARGET).map
