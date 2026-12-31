ifeq ($(strip $(DEVKITARM)),)
$(error "Please set DEVKITARM in your environment. export DEVKITARM=<path to>/devkitARM")
endif

DEVKITPRO ?= /opt/devkitpro
CTRULIB   ?= $(DEVKITPRO)/libctru

# Detect libctru include directory across common devkitPro container layouts
CTRU_INC := $(firstword $(wildcard \
	$(CTRULIB)/include \
	$(DEVKITPRO)/libctru/include \
	/opt/devkitpro/libctru/include \
	/usr/local/devkitpro/libctru/include))

CTRU_LIB := $(firstword $(wildcard \
	$(CTRULIB)/lib \
	$(DEVKITPRO)/libctru/lib \
	/opt/devkitpro/libctru/lib \
	/usr/local/devkitpro/libctru/lib))

-include $(DEVKITARM)/base_rules

TARGET      := magician_boa
BUILD       := build
SOURCES     := source
DATA        := data
INCLUDES    := include source $(CTRU_INC) $(DEVKITPRO)/portlibs/3ds/include

ARCH        := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS      := -g -Wall -Wextra -O2 -mword-relocations $(ARCH) $(foreach dir,$(INCLUDES),$(if $(dir),-I$(dir),)) -D__3DS__
CXXFLAGS    := $(CFLAGS) -fno-rtti -fno-exceptions
ASFLAGS     := -g $(ARCH)
LDFLAGS     := -specs=3dsx.specs -g $(ARCH) $(if $(CTRU_LIB),-L$(CTRU_LIB),) -L$(DEVKITPRO)/portlibs/3ds/lib
LIBS        := -lcitro2d -lcitro3d -lndsp -lctru -lm

CFILES      := $(wildcard $(SOURCES)/*.c)
OFILES      := $(patsubst $(SOURCES)/%.c,$(BUILD)/%.o,$(CFILES))

.PHONY: all clean debug-paths

all: $(TARGET).3dsx

debug-paths:
	@echo "DEVKITARM=$(DEVKITARM)"
	@echo "DEVKITPRO=$(DEVKITPRO)"
	@echo "CTRULIB=$(CTRULIB)"
	@echo "CTRU_INC=$(CTRU_INC)"
	@echo "CTRU_LIB=$(CTRU_LIB)"
	@find /opt/devkitpro -maxdepth 3 -name "3ds.h" 2>/dev/null || true

$(TARGET).3dsx: $(BUILD)/$(TARGET).elf
	@3dsxtool $< $@

$(BUILD)/$(TARGET).elf: $(OFILES)
	@mkdir -p $(@D)
	@$(CC) $(LDFLAGS) $(OFILES) $(LIBS) -o $@

$(BUILD)/%.o: $(SOURCES)/%.c
	@mkdir -p $(@D)
	@echo "CC $<"
	@$(CC) $(CFLAGS) -c $< -o $@

clean:
	@rm -rf $(BUILD) $(TARGET).3dsx
