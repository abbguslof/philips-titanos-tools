# libWPEBackend-titan
#   make         cross-compile build/libWPEBackend-titan.so for the TV (Buildroot 2023.02)
#   make check   build libwpe 1.14.0 and the backend for this host, run the backend, input and
#                Home-hook tests (needs meson, ninja, node and the host's GLib headers)
# Buildroot output directory of the WPE build (see tools/wpe-build on the
# tpn256e-wpe-buildroot branch), e.g. make BR=/path/to/buildroot-2023.02/output
BR         ?= $(error set BR to the Buildroot output directory)
CROSS      ?= $(BR)/host/bin/arm-buildroot-linux-gnueabihf-
CROSS_PKG  ?= $(BR)/host/bin/pkg-config
LIBWPE_SRC ?= $(BR)/build/libwpe-1.14.0

SRC  = wpebackend-titan.c
WARN = -Wall -Wextra -Wno-unused-parameter
# The backend never looks inside EGL's native types; this keeps X11 headers out.
DEFS = -DEGL_NO_PLATFORM_SPECIFIC_TYPES

all: build/libWPEBackend-titan.so build/nam-keydump

# Remote-control probe for the TV (see input/nam-keydump.c). Needs only libc;
# libnam/libnpc are loaded at run time from the board.
build/nam-keydump: input/nam-keydump.c input/namkeys.c input/titan-keymap.c input/namkeys.h input/titan-keymap.h | build
	$(CROSS)gcc -std=gnu11 -O2 -g $(WARN) $(DEFS) $$($(CROSS_PKG) --cflags-only-I wpe-1.0) \
	  -o $@ input/nam-keydump.c input/namkeys.c input/titan-keymap.c -ldl -lpthread

build/libWPEBackend-titan.so: $(SRC) | build
	$(CROSS)gcc -std=gnu11 -O2 -g $(WARN) $(DEFS) -fPIC -fvisibility=hidden -shared \
	  -Wl,-soname,libWPEBackend-titan.so -Wl,--no-undefined -Wl,--as-needed \
	  $$($(CROSS_PKG) --cflags wpe-1.0 glib-2.0) -o $@ $(SRC) \
	  $$($(CROSS_PKG) --libs wpe-1.0 glib-2.0)

HOST_WPE   = $(CURDIR)/build-host/libwpe
HOST_PC    = PKG_CONFIG_PATH=$(HOST_WPE)/lib/pkgconfig pkg-config
HOST_FLAGS = -std=gnu11 -O1 -g $(WARN) $(DEFS) -fsanitize=address,undefined -fno-omit-frame-pointer

$(HOST_WPE)/lib/libwpe-1.0.so: | build-host
	meson setup build-host/libwpe-build $(LIBWPE_SRC) --prefix=$(HOST_WPE) --libdir=lib -Dbuild-docs=false
	ninja -C build-host/libwpe-build install

build-host/libWPEBackend-titan.so: $(SRC) $(HOST_WPE)/lib/libwpe-1.0.so
	$(CC) $(HOST_FLAGS) -fPIC -fvisibility=hidden -shared -Wl,--no-undefined \
	  $$($(HOST_PC) --cflags wpe-1.0 glib-2.0) -o $@ $(SRC) \
	  $$($(HOST_PC) --libs wpe-1.0 glib-2.0)

build-host/test-backend: test/test-backend.c $(HOST_WPE)/lib/libwpe-1.0.so
	$(CC) $(HOST_FLAGS) $$($(HOST_PC) --cflags wpe-1.0 glib-2.0) -o $@ test/test-backend.c \
	  $$($(HOST_PC) --libs wpe-1.0 glib-2.0) -ldl -Wl,-rpath,$(HOST_WPE)/lib

INPUT_SRC = input/namkeys.c input/titan-keymap.c

build-host/fake-libnam.so: test/fake-libnam.c | build-host
	$(CC) $(HOST_FLAGS) -fPIC -shared -o $@ $< -lpthread

build-host/test-input: test/test-input.c $(INPUT_SRC) input/namkeys.h input/titan-keymap.h $(HOST_WPE)/lib/libwpe-1.0.so
	$(CC) $(HOST_FLAGS) $$($(HOST_PC) --cflags wpe-1.0) -o $@ test/test-input.c $(INPUT_SRC) -ldl -lpthread

check: build-host/libWPEBackend-titan.so build-host/test-backend build-host/fake-libnam.so build-host/test-input
	build-host/test-backend $(CURDIR)/build-host/libWPEBackend-titan.so
	build-host/test-input $(CURDIR)/build-host/fake-libnam.so
	node phi-hook/test-titan-home.js

build build-host:
	mkdir -p $@

clean:
	rm -rf build build-host/libWPEBackend-titan.so build-host/test-backend

.PHONY: all check clean
