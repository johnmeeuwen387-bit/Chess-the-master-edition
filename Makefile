# devkitPro/devkitARM project Makefile
# Build with: make

TARGET      := magician_boa
BUILD       := build
SOURCES     := source
INCLUDES    := source

CC          ?= arm-none-eabi-gcc
STRIP       ?= arm-none-eabi-strip
3DSXTOOL    ?= 3dsxtool

# libctru supplies 3DS system services. citro2d/citro3d are listed for
# extension compatibility; this implementation renders with libctru console.
LIBS        := -lcitro2d -lcitro3d -lctru

CFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
OBJS        := $(addprefix $(BUILD)/,$(CFILES:.c=.o))

ARCH        := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS      := -g -Wall -Wextra -Werror -O2 -mword-relocations -ffunction-sections \
               -fdata-sections $(ARCH) -D_3DS
CFLAGS      += $(foreach dir,$(INCLUDES),-I$(dir))
LDFLAGS     := -specs=3dsx.specs -g $(ARCH) -Wl,-Map,$(TARGET).map \
               -Wl,--gc-sections

.PHONY: all clean

all: $(TARGET).3dsx

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) $(LIBS) -o $@
	$(STRIP) $@

$(TARGET).3dsx: $(TARGET).elf
	$(3DSXTOOL) $< $@

$(BUILD)/%.o: $(SOURCES)/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	@mkdir -p $@

clean:
	@rm -rf $(BUILD) $(TARGET).elf $(TARGET).3dsx $(TARGET).map
