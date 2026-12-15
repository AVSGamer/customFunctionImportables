CC          ?= gcc
MINGW_CC    ?= x86_64-w64-mingw32-gcc
CFLAGS      ?= -O2 -std=c99 -Wall -Wextra -pedantic
CPPFLAGS    ?= -DCURBY_USE_CURL
LDFLAGS     ?=
LDLIBS      ?= -lcurl

UNAME_S := $(shell uname -s 2>/dev/null || echo Unknown)
ifeq ($(UNAME_S),Darwin)
  SHARED_EXT := dylib
  SHARED_FLAGS := -dynamiclib -fPIC
else
  SHARED_EXT := so
  SHARED_FLAGS := -shared -fPIC
endif

LIB_TARGET  := libcurby.$(SHARED_EXT)
DLL_TARGET  := curby.dll
CLI_TARGET  := curby_cli
GEN_TARGET     := generate_mappings
GEN_WIN_TARGET := generate_mappings.exe

PREFIX      ?= /usr/local
INCLUDEDIR  ?= $(PREFIX)/include
LIBDIR      ?= $(PREFIX)/lib
BINDIR      ?= $(PREFIX)/bin

.PHONY: all lib cli dll gen gen-win no-curl test test-bash test-c test-live install clean help

all: $(LIB_TARGET) $(CLI_TARGET)

lib: $(LIB_TARGET)

cli: $(CLI_TARGET)

dll: $(DLL_TARGET)

$(LIB_TARGET): curby.c curby.h
	$(CC) $(CFLAGS) $(CPPFLAGS) $(SHARED_FLAGS) curby.c -o $@ $(LDFLAGS) $(LDLIBS)

$(CLI_TARGET): curby.c main.c curby.h
	$(CC) $(CFLAGS) $(CPPFLAGS) curby.c main.c -o $@ $(LDFLAGS) $(LDLIBS)

# Zero-dependency build (omits libcurl; uses curby_hash_password_from_payload)
no-curl: curby.c curby.h
	$(CC) $(CFLAGS) $(SHARED_FLAGS) curby.c -o $(LIB_TARGET)

# Windows DLL cross-compile target (requires MinGW-w64)
$(DLL_TARGET): curby.c curby.h
	$(MINGW_CC) $(CFLAGS) -DCURBY_BUILD_SHARED $(SHARED_FLAGS) curby.c -o $@

gen: $(GEN_TARGET)

gen-win: $(GEN_WIN_TARGET)

$(GEN_TARGET): generate_mappings.c
	$(CC) $(CFLAGS) generate_mappings.c -o $@

$(GEN_WIN_TARGET): generate_mappings.c
	$(MINGW_CC) $(CFLAGS) generate_mappings.c -o $@ -lbcrypt

test: test-bash test-c

test-bash:
	./test_suite.sh --impl bash

test-c: $(CLI_TARGET)
	./test_suite.sh --impl c --native-bin ./$(CLI_TARGET)

test-live: $(CLI_TARGET)
	./test_suite.sh --live --impl bash
	./test_suite.sh --live --impl c --native-bin ./$(CLI_TARGET)

install: $(LIB_TARGET) $(CLI_TARGET)
	install -d $(DESTDIR)$(INCLUDEDIR) $(DESTDIR)$(LIBDIR) $(DESTDIR)$(BINDIR)
	install -m 0644 curby.h $(DESTDIR)$(INCLUDEDIR)/curby.h
	install -m 0755 $(LIB_TARGET) $(DESTDIR)$(LIBDIR)/$(LIB_TARGET)
	install -m 0755 $(CLI_TARGET) $(DESTDIR)$(BINDIR)/$(CLI_TARGET)

clean:
	rm -f libcurby.so libcurby.dylib $(DLL_TARGET) $(CLI_TARGET) $(GEN_TARGET) $(GEN_WIN_TARGET) *.o

help:
	@echo "CURBy Hasher Build Targets:"
	@echo "  make            - Build shared library ($(LIB_TARGET)) and CLI ($(CLI_TARGET))"
	@echo "  make lib        - Build shared library ($(LIB_TARGET)) only"
	@echo "  make cli        - Build standalone CLI binary ($(CLI_TARGET)) only"
	@echo "  make no-curl    - Build zero-dependency $(LIB_TARGET) without libcurl"
	@echo "  make dll        - Cross-compile Windows $(DLL_TARGET) via MinGW"
	@echo "  make gen        - Build standalone C99 mapping generator ($(GEN_TARGET))"
	@echo "  make gen-win    - Cross-compile Windows $(GEN_WIN_TARGET) via MinGW"
	@echo "  make test       - Run offline test suites for both Bash and C"
	@echo "  make test-live  - Run full offline + live network suites for Bash and C"
	@echo "  make install    - Install headers, library, and CLI to $(PREFIX)"
	@echo "  make clean      - Remove build artifacts"
