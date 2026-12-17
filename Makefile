CFLAGS  = -O2 -Wall -Wextra $(shell pkg-config --cflags x11 xft xinerama lua5.4 fontconfig)
# below one line is feed to archlinux
CFLAGS  += -I /usr/include/freetype2/
LIBS    = $(shell pkg-config --libs x11 xft xinerama lua5.4 fontconfig xrender) -lm
# below one line is feed to archlinux
LIBS    += -lXinerama -llua -lXft -lX11 -lXrender -lXrandr -lfontconfig

dmenu: main.c config.h
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)
