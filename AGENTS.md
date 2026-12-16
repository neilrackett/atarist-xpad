# AGENTS.md

Guidance for AI coding agents working in `atarist-xpad`.

## What this is

A transport-neutral shared state block that exposes every button, stick
and trigger of a modern gamepad to native Atari ST software. A provider
publishes an `XPAD` block via the cookie jar; consumers poll it.

**This repo is primarily an interface, not an implementation.** Its value
comes from other people's code depending on the layout being stable.
Treat `src/xpad.h` as a published ABI, not as source you are free to tidy.

Read `README.md` and `docs/specification.md` before making changes.
The specification is the spec, the README is a short overview that
links into `docs/` for everything else, and this file only covers
working practices.

**Keep the README short.** It is what somebody reads first, often on a
phone: an overview, the providers, installation, the tools and where to
read more, in the house style of the author's other projects. Detail
belongs in `docs/`, and a new section there is linked from the README
rather than written into it.

**Keep the skill true.** `.claude/skills/xpad/SKILL.md` is the short
version for somebody using xpad from their own project, where this file
is never read. A change to the ABI, a provider rule or the build advice
is not finished until the skill says the same. It points into `docs/`
for detail rather than repeating it, and should stay that way. In a
consumer it loads only once Claude touches a file inside the submodule,
which is why `docs/integrating.md` asks consumers to point their own
agent instructions at it.

## Layout

```
src/xpad.h          the ABI: struct layout, button bitmask, declarations
src/xpad.inc        assembler equates, vasm/devpac dialect: GENERATED
src/xpad_gas.inc    the same for GNU as: GENERATED, do not hand edit
src/tools/geninc.c  generates both from xpad.h; `make inc`
examples/asm/       a worked assembly consumer, assembled by `make check`
examples/xpong/     an example game: Pong, one or two players, rumble
                    pong.h and rumble.h are TOS-free, host tested
examples/common/    the other games' shared code: xinput.h (TOS-free,
                    host tested) and xgame.h, which uses Xpong's rumble.h
examples/invaders/  the other six games, one C file each: invaders,
  xroids/ ...       xroids, breakpad, landpad, launchpad, xwinder
src/xpad.c          consumer half: find a block and read it
src/xpad_provider.c provider half: own a block and publish it
src/drivers/joystick  example provider: both joystick ports as two pads
src/drivers/joymouse  example provider: joystick 1, left mouse button as
                      button 2; links the joystick driver's joyvec.s
src/drivers/keyboard  example provider: DOOM controls as one pad
src/drivers/stepad    example provider: the STE's enhanced ports
src/drivers/devops    example provider: pads from the workstation,
                      through md-devops' rom4 area; xpaddev.py is its
                      workstation half
src/tools/xpadview.c  live viewer, and the reference consumer
src/tools/viewkeys.h  what a keypress means to it: TOS-free, host tested
src/tools/xpademu.c   resident consumer: any provider as joystick 1 and mouse
src/tools/joypkt.h    xpad state to IKBD packets: TOS-free, host tested
src/tools/emuetv.s    its ETV trampoline and IKBD vector glue
test/abi.c          ABI assertions, mostly static; host and ST builds
test/joystick.c     IKBD translation tests, host only
test/joymouse.c     button 2 ownership tests, host only
test/keyboard.c     keymap tests, host only
test/stepad.c       STE matrix decode tests, host only
test/devops.c       DevOps area location tests, host only
test/devops.py      DevOps workstation tool tests, host Python
test/viewkeys.c     viewer key tests, host only
test/joypkt.c       IKBD packet tests, host only
test/xpong.c        game rules, computer opponent and rumble, host only
test/xinput.c       the games' shared input helpers, host only
test/mint/osbind.h  host stand-in for <mint/osbind.h>
test/run-hatari.py  boots an ST program under Hatari, relays its output
verify.sh           runs every test, across both toolchains
Makefile            test, check, st and hatari targets
README.md           overview, providers, tools; links into docs/
.claude/skills/xpad the skill: using xpad from another project
docs/               the specification, integration, assembly, drivers,
                    XPADEMU, XPADVIEW and Xpong in detail
LICENSE             BSD-2-Clause
```

`src/xpad.h` and `src/xpad.c` are what a consumer copies; a provider takes
`src/xpad_provider.c` as well. Everything under `src/drivers` and
`src/tools` is a standalone program that links them, never something a
consumer takes.

**Keep the two halves apart.** There is no section garbage collection on
`m68k-atari-mint`, so the linker's unit is the object file: anything the
provider helpers are folded into gets carried by every game that reads a
pad, uncalled. The provider half is 568 bytes a consumer
no longer carries, measured, and that is the whole reason it exists.
`xpad_jar_seek()` is deliberately the
one thing shared, because duplicating the jar walk is how the two halves
would drift apart.

**The drivers are examples first.** They exist so somebody writing a
provider for their own transport has a complete, working one to copy,
which means clarity beats cleverness every time, and every limitation
gets written down rather than left to be discovered. `docs/drivers.md`
is the list, with a summary table in the README; keep both true. A new
driver that is faster but harder to read is the wrong trade here.

## Building and testing

There are two targets, and the harness is already written: do not
improvise a throwaway one.

```
./verify.sh                        everything, in the right place
```

That is the one to run before saying a change works. It straddles the
two toolchains, and it reports every step that failed rather than
stopping at the first. The individual targets, when you want one:

```
make                               host tests, no toolchain
make test-devops                   DevOps workstation tool, Python
STCMD_NO_TTY=1 stcmd make check    compile for the ST, warnings fatal
STCMD_NO_TTY=1 stcmd make st       link everything that runs on an ST
make hatari                        ABI assertions on an emulated ST
make hatari-joystick               joystick driver self test
make hatari-joymouse               joystick and mouse driver self test
make hatari-keyboard               keyboard driver self test
make hatari-stepad                 STE joypad self test, on an emulated STE
make hatari-devops                 DevOps driver against the tool's image
make hatari-view                   viewer against its demo provider
make hatari-emu                    joystick and mouse injection self test
make hatari-xpong                  example game plays a scripted session
make hatari-integration            drivers from AUTO, viewer reads them
```

There is deliberately no `make` target that runs the lot: `st` needs the
container and Hatari must not run inside it, so the two halves are
straddled by a script instead, the way md-sideblaster's `build.sh` does it.
`verify.sh` refuses to run under `stcmd` for that reason.

**CI covers two of the three legs.** `.github/workflows/pr.yml` runs
`make`, `make test-devops`, `stcmd make check` and `stcmd make st` on
every pull request that touches more than documentation (Markdown,
`docs/` and `LICENSE`), and `release.yml` runs the same before
publishing. Neither runs
`make hatari*`: a runner has no TOS image and no emulator, and the
emulated tests are the ones that prove residency, the cookie jar and
the consumer path together. So a green CI means it builds and the pure
logic holds; **`./verify.sh` locally is still what says it works**, and
it is still the thing to run before claiming a change is done.

Releases are rolling and automatic: anything landing on `main` that
touches more than prose (Markdown, `docs/` and `LICENSE`) gets a
**patch** version and replaces the
binaries on the `latest` release. That default is deliberate, because
this repository is primarily an interface and a minor or major bump is
a statement about `src/xpad.h`. To make one, tag the commit by hand
before it lands and the workflow will use that tag instead of inventing
its own, which is also how the tag gets a written message.

`hatari-integration` is the only test where provider and consumer are
separate processes, so it is the one that proves residency, the cookie
and the consumer path together. Prefer breaking it over letting it rot.

`test` is the default goal and needs nothing but a host compiler, so run
it on every change. `check` builds both halves with `m68k-atari-mint-gcc`
from `atarist-toolkit-docker` and syntax checks `test/abi.c` there too,
so the frozen layout is asserted for the target and not only for the
host.

`st` and `hatari` are two commands rather than one because the build
needs the container and the emulator does not. `hatari` copies the
program into a temporary directory, boots EmuTOS headless with that as
drive C, and exits with its status. It needs Hatari and a TOS image; set
`$HATARI` or `$TOS` if
they are not found. Note that `make` reports a failing recipe as exit 2,
so check the printed verdict rather than the code.

Target Atari Mega STE, but everything must work correctly on ST and STE.
`hatari` covers the emulated ST, so run it before claiming anything
works; nothing here runs on real hardware, and there is no CI that can
catch a 68000-specific mistake for you.

Drivers follow the same split. Anything with logic worth getting wrong
lives in a TOS-free header the host build tests (`translate.h`,
`combine.h`, `keymap.h`), and whatever needs an ST gets a self test in
the program itself.

The viewer follows it too, in `viewkeys.h`, and for a sharper reason:
Hatari's `--auto` takes a path and no arguments, so **nothing automated
can press a key in the live loop**. `hatari-view` exercises the
snapshot path and nothing else. Keys were therefore the one part of the
program with no coverage at all, which is how `Q` came to be reported
doing nothing on a real machine while Escape worked.

What is there is the key decision: which key means what. The pulse it
starts is **not**, and should be: `rumble_send()` and `rumble_stop()`
in `xpadview.c` are pure decisions with no TOS in them, they are where
the real hazard lives (a motor left turning after the viewer exits),
and no test reaches them. Moving them is the next thing anyone touching
this should do.

Those self tests are reached through a second binary built with
`-DXPAD_SELFTEST`, because Hatari's `--auto` takes a path and no
arguments. **That build supplies a command line and then runs the
ordinary `main()`; it must never branch around the real logic.** It did
once, and the result was that the viewer's flag parsing had no test at
all and the integration test exercised a program nobody ships. The two
binaries should differ only in where `argv` came from.

`test/abi.c` builds for both and switches on `__MINT__`. The pure logic
runs either way. The cookie jar cannot: the host substitutes a fake jar
for `0x5A0`, which is the only way to reach a full or absent jar, while
the ST uses the real one under real supervisor mode, which is the only
way a published pointer survives the jar's `uint32_t`. Keep both. A
change to the jar code that only passes one of them is not finished.

## Hard invariants

Breaking any of these breaks binaries already in the wild. Do not change
them without an explicit instruction and a major version bump.

- **Button bit values are frozen.** Never reorder, renumber or reuse a
  bit. New buttons take bits 17 and up.
- **`XPAD_PAD` is 12 bytes** in v1, named by `XPAD_PAD_SIZE_V1`. Growing
  it is allowed only via the `pad_size` mechanism, never by silently
  changing the struct. `XPAD_PAD_SIZE_V1` is the floor `xpad_valid()`
  enforces and does not move when `XPAD_PAD` grows.
- **`XPAD_HDR_FIXED` is 18**, the part of `XPAD` whose offsets are the
  same on every architecture: `magic` through `active`. Everything after
  it holds pointers, so it is not portable and is not asserted. Adding a
  field inside the fixed part breaks every shipped binary.
- **Consumers locate pads through `XPAD_PAD_AT()`**, using `pads_offset`,
  `pad_size` and `pad_count`. Never index `x->pads[][]` directly in
  consumer code, even though the array is declared. Provider code may,
  via `xpad_back()`.
- **`active` is a single byte** because a byte write is atomic on 68000.
  Do not widen it, and do not replace the double buffer with a lock.
- **`xpad_commit()` bumps `seq` before flipping `active`.** Order matters
  for the consumer's consistency check.
- **The two `pads` buffers sit `pad_count * pad_size` apart.**
  `xpad_back()` derives this through `XPAD_PAD_AT()` so the provider side
  cannot drift from the consumer side. Do not reintroduce a fixed
  `XPAD_MAX_PADS` stride: the two agree only when `pad_count` happens to
  be `XPAD_MAX_PADS`.
- **Version policy** is in the Forward compatibility section of
  `docs/specification.md`. Do not bump the major version without being
  asked to.
- **`active` is 0 or 1 and providers must write nothing else.** This is
  now promised to consumers, not merely true of current providers, so
  that a branch on zero and a mask by one reach the same buffer. An
  assembly consumer branches; `xpad.c` masks defensively. Do not make
  the promise weaker.
- **`pads_offset`, `pad_size` and `pad_count` are immutable for the life
  of a published block.** Consumers precompute pad addresses from them
  at discovery, so a provider that re-lays-out a live block silently
  breaks every one of them. A layout change means a new block.
- **`stcmd` mounts one directory.** `docker run -v
  ${ST_WORKING_FOLDER}:/tmp`, defaulting to the current directory, so a
  submodule above the mount is invisible to the cross compiler and no
  `-I` will reach it. This repo builds from its own root so it never
  bites here, but it bites consumers whose ST build lives in a
  subdirectory, and `docs/integrating.md` now warns about it.
- **The assembler equates are generated.** Never hand edit `src/*.inc`;
  change `xpad.h` and run `make inc`. `make test` diffs them and fails
  if they are stale, which is the only way they can now go wrong.

## The X/Y trap

`XPAD_X` aliases **north** and `XPAD_Y` aliases **west**, following
`linux/input-event-codes.h`. The Conventions section of
`docs/specification.md` explains why, and `xpad.h` warns about it at
the point of use.

This is not a bug. Do not "fix" it. Use `XPAD_NORTH` / `XPAD_WEST` in new
code, and when writing a provider that translates from Gamepad API index
order, map by position and never by the letter on the button.

## The viewer redraws only what changed

`xpadview.c` keeps a `shown` struct of what is currently on the glass
and emits only the cells that differ. This is not premature
optimisation: a full-screen repaint is about 400 characters through the
TOS console, measured at **6066 ms per frame** on an emulated ST, so a
viewer that repaints unconditionally spends six seconds showing you
state that arrived instantly. Targeted updates take the idle case to
effectively zero and a keypress to a single positioned character, about
3 ms.

Keep it that way. Anything added to the live view needs a field in
`shown` and a comparison, and `draw_invalidate()` must be called
whenever something invalidates the whole layout: entry, and switching
pad. The one-shot `-1` snapshot path is separate and unaffected.

**The live view draws through the BIOS, never GEMDOS.** Keys are read
with `Bconstat`/`Bconin`, and GEMDOS console output (`Cconws`, `printf`
to the console) checks the keyboard before every character, moving any
key it finds into its own type-ahead buffer where the BIOS never sees
it. With both in use, a key pressed while anything was drawing
vanished: on real hardware the first rumble key worked and the next
seemed ignored. Use `put()` and `say()`, and keep `printf` to the
snapshot and error paths, which read no keys.

Time comes from `_hz_200`, not from counting trips round the loop. A
trip that draws takes more than a frame, so counted trips stretched
the rumble pulse whenever the screen was busy.

## Deliberate decisions

Listed so they do not get helpfully undone:

- D-pad bits sit at 0 to 3 rather than mirroring the kernel's
  `BTN_DPAD_*` range, because ST software reads directions constantly.
- Axes are 8-bit. 16-bit resolution is pointless on this hardware.
- New buttons go at bit 17 and up, which keeps everything an ordinary
  pad needs inside the low 16 bits. That is worth preserving: a
  transport tunnelling the mask through a byte-oriented channel often
  carries only bits 0..15, and MD/Lynx already drops bit 16 for exactly
  that reason.
- `xpad_valid()` rejects an odd pointer before its first dereference. A
  68000 bus errors on a word read from an odd address and a consumer
  polling from a VBL handler cannot recover, so a garbage cookie value
  has to fail the gate rather than take the machine down.
- `xpad_read()` copies rather than returning a pointer, so the caller
  holds a stable snapshot for a whole frame.
- The retry loop is three attempts. Two buffers plus a `seq` recheck
  handles the pathological case; it is not meant to be a seqlock.
- There is no edge detection helper. Games want that per action, with
  their own repeat timing.
- `xpad_valid()` is separate from `xpad_find()` so the layout rules can
  be tested without a cookie jar and supervisor mode, and so a provider
  can check its own block before publishing. Do not fold it back in.
- `xpad_read()` takes both buffer addresses before the retry loop and
  copies by struct assignment on the full-pad path. That is what keeps a
  multiply and a `memcpy` libcall out of a per-frame path; it is smaller
  as well as faster, so there is nothing to win by simplifying it back
  to a `memcpy` through `XPAD_PAD_AT()` inside the loop.
- `xpad_req()` is the only supported route to the request area, which is
  the sole direction a consumer can corrupt a provider. Do not encourage
  reading `XPAD.req` directly.
- The joystick, joymouse and keyboard drivers need no periodic hook:
  `joyvec`, `mousevec` and `kbdvec` are all called for us when something
  changes. The STE driver does need one, because its ports are registers
  and nothing announces a change, so it takes ETV (`$400`) rather than
  VBL (`$70`): VBL is far more likely to be clobbered by an existing
  game.
- The joymouse driver holds button 2 in **one** variable that both of
  its vectors write, last report wins. It is one wire, port 0's fire
  line, reported as the left button in mouse mode and as joystick 0's
  fire in joystick mode. Two flags ORed together would stick down when a
  game switches the IKBD to joystick mode with the button held, since no
  mouse packet ever arrives to release it.
- The STE driver checks `_MCH` before it reads anything, because
  `$FF9200` does not exist on a plain ST and a bus error inside a timer
  interrupt takes the machine with it. It compares the **whole** cookie,
  not the family: `00010000` is an STE and `00010010` is a Mega STE,
  which has the registers but no sockets, so gating on the family alone
  would install a provider that can never see a button. Both values were
  read from EmuTOS under Hatari rather than taken from a table. Its self test drives the
  trampoline through `Supexec` for the same family of reason: the row
  select writes to the I/O area, which user mode cannot reach, so
  calling it directly bus errors on the first write. Both are the rule
  about system variables below `$800`, in a different place.
- The keyboard driver needs TOS 2.0 or later and refuses below it. Key
  releases only reach `kbdvec`, four bytes below `Kbdvbase()`, which
  older TOS lacks; getting them from TOS 1.x means driving the ACIA
  through `ikbdsys`, where reading the data register destroys the status
  bits, so a driver cannot both see a byte and let TOS have it. EmuTOS
  reports 2.06, so the emulator does not warn you about this.
- **System variables below `$800` need `Supexec`.** The ST bus errors on
  user mode access down there, which is why reading `_sysbase` at
  `$4f2` and the cookie jar at `$5a0` both go through it.
- A driver must always chain to the handler it displaced. One that
  swallows packets breaks the desktop and every existing game, so the
  self test of every driver that takes a vector checks for it
  explicitly: joystick, joymouse, keyboard and STEpad. The joymouse
  driver takes two and checks both. DevOps takes none.
- The DevOps driver refuses an area with no valid block rather than
  publish a cookie pointing at one that may arrive later. Consumers
  call `xpad_find()` once and cache the answer, and XPADEMU refuses to
  install without a provider, so a cookie published early helps nobody
  and makes the failure quieter. `xpaddev.py init` before the ST boots
  is the documented order.
- The DevOps driver leaves nothing resident. The block is in the
  cartridge and the ST cannot write it, so there is nothing to keep
  alive; `xpaddev.py` is the provider's other half and does every
  commit. If the Mega STE cache turns out to serve stale cartridge
  reads, the fix is a resident copy in RAM refreshed with the cache
  off, and the tool and the block format stay as they are.
- `hatari-devops` cannot use a cartridge. Hatari disables its cartridge
  while a GEMDOS drive is emulated, which is how the harness supplies
  drive C, and `--auto` replaces the cartridge as well. So the self
  test runs `install()` against a slot table and an image in RAM, and
  the real cartridge path is checked by hand: a floppy with
  `AUTO\XPADDEV.PRG` and the viewer, a 64 KB cartridge image with the
  three slots at `$2860` and the area at `$8B00`, no `--auto`.
- `xpad_fold_stick()` uses a radial deadzone, three word multiplies,
  which is acceptable at VBL rate. Do not "optimise" it into a box test:
  a box test rejects diagonals whose magnitude clears the threshold, so
  the stick goes dead in the corners. `test/abi.c` pins this with the
  (30, 30) case.
- The deadzone arithmetic is deliberately 16 bit. A 68000 has no 32-bit
  multiply, so widening any operand turns each `MULU.W` into a
  `__mulsi3` libcall. The same applies to `XPAD_PAD_AT()`.
- **Drivers and anything resident link libcmini, and never call
  `printf`.** A resident program keeps every byte it links. On mintlib
  with `printf`, each driver cost about 200K of free RAM under EmuTOS
  and took about 260K off the largest free block; on libcmini with
  `Cconws`, they cost 7K to 12K. `printf` alone is 7K of libcmini,
  mostly floating point nothing prints, so a message that needs a
  number gets a few lines of its own, as `say_number()`, `say_hex8()`
  and `say_tos_version()` do. XPADDEV exits, but it is a driver and is
  built like one. Self tests link what the program they test links.
  Apps and games, the viewer and XPONG, link mintlib: size matters
  less in a program that exits when you are done with it.

## Style

Follow the existing file exactly rather than any general convention.

- C, tight and allocation-free. No dynamic memory anywhere.
- Allman braces, four spaces, no tabs.
- Types `XPAD`, `XPAD_PAD`, `XPAD_REQ`. Functions `xpad_lower_snake()`.
- Trailing comments aligned in a column, as in the existing code.
- Keep dependencies to `<stdint.h>`, `<string.h>` and `<mint/osbind.h>`.
  Anything more makes the file harder to drop into a port.
- Prose in comments and docs avoids em dashes. Use colons, commas or
  shorter sentences.
- ASM only where extreme optimisation is genuinely needed, which so far
  is nowhere in this repo. The two vector trampolines are ABI glue, not
  optimisation: a vector hands its argument in a register, which is not
  the m68k C calling convention.

## The injection shim

`src/tools/xpademu.c` is a **consumer**, not a provider, so the
single-provider rule does not apply to it and it composes with every
driver here and every external one.

Its mechanism is ported from `target/atarist/src/userfw.s` in
[MD/SideBlaster](https://neilrackett.com/atarist/md-sideblaster) (formerly
MD/Sidepad), which established it on real hardware.
Four things in it are load-bearing and easy to undo by accident:

- **`joyslot` and `mouseslot` hold the ADDRESSES of the `KBDVECS`
  fields, not their contents.** A game installs its own `joyvec` after
  a resident program, so a pointer cached at install reaches whatever
  the game displaced and the game hears nothing. Do not "optimise" the
  indirection away.
- **`xpademu_call_vec()` raises to IPL 7 around the call.** The ACIA is
  left unmasked while `joyvec` runs, so a real IKBD packet would
  otherwise re-enter the handler on top of itself. It is also why the
  self test drives ticks through `Supexec`: user mode may not touch the
  interrupt level.
- **The `0xFF` header is at `joy_packet[1]`, an odd address.** TOS
  delivers it that way so a consumer can read a word from header+1 and
  get both joystick bytes aligned; PP's JOYMOUT tester does exactly
  that, and a 68000 address errors on a word read from an odd address.

- **`etv_timer` runs at 50 Hz, so every tick injects.** TOS calls it on
  every fourth of Timer C's 200 Hz interrupts, not on each one. XPADEMU
  once divided by four again, which ran injection, autofire and the
  pointer at a quarter of their rate. Measured under TOS 1.62, TOS 2.06
  and EmuTOS. Do not put a divider back; time anything in real seconds
  from `_hz_200`.

The trampoline saves the whole register set rather than the ABI scratch
set, because `mousevec` reaches line-A and the AES cursor machinery,
which clobber registers C assumes are preserved.

It cannot reach a game that drives the IKBD ACIA at `$FFFC00` directly.
That is a property of the hardware, not a gap to close: you cannot
write to a receive register. Say so rather than implying wider
coverage.

## The example game

`examples/xpong` is a consumer, and the first thing somebody writing a
game will copy, so the drivers' rule applies to it too: clarity first,
and every limitation written down. Four things in it are easy to undo
by accident:

- **The still picture is redrawn only when `still()` changes.** Anything
  added to the court or its text must go into `still()`, or it is drawn
  once and then left stale. Anything that moves every frame belongs in
  `place_bars()`, drawn with exclusive OR, not in the still picture:
  otherwise every frame is a full redraw, which is how it ran at half
  the display's rate before.
- **Every rumble pulse goes through `rumble.h`**, which is what keeps
  the promise that no motor is left turning, and `pong_feel()` decides
  who feels what, so both are host tested. Nothing else in the game
  writes the request area.
- **The computer is tuned in `test/xpong.c`.** Change `PONG_CPU_*` and
  run `make`: it prints how a perfect angles player and a modelled
  person fare, and fails if the computer becomes unbeatable, a
  pushover, or gains a shot that cannot be returned. Its aim decides
  how hard it is far more than its speed does: slowing it alone made
  no difference to the person.
- **`XPONG -d` refuses over an installed provider.** Publishing repoints
  an existing cookie and withdrawing removes it, so a demo run over
  COMpad would leave COMpad unreachable until a reset.

Rumble lengths are counted in game frames, not `_hz_200` as the viewer
does, because every frame of a match does the same work. A new still
picture costs a frame, but that only happens between points.

## The other games

Invaders, Xroids, Breakpad, Landing Pad, Launchpad and Xwinder came from
MD/SideBlaster, where they hooked the IKBD, and read only Xpad now, through
`examples/common`. Every press, stick and trigger goes through
`xinput.h`, every pulse through `xgame_feel()` and so `rumble.h`, and
`xgame_read()` runs once for every frame drawn, animations included,
or rumble lengths stretch and presses go missing. `docs/games.md` is
what a player reads, so change it with the controls.

They have no Hatari test. Each was played in EmuMD with scripted pads
(md-sideblaster's `mdfw run --harddrive dist -O pads=FILE`), its frames
looked at and its rumble log checked for a stop after every pulse. Do
the same after a change. `make dist/GAMES.ZIP`, on the host once they
are built, is what the release publishes.

## Licensing

New and significantly modified files carry an SPDX header:

```c
/* SPDX-License-Identifier: BSD-2-Clause */
/* SPDX-FileCopyrightText: 2026 Neil Rackett */
```

`src/xpad.h`, `src/xpad.c` and `src/xpad_provider.c` must stay
BSD-2-Clause. They are compiled into
other people's programs, several of which are GPL-2-only, and a copyleft
core would lock those out. Do not introduce a dependency under a licence
that would compromise this.

Standalone tools and providers in this repo (a fallback shim, a
diagnostic program, a Hatari stub) are programs rather than libraries
linked into consumers, so they may carry a different licence. Check the
file's own SPDX header rather than assuming.

## Scope discipline

- Change only what was asked. No opportunistic refactoring, no renaming,
  no reformatting of untouched code.
- Do not change behaviour unless explicitly asked to.
- If a change would alter the ABI, stop and say so rather than
  proceeding.

## Planned work

Not yet written, listed so contributions land in the right place:

- **IKBD fallback shim**: one provider doing what the joymouse and
  keyboard drivers do separately, a joystick with a mouse button as its
  second button and the keyboard, in one `XPAD` block. Lets a port
  implement only the xpad path and still work on a bare ST. The
  joymouse driver is the first half, with the ports the other way round
  from the original plan so the mouse can stay plugged in.
- **Hatari stub provider**: driven by emulated joysticks, so the spec can
  be developed against without hardware.
