.DEFAULT_GOAL := all

CC ?= cc

PLATFORM ?= linux
CONFIG ?= release

TARGET ?= truelove
BUILD_ROOT ?= build

HAVE_FONTCONFIG ?= 1
HAVE_MIDI ?= 1

include mk/sources.mk
include mk/$(PLATFORM).mk

BUILD_DIR := $(BUILD_ROOT)/$(PLATFORM)/$(CONFIG)/fc$(HAVE_FONTCONFIG)-midi$(HAVE_MIDI)

CFLAGS += -std=c99 -Wall -Wextra -Wpedantic

ifeq ($(CONFIG),release)
    CFLAGS += -O2
else ifeq ($(CONFIG),debug)
    CPPFLAGS += -DTL_DEBUG
    CFLAGS += -O0 -g3
else ifeq ($(CONFIG),sanitize)
    CFLAGS += -O1 -g3
    CFLAGS += -fsanitize=address,undefined
    CFLAGS += -fno-omit-frame-pointer
    LDFLAGS += -fsanitize=address,undefined
else
    $(error Unknown build configuration: $(CONFIG))
endif

OBJECTS := $(addprefix $(BUILD_DIR)/,$(GAME_SOURCES:.c=.o))
DEPS := $(OBJECTS:.o=.d)

BINARY := $(BUILD_DIR)/$(TARGET)$(EXEEXT)

ifeq ($(PLATFORM),switch)
    NRO := $(BUILD_DIR)/$(TARGET).nro
endif

.PHONY: all release debug sanitize clean run windows linux switch

all: $(BINARY) $(addprefix $(BUILD_DIR)/,$(notdir $(RUNTIME_DLLS))) $(NRO)

$(BUILD_DIR)/%.dll: $(WINDOWS_DEPS)/bin/%.dll
	@mkdir -p $(dir $@)
	cp $< $@

release:
	$(MAKE) CONFIG=release all

debug:
	$(MAKE) CONFIG=debug all

sanitize:
	$(MAKE) CONFIG=sanitize all

linux:
	$(MAKE) PLATFORM=linux all

windows:
	$(MAKE) PLATFORM=windows all

switch:
	$(MAKE) PLATFORM=switch all

$(BINARY): $(OBJECTS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

ifeq ($(PLATFORM),switch)
$(NRO): $(BINARY)
	$(ELF2NRO) $< $@
endif

$(BUILD_DIR)/%.o: %.c Makefile $(wildcard mk/*.mk)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -MMD -MP -c $< -o $@

run: $(BINARY)
	$(BINARY) $(ARGS)

clean:
	rm -rf $(BUILD_ROOT)

-include $(DEPS)
