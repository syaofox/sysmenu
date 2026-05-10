# See LICENSE file for copyright and license details.
include config.mk

all: sysmenu

sysmenu: sysmenu.c config.h
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

config.h:
	cp config.def.h $@

clean:
	rm -f sysmenu config.h

install: all
	mkdir -p $(DESTDIR)$(PREFIX)/bin
	cp -f sysmenu $(DESTDIR)$(PREFIX)/bin
	chmod 755 $(DESTDIR)$(PREFIX)/bin/sysmenu

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/sysmenu

dist: clean
	mkdir -p sysmenu-$(VERSION)
	cp -f LICENSE Makefile config.mk config.def.h sysmenu.c sysmenu-$(VERSION)
	tar -cf sysmenu-$(VERSION).tar sysmenu-$(VERSION)
	gzip sysmenu-$(VERSION).tar
	rm -rf sysmenu-$(VERSION)

.PHONY: all clean install uninstall dist
