PKG_CONFIG ?= pkg-config

HAVE_FONTCONFIG ?= 1
HAVE_MIDI ?= 1

PACKAGES := sdl2 freetype2

ifeq ($(HAVE_FONTCONFIG),1)
    PACKAGES += fontconfig
    CPPFLAGS += -DHAVE_FONTCONFIG
endif

ifeq ($(HAVE_MIDI),1)
    CPPFLAGS += -DHAVE_MIDI
endif

CPPFLAGS += $(shell $(PKG_CONFIG) --cflags $(PACKAGES))
LDLIBS += $(shell $(PKG_CONFIG) --libs $(PACKAGES))
LDLIBS += -lm
