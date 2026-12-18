MAKEFLAGS += -B
VERSION := $(shell cat VERSION 2>/dev/null)
# Prefer lua5.4; fall back to the generic lua.pc (e.g. lua5.5) when unavailable.
LUA_PKG ?= $(shell pkg-config --exists lua5.4 && echo lua5.4 || echo lua)

CFLAGS  = -O2 -Wall -Wextra -DDMENU_VERSION='"$(VERSION)"' $(shell pkg-config --cflags x11 xft xinerama $(LUA_PKG) fontconfig)
# below one line is feed to archlinux
CFLAGS  += -I /usr/include/freetype2/
LIBS    = $(shell pkg-config --libs x11 xft xinerama $(LUA_PKG) fontconfig xrender) -lm
# below one line is feed to archlinux
LIBS    += -lXinerama -llua -lXft -lX11 -lXrender -lXrandr -lfontconfig -lXpm -lXext

dmenu: main.c config.h VERSION
	$(CC) $(CFLAGS) -o $@ main.c config.h $(LIBS)

.PHONY: clean test
clean:
	rm -f dmenu

test: dmenu
	./test.sh
