# sysmenu version
VERSION = 1.0

# paths
PREFIX = /usr/local
X11INC = /usr/X11R6/include
X11LIB = /usr/X11R6/lib
FREETYPEINC = /usr/include/freetype2

# Xft (X FreeType)
XFTINC = -I$(FREETYPEINC) -I$(X11INC)/X11/Xft
XFTLIB = -lXft -lfontconfig

# includes and libs
INCS = -I$(X11INC) $(XFTINC)
LIBS = -L$(X11LIB) -lX11 $(XFTLIB)

CPPFLAGS = -D_DEFAULT_SOURCE -D_BSD_SOURCE -D_XOPEN_SOURCE=700L -DVERSION=\"$(VERSION)\"
CFLAGS   = -std=c99 -pedantic -Wall -Os $(INCS) $(CPPFLAGS)
LDFLAGS  = -s $(LIBS)
CC       = cc
