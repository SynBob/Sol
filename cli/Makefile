# The terminal version of Sol, for macOS, Linux and other Unix systems.
#   sudo make install                    installs for everyone, in /usr/local
#   make install PREFIX=$HOME/.local     installs for you alone, with no password
#   make uninstall                       with the same PREFIX and sudo as before
#   make                                 only builds, in ../build/cli
PREFIX ?= /usr/local
CC ?= cc
CFLAGS ?= -O2 -Wall
OUT = ../build/cli

$(OUT)/sol: sol.c ../sky.h ../astronomy.c ../astronomy.h $(OUT)/prefix
	$(CC) $(CFLAGS) -I.. -DCITIES='"$(PREFIX)/share/sol/cities.txt"' -o $@ sol.c ../astronomy.c -lm

# The program knows where its city list is installed, so it's built again if that changes.
$(OUT)/prefix: always
	@mkdir -p $(OUT)
	@echo "$(PREFIX)" | cmp -s - $@ || echo "$(PREFIX)" > $@

install: $(OUT)/sol
	mkdir -p "$(DESTDIR)$(PREFIX)/bin" "$(DESTDIR)$(PREFIX)/share/sol"
	install -m 755 $(OUT)/sol "$(DESTDIR)$(PREFIX)/bin/sol"
	install -m 644 ../cities.txt "$(DESTDIR)$(PREFIX)/share/sol/cities.txt"

uninstall:
	rm -f "$(DESTDIR)$(PREFIX)/bin/sol" "$(DESTDIR)$(PREFIX)/share/sol/cities.txt"
	-rmdir "$(DESTDIR)$(PREFIX)/share/sol"

always:
.PHONY: always install uninstall
