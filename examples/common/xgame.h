/* SPDX-License-Identifier: BSD-2-Clause */
/* SPDX-FileCopyrightText: 2026 Neil Rackett */

/*
 * What every example game does with Xpad, in one place: find the
 * provider once, read every pad once a frame, the keyboard's Escape,
 * and rumble that always stops.
 *
 *   if (!xgame_open("INVADERS"))  return 1;    once, at startup
 *   xgame_read();                              once a frame
 *   xgame_feel(pad, lo, hi, frames);           a rumble pulse
 *   xgame_close();                             before exiting
 *
 * The decisions are in xinput.h, which the host build tests, and the
 * rumble bookkeeping is Xpong's rumble.h. Include this in one file.
 * The functions are static inline, so a game that leaves one out is not
 * warned about it.
 */

#ifndef XGAME_H
#define XGAME_H

#include <mint/osbind.h>

#include "../../src/xpad.h"
#include "../xpong/rumble.h"
#include "xinput.h"

#define XGAME_SCAN_ESC 0x01

static const XPAD *xgame_pads; /* found once, at startup */
static XINPUT xgame_in;        /* this frame's pads      */
static RUMBLE xgame_rumble;

/* Find the provider. Without one, say how to get one, wait for a key
 * so it can be read from the desktop, and return 0. */
static inline int xgame_open(const char *name)
{
    xinput_init(&xgame_in);
    xgame_pads = xpad_find();

    if (!xgame_pads)
    {
        (void)Cconws(name);
        (void)Cconws(" needs an Xpad provider: MD/SideBlaster, COMpad,\r\n"
                     "or one of Xpad's drivers in AUTO, such as XPADJOY\r\n"
                     "for the joystick ports. Press a key.\r\n");
        (void)Bconin(2);
        return 0;
    }

    rumble_init(&xgame_rumble, xpad_req(xgame_pads));
    return 1;
}

/* How many pad slots there are, connected or not. */
static inline int xgame_count(void)
{
    return xgame_pads->pad_count < XPAD_MAX_PADS ? xgame_pads->pad_count
                                                 : XPAD_MAX_PADS;
}

/* Every pad, and the end of any rumble pulse whose time is up. Once a
 * frame, so a pulse's length is counted in frames. */
static inline void xgame_read(void)
{
    XPAD_PAD now;
    int i;

    for (i = 0; i < xgame_count(); i++)
        xinput_take(&xgame_in, i, xpad_read(xgame_pads, i, &now), &now);

    rumble_tick(&xgame_rumble);
}

/* Pad i's state this frame. */
static inline const XPAD_PAD *xgame_pad(int i)
{
    return &xgame_in.pad[i];
}

/*
 * Escape on the keyboard, the way out with a one button joystick.
 * Every key is taken, so none pile up while a keyboard provider chains
 * to TOS, and matched on the scancode too, which is the same whatever
 * the national keyboard.
 */
static inline int xgame_escape(void)
{
    int esc = 0;

    while (Bconstat(2))
    {
        long key = Bconin(2);

        if ((key & 0xff) == 27 || ((key >> 16) & 0xff) == XGAME_SCAN_ESC)
            esc = 1;
    }

    return esc;
}

/*
 * A rumble pulse on pad: lo on the low frequency motor, in the left
 * grip, hi on the high frequency one, in the right, 0..255 each, for
 * a number of frames. Nothing where the provider has no rumble.
 */
static inline void xgame_feel(int pad, uint8_t lo, uint8_t hi, uint8_t frames)
{
    (void)rumble_pulse(&xgame_rumble, xgame_pads->caps, pad, lo, hi,
                       frames);
}

/* Every motor stopped. Call before exiting, whatever happened. */
static inline void xgame_close(void)
{
    rumble_stop_all(&xgame_rumble);
}

#endif
