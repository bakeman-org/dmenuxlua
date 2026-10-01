CFLAGS  = -O2 -Wall -Wextra $(shell pkg-config --cflags x11 xft xinerama lua5.4 fontconfig)
LIBS    = $(shell pkg-config --libs x11 xft xinerama lua5.4 fontconfig xrender) -lm 

dmenu: main.c config.h
	$(CC) $(CFLAGS) -o $@ $^ $(LIBS)