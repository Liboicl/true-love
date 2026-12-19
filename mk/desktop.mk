PKG_CONFIG ?= pkg-config

HAVE_FONTCONFIG ?= 1
HAVE_MIDI ?= 1

PACKAGES := sdl2 freetype2

ifeq ($(HAVE_FONTCONFIG),1)
    PACKAGES += fontconfig
    CPPFLAGS += -DHAVE_FONTCONFIG
    FONT_SYSTEM_SOURCE ?= font_system_fontconfig.c
else
    FONT_SYSTEM_SOURCE ?= font_system_none.c
endif

GAME_SOURCES += $(FONT_SYSTEM_SOURCE)

ifeq ($(HAVE_MIDI),1)
    CPPFLAGS += -DHAVE_MIDI
endif

CPPFLAGS += $(shell $(PKG_CONFIG) --cflags $(PACKAGES))
LDLIBS += $(shell $(PKG_CONFIG) --libs $(PACKAGES))
LDLIBS += -lm
