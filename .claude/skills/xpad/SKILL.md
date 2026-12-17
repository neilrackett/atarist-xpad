---
name: xpad
description: Add Xpad gamepad support to Atari ST software, or write an Xpad provider. Use when reading pads, sticks, triggers or rumble in a game or port for the ST, STE or Mega STE; when writing a driver, TSR or firmware that publishes an XPAD block; when consuming Xpad from 68000 assembly; or when building and testing against the atarist-xpad submodule. Covers the consumer read loop, the provider checklist, building resident programs small, and testing under Hatari.
---

# Xpad: modern gamepads on the Atari ST

Xpad is a shared state block. A provider publishes an `XPAD` block
through the cookie jar, and consumers poll it once a frame. Neither end
knows how the other works, so a game that reads Xpad works with every
provider: Bluetooth adapters, the joystick ports, the keyboard.

This is the short version, for working in a project that uses Xpad. The
detail is in `docs/` beside it, and `src/xpad.h` is the ABI. Paths here
are relative to the xpad checkout, which is `lib/xpad/` in most
projects.

**Which job is this?**

- Reading pads in a game or port: [Consumer](#consumer).
- Publishing pads from hardware, firmware or a TSR:
  [Provider](#provider), and read Consumer too, since you will test with
  one.
- 68000 assembly: [Assembly](#assembly).
- Changing xpad itself: not this skill. Read `AGENTS.md` at the root of
  the xpad repository, and treat `src/xpad.h` as a published ABI.

## Adding it to a project

- **Add it as a submodule, pinned to a release tag**, and never edit
  files inside it. Change xpad upstream and bump, so a checkout names
  the ABI version it was built against.

  ```
  git submodule add https://github.com/neilrackett/atarist-xpad lib/xpad
  ```

- **Compile `src/xpad.c` with `-Ilib/xpad/src`.** A provider adds
  `src/xpad_provider.c`; a consumer must not. `m68k-atari-mint` has no
  section garbage collection, so the provider half would ride along in
  every game, uncalled.
- **`stcmd` mounts one directory.** If the ST build runs from a
  subdirectory, a submodule above it is invisible to the compiler and
  no `-I` reaches it. Mount the repository root, or copy what you need
  into the mounted directory as a build artifact.
- **Add the licence line** from `docs/integrating.md` to the project's
  README now, not at release time: a shipped binary needs it.
- **Point the project's `AGENTS.md` or `CLAUDE.md` at this file.** A
  skill inside a submodule only loads once Claude reads or edits a file
  under it, so without a pointer the next session never sees it.

## Consumer

```c
#include "xpad.h"

static const XPAD *pads;

pads = xpad_find();                 /* once, at startup: NULL with no provider */

/* each frame */
XPAD_PAD pad;

if (pads && xpad_read(pads, 0, &pad))
{
    if (pad.buttons & XPAD_SOUTH)    jump();
    if (pad.buttons & XPAD_LEFT)     walk(-1);
    if (pad.flags & XPAD_PAD_ANALOG) aim(pad.rx, pad.ry);
}
```

- **Call `xpad_find()` once and keep the pointer.** The cookie and the
  block's layout are fixed for the session. It wraps itself in
  `Supexec`, so call it from user mode.
- **`xpad_read()` copies a pad** so you hold a stable snapshot for the
  frame. It returns 0 for a slot past `pad_count`, and in the rare case
  every retry tore. A slot with nothing plugged in reads as
  `type == XPAD_TYPE_NONE`.
- **Never index `pads->pads[][]`.** The two buffers sit
  `pad_count * pad_size` apart, not `XPAD_MAX_PADS`. Use `xpad_read()`,
  or `XPAD_PAD_AT()` in a hot path.
- **Use the positional button names**: `XPAD_SOUTH`, `XPAD_EAST`,
  `XPAD_NORTH`, `XPAD_WEST`. `XPAD_X` is **north** and `XPAD_Y` is
  **west**, following the Linux kernel, which is the reverse of the
  letters on an Xbox pad. Bridging from the W3C Gamepad API, map by
  index position, never by letter.
- **Digital-only code can ignore the axes.** Providers fold the left
  stick into `XPAD_UP`, `XPAD_DOWN`, `XPAD_LEFT` and `XPAD_RIGHT`.
  Axes are signed -127 to 127 with +y down; triggers are 0 to 255.
- **There is no edge detection helper**, on purpose: keep last frame's
  `buttons` and work out presses per action, with your own repeat.
  `docs/xpong.md` shows it.
- **Fall back when there is no provider**: STE enhanced ports, then
  joystick 0 with joystick 1's fire as button 2, then joystick and
  keyboard. Xpad is an enhancement, never a requirement.
  `docs/integrating.md` has the order and why.
- **Rumble goes through `xpad_req()` only**, and only when
  `pads->caps & XPAD_CAP_RUMBLE`. Write the levels, then `req->seq++`
  last. Every pulse needs a stop on every exit path, or a motor is left
  turning after the game quits: Xpong's `examples/xpong/rumble.h` is a
  host-tested pattern to copy.
- **Keep the per-frame path free of 32-bit multiplies and divides.** A
  68000 has neither, so each one is a libcall. Work out what you can at
  discovery.

## Provider

Start from the smallest complete one, `src/drivers/joystick/joystick.c`.
`docs/drivers.md` covers all five and what each one demonstrates.

```c
static XPAD block;

if (xpad_find())
    return refuse("An Xpad provider is already installed.");

xpad_init(&block, pad_count, caps, "My provider 1.0", req_or_null);
xpad_publish(&block);               /* 0 when the cookie jar is full */

/* whenever the source has something new */
{
    XPAD_PAD *p = xpad_back(&block);

    p[0].type    = XPAD_TYPE_GAMEPAD;
    p[0].buttons = translate(raw);
    xpad_fold_stick(&p[0], raw.lx, raw.ly, 40);

    xpad_commit(&block);
}
```

- **One provider at a time.** Refuse to install when `xpad_find()`
  already returns a block, and say so. Publishing over another provider
  steals its cookie.
- **Commit with `xpad_commit()`.** It bumps `seq` before flipping
  `active` and writes only 0 or 1 there, which consumers rely on.
- **The back buffer holds what you wrote two commits ago**, not zeroes.
  Fill every field each time, or set the unchanging ones in both
  buffers once at startup.
- **Never change `pad_count`, `pad_size` or `pads_offset` on a published
  block.** Consumers work out pad addresses from them once. A new
  layout means a new block.
- **Claim only the capabilities you honour.** `caps` is a promise: no
  working rumble path, no `XPAD_CAP_RUMBLE`.
- **Report physical position, not the legend.** A Nintendo pad's lower
  face button is still `XPAD_SOUTH`.
- **Keep any existing joystick or key injection running** alongside, so
  software that has never heard of Xpad still works.
- **Chain every vector you take.** A handler that swallows events breaks
  the desktop and every existing game. Make the self test check it.
- **Below `$800` needs `Supexec`**: `_sysbase`, the cookie jar, vector
  surgery. The ST bus errors on user mode access there.
- **Check the hardware exists before touching it.** A bus error inside
  an interrupt takes the machine with it. The STE ports at `$FF9200` do
  not exist on a plain ST, and a Mega STE has the registers but no
  sockets, so compare the whole `_MCH` value, not just the family.
- **Prefer `etv_timer` (`$400`) to VBL (`$70`)** for periodic work:
  games clobber VBL far more often. It runs at **50 Hz**, not 200, so
  time anything in real seconds from `_hz_200` rather than by counting
  ticks.
- **No BIOS or GEMDOS calls from interrupt context.** They are not
  reentrant, and the timer can land inside one.
- **Going away**: set every pad's type to `XPAD_TYPE_NONE`. Never free
  the block or clear the cookie under a consumer holding the pointer.

### Resident programs

A TSR keeps every byte it links. Built on mintlib with `printf`, xpad's
own drivers each cost about 200K of free RAM, and fragmented what was
left. On libcmini with `Cconws` they cost 7K to 12K.

- **Link libcmini, not mintlib.** It ships in atarist-toolkit-docker:

  ```make
  CMINI     = /freemint/libcmini
  CMINIPRE  = -nostdlib -I$(CMINI)/include $(CMINI)/lib/crt0.o
  CMINIPOST = -L$(CMINI)/lib -lcmini -lgcc

  PROVIDER.PRG: $(SRC)
  	$(CC) $(CFLAGS) $(CMINIPRE) $(SRC) $(CMINIPOST) -o $@
  ```

  `crt0.o` must come first, because TOS starts a program at the first
  byte of its text. Use mintlib only if the program needs something
  libcmini lacks, and say what beside the link line.
- **Never call `printf`.** It alone is 7K of libcmini, mostly floating
  point. Print through a `say()` wrapper round `Cconws`: libcmini's
  `Cconws` returns a value, which `-Werror` rejects at every bare call.
  End lines with `\r\n`, because `Cconws` adds no carriage return. A
  number gets a few lines of its own: copy `say_number()` from
  `src/tools/xpademu.c` or `say_hex8()` from
  `src/drivers/stepad/stepad.c`.
- **Keep the whole image**:
  `Ptermres(_base->p_tlen + _base->p_dlen + _base->p_blen + 256, 0)`.
  Trimming the resident size cleverly is how a TSR corrupts memory.
- **Measure free RAM, not file size.** Boot with the program in
  `AUTO`, then total what `Malloc(-1)` hands out until it returns 0, and
  compare with a boot without it.

Apps and games exit when you are done with them, so mintlib is fine
there.

## Assembly

- **Include the generated equates**, `src/xpad.inc` for vasm or Devpac
  and `src/xpad_gas.inc` for GNU as. Never transcribe an offset by hand.
- **Copy the worked consumer**, `examples/asm/xpadread.s` (or
  `xpadread_devpac.s`): the jar walk, the precompute and the consistent
  read, with the reasoning written down.
- **`btst #0` the cookie value before reading through it.** A word read
  from an odd address bus errors, and a VBL handler cannot recover.
- **Work out each pad's address once, at discovery.** The layout is
  fixed for the block's life, so the per-frame read needs no multiply.
- **Read `active` and `seq`, copy, then recheck both.** On a mismatch,
  drop the read and keep last frame's: the next sample is a frame away.

`docs/assembly.md` has the rest.

## Testing

- **Hatari is what can be automated.** It proves residency, the cookie
  and the read path, not timing on a real machine. Say "passes under
  emulation" until something has run on hardware.
- **Test a provider with a separate consumer.** Install it from `AUTO`,
  then run xpad's viewer. `XPADVIEW -1` prints one frame as plain text
  and exits; its `-DXPAD_SELFTEST` build does the same from Hatari's
  `--auto`. Only that proves residency, the cookie and the consumer path
  together.
- **Self tests run the shipped code.** Hatari's `--auto` takes a path and
  no arguments, so build a second binary with `-DXPAD_SELFTEST` that
  supplies `argv` and then runs the ordinary `main()`. It must never
  branch around the real logic.
- **Keep logic worth getting wrong in a TOS-free header**, such as
  translation, keymaps and decoding, and test it on the host.
- **Test with a value that changes.** A held pattern cannot tell a fresh
  read from a stale one, because stale bytes decode to the same value.

## Where the detail is

| Read | For |
| ---- | --- |
| `docs/specification.md` | Discovery, reading, writing, rumble, tearing, conventions, compatibility |
| `docs/integrating.md` | The submodule, the `stcmd` trap, the licence line, falling back |
| `docs/drivers.md` | The five example drivers, and writing a provider |
| `docs/assembly.md` | The equates and the worked assembly consumer |
| `docs/xpong.md` | A game: edge detection, analogue with a digital fallback, rumble that stops |
| `docs/games.md` | Six more games, and `examples/common`'s input and rumble helpers |
| `docs/xpadview.md` | The reference consumer |
| `docs/xpademu.md` | Turning any provider back into a joystick and mouse |

MD/SideBlaster (<https://github.com/neilrackett/md-sideblaster>) is a
provider: up to four Bluetooth pads with rumble, from a SidecarTridge
Multi-device in the cartridge port. It also plays OPL3 and General MIDI
music. To add that to a game, read its `sideblaster` skill,
`.claude/skills/sideblaster/SKILL.md`.
