CORE_SOURCES := \
    archive.c \
    config.c \
    mrs.c \
    dat.c \
    canvas.c \
    graphics.c \
    text_table.c \
    animation.c \
    save.c \
    end.c \
    path.c \
    log.c \
    vm.c

SERVICE_SOURCES := \
    font.c \
    audio.c \
    midi.c \
    renderer.c

APP_SOURCES := \
    vm_run.c

GAME_SOURCES := \
    $(CORE_SOURCES) \
    $(SERVICE_SOURCES) \
    $(APP_SOURCES)
