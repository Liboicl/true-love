# SPDX-License-Identifier: GPL-2.0-or-later

WINDOWS_DEPS ?= $(CURDIR)/win64-deps
CROSS_COMPILE ?= x86_64-w64-mingw32-

ifeq ($(origin CC),default)
    CC := $(CROSS_COMPILE)gcc
endif

HAVE_FONTCONFIG := 0
EXEEXT := .exe

PKG_CONFIG := env PKG_CONFIG_PATH= \
    PKG_CONFIG_LIBDIR="$(WINDOWS_DEPS)/lib/pkgconfig" \
    pkg-config

FONT_SYSTEM_SOURCE := font_system_windows.c

include mk/desktop.mk

LDLIBS += -ladvapi32

RUNTIME_DLLS := $(WINDOWS_DEPS)/bin/SDL2.dll

ifeq ($(CONFIG),debug)
    LDFLAGS += -mconsole
endif