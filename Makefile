# SPDX-License-Identifier: BSD-2-Clause
# SPDX-FileCopyrightText: 2026 Neil Rackett

#
# xpad is consumed by copying src/xpad.h and src/xpad.c into a port, and
# src/xpad_provider.c as well if it publishes rather than reads. This
# Makefile deliberately builds no library. It exists to prove the
# reference implementation still compiles for the ST, and to run the ABI
# assertions on the host.
#
# ./verify.sh runs every test there is. It has to be a script rather
# than a target because the ST builds need the container and Hatari must
# not run inside it. The individual targets, when you want just one:
#
#   make                               host tests, no toolchain
#   make test-devops                   the DevOps workstation tool, Python
#   STCMD_NO_TTY=1 stcmd make check    compile for the ST, warnings fatal
#   STCMD_NO_TTY=1 stcmd make st       link everything that runs on an ST
#   make hatari                        ABI assertions on an emulated ST
#   make hatari-joystick               joystick driver self test
#   make hatari-joymouse               joystick and mouse driver self test
#   make hatari-keyboard               keyboard driver self test
#   make hatari-stepad                 STE joypad driver self test
#   make hatari-devops                 DevOps driver against the tool's image
#   make hatari-view                   viewer against its demo provider
#   make hatari-xpong                  the example game plays itself
#   make hatari-integration            drivers from AUTO, viewer reads them
#

# The warnings policy applies to both builds. Keep it in one place so
# tightening the ST build cannot quietly leave the host build looser.
WARNINGS    = -Wall -Wextra -Werror

CC          = m68k-atari-mint-gcc
AS          = m68k-atari-mint-as
VASM        = vasmm68k_mot
CFLAGS      = $(WARNINGS) -O2 -fomit-frame-pointer -m68000

# Drivers and anything resident link libcmini rather than mintlib, and
# print with Cconws rather than printf, because a TSR keeps every byte
# it links. Under EmuTOS, XPADJOY cost 202,798 bytes of free RAM with
# mintlib and took 260,130 off the largest free block, because it left
# a hole besides. It now costs 6,746, and the others moved alike.
# XPADDEV exits, but it is a driver and is built like one. Self tests
# link what the program they test links. crt0.o goes first because TOS
# starts a program at the first byte of its text. The viewer and XPONG
# are an app and a game, where size matters less, so they link mintlib.
CMINI       = /freemint/libcmini
CMINIPRE    = -nostdlib -I$(CMINI)/include $(CMINI)/lib/crt0.o
CMINIPOST   = -L$(CMINI)/lib -lcmini -lgcc

HOSTCC      = cc
# -Itest supplies a stub <mint/osbind.h> so both halves build unmodified.
# The cast warnings are inherent to compiling code written for 32-bit
# pointers on an LP64 host; the affected functions are never called here.
HOSTCFLAGS  = $(WARNINGS) -O1 -std=c11 -Itest \
              -Wno-pointer-to-int-cast -Wno-int-to-pointer-cast

SRC         = src
DRIVERS     = $(SRC)/drivers
BUILD       = build
# What goes on a disk: the programs somebody runs, and the one config
# file one of them reads. Self tests, objects and host binaries stay in
# build, so this can be copied to a floppy as it stands.
DIST        = dist
TOOLS       = $(SRC)/tools

# test runs anywhere; check needs the cross toolchain. Default to the
# one a newcomer or a pre-commit hook can actually run.
.DEFAULT_GOAL := test

.PHONY: all check test test-devops inc inc-check examples st hatari hatari-joystick hatari-joymouse hatari-keyboard hatari-stepad hatari-devops hatari-view hatari-emu hatari-xpong hatari-integration drivers tools games clean

all: check test

# Compile the reference implementation with the ST toolchain. No link:
# there is no program here, only a translation unit that must be clean.
# test/abi.c is syntax checked too, so the frozen layout is asserted for
# the architecture the ABI is for and not only for the host.
# The worked assembly consumer has to keep assembling, or it is just a
# comment that looks like code. Uses the generated equates, so this also
# proves those are usable by an assembler and not merely well formed.
# Both dialects, because both are shipped and an unassembled example is
# just a comment that looks like code. -x makes an unresolved symbol an
# error, so this also proves every equate the example names exists.
$(BUILD)/xpadread.o: examples/asm/xpadread.s $(SRC)/xpad_gas.inc | $(BUILD)
	$(AS) -m68000 -I$(SRC) examples/asm/xpadread.s -o $@

$(BUILD)/xpadread_devpac.o: examples/asm/xpadread_devpac.s $(SRC)/xpad.inc | $(BUILD)
	$(VASM) -Faout -quiet -x -m68000 -devpac -I$(SRC) \
	    examples/asm/xpadread_devpac.s -o $@

examples: $(BUILD)/xpadread.o $(BUILD)/xpadread_devpac.o
	@echo "both assembly examples assemble, in both dialects"

check: examples | $(BUILD)
	$(CC) $(CFLAGS) -c $(SRC)/xpad.c -o $(BUILD)/xpad.o
	$(CC) $(CFLAGS) -c $(SRC)/xpad_provider.c -o $(BUILD)/xpad_provider.o
	$(CC) $(CFLAGS) -fsyntax-only test/abi.c
	@echo "both halves compile clean for m68000, ABI assertions hold there"

# Host build of the ABI assertions. Most of the file is static
# assertions, so a violation fails this compile rather than the run.
# Driver translation logic runs here too: it is pure logic, kept free of
# TOS dependencies precisely so it does not need the emulator.
test: | $(BUILD)
	$(HOSTCC) $(HOSTCFLAGS) test/abi.c $(SRC)/xpad.c $(SRC)/xpad_provider.c -o $(BUILD)/abi
	@$(BUILD)/abi
	@echo
	$(HOSTCC) $(HOSTCFLAGS) test/joystick.c -o $(BUILD)/joy
	@$(BUILD)/joy
	@echo
	$(HOSTCC) $(HOSTCFLAGS) test/joymouse.c -o $(BUILD)/joymouse
	@$(BUILD)/joymouse
	@echo
	$(HOSTCC) $(HOSTCFLAGS) test/keyboard.c -o $(BUILD)/key
	@$(BUILD)/key
	@echo
	$(HOSTCC) $(HOSTCFLAGS) test/stepad.c -o $(BUILD)/stepad
	@$(BUILD)/stepad
	@echo
	$(HOSTCC) $(HOSTCFLAGS) test/devops.c -o $(BUILD)/devops
	@$(BUILD)/devops
	@echo
	$(HOSTCC) $(HOSTCFLAGS) test/viewkeys.c -o $(BUILD)/viewkeys
	@$(BUILD)/viewkeys
	@echo
	$(HOSTCC) $(HOSTCFLAGS) test/joypkt.c -o $(BUILD)/joypkt
	@$(BUILD)/joypkt
	@echo
	$(HOSTCC) $(HOSTCFLAGS) test/xpong.c -o $(BUILD)/xpong
	@$(BUILD)/xpong
	@echo
	$(HOSTCC) $(HOSTCFLAGS) test/xinput.c -o $(BUILD)/xinput
	@$(BUILD)/xinput
	@echo
	@$(MAKE) --no-print-directory inc-check

# The assembler equates are generated from xpad.h, so they cannot be
# transcribed wrongly; this catches them being left stale after the
# header changes, which is the only way they can now go wrong.
$(BUILD)/geninc: $(TOOLS)/geninc.c $(SRC)/xpad.h | $(BUILD)
	$(HOSTCC) $(HOSTCFLAGS) $(TOOLS)/geninc.c -o $@

inc: $(BUILD)/geninc
	@$(BUILD)/geninc      > $(SRC)/xpad.inc
	@$(BUILD)/geninc -gas > $(SRC)/xpad_gas.inc
	@echo "regenerated $(SRC)/xpad.inc and $(SRC)/xpad_gas.inc"

inc-check: $(BUILD)/geninc
	@$(BUILD)/geninc      > $(BUILD)/xpad.inc.new
	@$(BUILD)/geninc -gas > $(BUILD)/xpad_gas.inc.new
	@if ! diff -q $(SRC)/xpad.inc $(BUILD)/xpad.inc.new >/dev/null || \
	    ! diff -q $(SRC)/xpad_gas.inc $(BUILD)/xpad_gas.inc.new >/dev/null; then \
		echo "the assembler equates are stale: run 'make inc'"; \
		diff -u $(SRC)/xpad.inc $(BUILD)/xpad.inc.new | head -20; \
		exit 1; \
	fi
	@echo "assembler equates match xpad.h"

# The ST build of the harness. No -Itest here: it must pick up the real
# <mint/osbind.h> and the real cookie jar at 0x5A0, not the host stubs.
$(BUILD)/ABI.TOS: test/abi.c $(SRC)/xpad.c $(SRC)/xpad_provider.c $(SRC)/xpad.h | $(BUILD)
	$(CC) $(CFLAGS) test/abi.c $(SRC)/xpad.c $(SRC)/xpad_provider.c -o $@

# Drivers are whole programs, not part of the library, so each gets its
# own directory: this one needs a joyvec trampoline the core never does.
JOYDIR = $(DRIVERS)/joystick
JOYSRC = $(JOYDIR)/joystick.c $(JOYDIR)/joyvec.s $(SRC)/xpad.c \
         $(SRC)/xpad_provider.c
JOYDEP = $(JOYSRC) $(JOYDIR)/translate.h $(SRC)/xpad.h

$(DIST)/XPADJOY.PRG: $(JOYDEP) | $(DIST)
	$(CC) $(CFLAGS) $(CMINIPRE) $(JOYSRC) $(CMINIPOST) -o $@

# The same source built to run its self test and exit. A separate binary
# because Hatari's --auto takes a path and no arguments, so the resident
# driver's -t flag is reachable by hand but not by the harness.
$(BUILD)/JOYTEST.TOS: $(JOYDEP) | $(BUILD)
	$(CC) $(CFLAGS) -DXPAD_SELFTEST $(CMINIPRE) $(JOYSRC) $(CMINIPOST) -o $@

# The joystick driver plus the left mouse button: its joyvec trampoline
# and translation are reused as they are, and only mousevec is new.
JMDIR  = $(DRIVERS)/joymouse
JMSRC  = $(JMDIR)/joymouse.c $(JMDIR)/mousevec.s $(JOYDIR)/joyvec.s \
         $(SRC)/xpad.c $(SRC)/xpad_provider.c
JMDEP  = $(JMSRC) $(JMDIR)/combine.h $(JOYDIR)/translate.h $(SRC)/xpad.h

$(DIST)/XPADJM.PRG: $(JMDEP) | $(DIST)
	$(CC) $(CFLAGS) $(CMINIPRE) $(JMSRC) $(CMINIPOST) -o $@

$(BUILD)/JMTEST.TOS: $(JMDEP) | $(BUILD)
	$(CC) $(CFLAGS) -DXPAD_SELFTEST $(CMINIPRE) $(JMSRC) $(CMINIPOST) -o $@

KEYDIR = $(DRIVERS)/keyboard
KEYSRC = $(KEYDIR)/keyboard.c $(KEYDIR)/kbdvec.s $(SRC)/xpad.c \
         $(SRC)/xpad_provider.c
KEYDEP = $(KEYSRC) $(KEYDIR)/keymap.h $(SRC)/xpad.h

$(DIST)/XPADKEY.PRG: $(KEYDEP) | $(DIST)
	$(CC) $(CFLAGS) $(CMINIPRE) $(KEYSRC) $(CMINIPOST) -o $@

$(BUILD)/KEYTEST.TOS: $(KEYDEP) | $(BUILD)
	$(CC) $(CFLAGS) -DXPAD_SELFTEST $(CMINIPRE) $(KEYSRC) $(CMINIPOST) -o $@

# The STE driver is the only one that polls, so it is the only one with
# an ETV hook: nothing calls a driver when a joypad button changes.
STEDIR = $(DRIVERS)/stepad
STESRC = $(STEDIR)/stepad.c $(STEDIR)/etv.s $(SRC)/xpad.c \
         $(SRC)/xpad_provider.c
STEDEP = $(STESRC) $(STEDIR)/decode.h $(SRC)/xpad.h

$(DIST)/XPADSTE.PRG: $(STEDEP) | $(DIST)
	$(CC) $(CFLAGS) $(CMINIPRE) $(STESRC) $(CMINIPOST) -o $@

$(BUILD)/STETEST.TOS: $(STEDEP) | $(BUILD)
	$(CC) $(CFLAGS) -DXPAD_SELFTEST $(CMINIPRE) $(STESRC) $(CMINIPOST) -o $@

# The DevOps driver only points the cookie at a block the workstation
# keeps in the cartridge, so it has no hook and no trampoline.
DEVDIR = $(DRIVERS)/devops
DEVSRC = $(DEVDIR)/devops.c $(SRC)/xpad.c $(SRC)/xpad_provider.c
DEVDEP = $(DEVSRC) $(DEVDIR)/locate.h $(SRC)/xpad.h

$(DIST)/XPADDEV.PRG: $(DEVDEP) | $(DIST)
	$(CC) $(CFLAGS) $(CMINIPRE) $(DEVSRC) $(CMINIPOST) -o $@

$(BUILD)/DEVTEST.TOS: $(DEVDEP) | $(BUILD)
	$(CC) $(CFLAGS) -DXPAD_SELFTEST $(CMINIPRE) $(DEVSRC) $(CMINIPOST) -o $@

# Its workstation half is Python, so its tests are kept out of the
# default goal, which needs nothing but a compiler.
test-devops:
	@python3 test/devops.py

# Standalone programs that link the core but are not part of it.
VIEWSRC = $(TOOLS)/xpadview.c $(SRC)/xpad.c $(SRC)/xpad_provider.c
VIEWDEP = $(VIEWSRC) $(SRC)/xpad.h

$(DIST)/XPADVIEW.PRG: $(VIEWDEP) | $(DIST)
	$(CC) $(CFLAGS) $(VIEWSRC) -o $@

$(BUILD)/VIEWTEST.TOS: $(VIEWDEP) | $(BUILD)
	$(CC) $(CFLAGS) -DXPAD_SELFTEST $(VIEWSRC) -o $@

# The consumer that turns any provider back into a joystick and a
# mouse. Resident like a driver, but it publishes nothing, so it lives
# with the tools rather than under drivers.
EMUSRC = $(TOOLS)/xpademu.c $(TOOLS)/emuetv.s $(SRC)/xpad.c \
         $(SRC)/xpad_provider.c
EMUDEP = $(EMUSRC) $(TOOLS)/joypkt.h $(SRC)/xpad.h

$(DIST)/XPADEMU.PRG: $(EMUDEP) | $(DIST)
	$(CC) $(CFLAGS) $(CMINIPRE) $(EMUSRC) $(CMINIPOST) -o $@

$(BUILD)/EMUTEST.TOS: $(EMUDEP) | $(BUILD)
	$(CC) $(CFLAGS) -DXPAD_SELFTEST $(CMINIPRE) $(EMUSRC) $(CMINIPOST) -o $@

$(DIST)/XPADEMU.CFG: $(TOOLS)/XPADEMU.CFG | $(DIST)
	cp $< $@

tools: $(DIST)/XPADVIEW.PRG $(DIST)/XPADEMU.PRG $(DIST)/XPADEMU.CFG
	@echo "built XPADVIEW.PRG and XPADEMU.PRG in $(DIST)"

# An example game. It links the provider half only for its demo
# provider: a game that just reads pads takes xpad.c alone. .TOS rather
# than .PRG because it takes the screen over, and the desktop hides the
# GEM mouse for a TOS program.
PONGDIR = examples/xpong
PONGSRC = $(PONGDIR)/xpong.c $(SRC)/xpad.c $(SRC)/xpad_provider.c
PONGDEP = $(PONGSRC) $(PONGDIR)/pong.h $(PONGDIR)/rumble.h $(SRC)/xpad.h

$(DIST)/XPONG.TOS: $(PONGDEP) | $(DIST)
	$(CC) $(CFLAGS) $(PONGSRC) -o $@

$(BUILD)/PONGTEST.TOS: $(PONGDEP) | $(BUILD)
	$(CC) $(CFLAGS) -DXPAD_SELFTEST $(PONGSRC) -o $@

# The other example games: one file each, on examples/common's input
# and Xpong's rumble, reading pads and nothing else, so they link
# xpad.c alone.
GAMEDEP = examples/common/xgame.h examples/common/xinput.h \
          $(PONGDIR)/rumble.h $(SRC)/xpad.h $(SRC)/xpad.c
GAMES   = $(DIST)/INVADERS.TOS $(DIST)/XROIDS.TOS $(DIST)/BREAKPAD.TOS \
          $(DIST)/LANDPAD.TOS $(DIST)/LAUNCHPD.TOS $(DIST)/XWINDER.TOS

$(DIST)/INVADERS.TOS: examples/invaders/invaders.c $(GAMEDEP) | $(DIST)
$(DIST)/XROIDS.TOS:   examples/xroids/xroids.c $(GAMEDEP) | $(DIST)
$(DIST)/BREAKPAD.TOS: examples/breakpad/breakpad.c $(GAMEDEP) | $(DIST)
$(DIST)/LANDPAD.TOS:  examples/landpad/landpad.c $(GAMEDEP) | $(DIST)
$(DIST)/LAUNCHPD.TOS: examples/launchpad/launchpad.c $(GAMEDEP) | $(DIST)
$(DIST)/XWINDER.TOS:  examples/xwinder/xwinder.c $(GAMEDEP) | $(DIST)

$(GAMES):
	$(CC) $(CFLAGS) $< $(SRC)/xpad.c -o $@

games: $(DIST)/XPONG.TOS $(GAMES)
	@echo "built the example games in $(DIST)"

# Every game in one file, for the release. Run on the host after the
# games are built, since the toolkit's container may have no zip. -X and
# -j keep it to the programs themselves, without folders or owners.
$(DIST)/GAMES.ZIP: $(DIST)/XPONG.TOS $(GAMES)
	rm -f $@
	zip -9 -X -j $@ $^

drivers: $(DIST)/XPADJOY.PRG $(DIST)/XPADJM.PRG $(DIST)/XPADKEY.PRG \
         $(DIST)/XPADSTE.PRG $(DIST)/XPADDEV.PRG
	@echo "built XPADJOY.PRG, XPADJM.PRG, XPADKEY.PRG, XPADSTE.PRG and XPADDEV.PRG in $(DIST)"

st: $(BUILD)/ABI.TOS $(DIST)/XPADJOY.PRG $(BUILD)/JOYTEST.TOS \
    $(DIST)/XPADJM.PRG $(BUILD)/JMTEST.TOS \
    $(DIST)/XPADKEY.PRG $(BUILD)/KEYTEST.TOS \
    $(DIST)/XPADSTE.PRG $(BUILD)/STETEST.TOS \
    $(DIST)/XPADDEV.PRG $(BUILD)/DEVTEST.TOS \
    $(DIST)/XPADVIEW.PRG $(BUILD)/VIEWTEST.TOS \
    $(DIST)/XPADEMU.PRG $(DIST)/XPADEMU.CFG $(BUILD)/EMUTEST.TOS \
    $(DIST)/XPONG.TOS $(BUILD)/PONGTEST.TOS $(GAMES)
	@echo "built the programs into $(DIST) and the self tests into $(BUILD)"
	@echo "run: make hatari / hatari-joystick / hatari-joymouse"
	@echo "     make hatari-keyboard"
	@echo "     make hatari-stepad / hatari-devops / hatari-view"
	@echo "     make hatari-xpong"

# Runs on the host, not in the container, since that is where Hatari is.
hatari:
	@python3 test/run-hatari.py $(BUILD)/ABI.TOS

# The joystick driver's self test on an emulated ST: it drives the real
# trampoline with fabricated packets and installs nothing.
hatari-joystick:
	@python3 test/run-hatari.py $(BUILD)/JOYTEST.TOS

# The joystick and mouse driver's self test, likewise, through both
# trampolines.
hatari-joymouse:
	@python3 test/run-hatari.py $(BUILD)/JMTEST.TOS

# The keyboard driver's self test, likewise.
hatari-keyboard:
	@python3 test/run-hatari.py $(BUILD)/KEYTEST.TOS

# The STE driver's self test. MACHINE=ste rather than the harness
# default, because the point of it is the enhanced ports: on a plain ST
# the machine gate refuses and the interesting half never runs. That the
# gate does refuse there is worth checking too, so run it both ways.
hatari-stepad:
	@MACHINE=ste python3 test/run-hatari.py $(BUILD)/STETEST.TOS

# The DevOps driver's self test reads an image of the area that
# xpaddev.py made, so the ST's own consumer code checks the tool's bytes.
# Made here on the host, since the tool is Python and the container is
# not promised to have it. The state set is what devops.c expects.
hatari-devops: | $(BUILD)
	@rm -f $(BUILD)/DEVOPS.IMG
	@python3 $(DEVDIR)/xpaddev.py --file $(BUILD)/DEVOPS.IMG init
	@python3 $(DEVDIR)/xpaddev.py --file $(BUILD)/DEVOPS.IMG \
	    set --pad 1 south start --lx 100 --ly -20 --lt 255
	@FILES=$(BUILD)/DEVOPS.IMG python3 test/run-hatari.py $(BUILD)/DEVTEST.TOS

# The viewer against its own demo provider: publishes a block, finds it
# through the cookie, reads it back and prints one frame.
hatari-view:
	@python3 test/run-hatari.py $(BUILD)/VIEWTEST.TOS

hatari-emu:
	@python3 test/run-hatari.py $(BUILD)/EMUTEST.TOS

# The game against its demo provider: a scripted session through the
# menus, a two player match and a match against the computer, checking
# each pad moved its paddle and was rumbled, and every motor stopped.
hatari-xpong:
	@python3 test/run-hatari.py $(BUILD)/PONGTEST.TOS

# End to end: a driver installed from AUTO, then a separate program
# finding it through the cookie jar and reading its pads. This is the
# only test where provider and consumer are different processes.
hatari-integration:
	@python3 test/run-hatari.py $(BUILD)/VIEWTEST.TOS $(DIST)/XPADJOY.PRG
	@echo
	@python3 test/run-hatari.py $(BUILD)/VIEWTEST.TOS $(DIST)/XPADJM.PRG
	@echo
	@python3 test/run-hatari.py $(BUILD)/VIEWTEST.TOS $(DIST)/XPADKEY.PRG

$(BUILD) $(DIST):
	@mkdir -p $@

clean:
	@rm -rf $(BUILD) $(DIST)
