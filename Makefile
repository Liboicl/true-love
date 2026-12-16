CC ?= cc
CFLAGS ?= -O2 -std=c99 -Wall -Wextra -Wpedantic

all: mrs_test archive_test

mrs_test: mrs.o mrs_test.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

mrs.o mrs_test.o: mrs.h

archive_test: archive.o archive_test.o
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

archive.o archive_test.o: archive.h

clean:
	rm -f mrs_test mrs.o mrs_test.o

.PHONY: all clean
