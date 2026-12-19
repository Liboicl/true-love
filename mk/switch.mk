ifeq ($(strip $(DEVKITPRO)),)
    $(error DEVKITPRO is not set)
endif

DEVKITA64 ?= $(DEVKITPRO)/devkitA64
CROSS_COMPILE ?= $(DEVKITA64)/bin/aarch64-none-elf-

ifeq ($(origin CC),default)
    CC := $(CROSS_COMPILE)gcc
endif

PORTLIBS := $(DEVKITPRO)/portlibs/switch
LIBNX := $(DEVKITPRO)/libnx

HAVE_FONTCONFIG := 0
FONT_SYSTEM_SOURCE := font_system_none.c

EXEEXT := .elf

PKG_CONFIG := env PKG_CONFIG_PATH= \
    PKG_CONFIG_LIBDIR="$(PORTLIBS)/lib/pkgconfig" pkg-config

ARCH := -march=armv8-a+crc+crypto \
        -mtune=cortex-a57 \
        -mtp=soft \
        -fPIE \
        -ftls-model=local-exec

CPPFLAGS += -D__SWITCH__
CPPFLAGS += $(shell $(PKG_CONFIG) --cflags sdl2 freetype2)

ifeq ($(HAVE_MIDI),1)
    CPPFLAGS += -DHAVE_MIDI
endif

CFLAGS += $(ARCH)

LDFLAGS += $(ARCH)
LDFLAGS += -specs=$(LIBNX)/switch.specs
LDFLAGS += -L$(LIBNX)/lib

LDLIBS += -Wl,--start-group
LDLIBS += $(shell $(PKG_CONFIG) --static --libs sdl2 freetype2)
LDLIBS += -lnx
LDLIBS += -Wl,--end-group

GAME_SOURCES += $(FONT_SYSTEM_SOURCE)

ELF2NRO := $(DEVKITPRO)/tools/bin/elf2nro