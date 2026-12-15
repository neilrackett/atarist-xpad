/* SPDX-License-Identifier: BSD-2-Clause */
/* SPDX-FileCopyrightText: 2026 Neil Rackett */

/*
 * What the example games make of a pad, free of TOS so the host build
 * tests it: which buttons went down this frame, and a stick or trigger
 * as a number whatever the pad has.
 *
 * Every game reads every pad once a frame into an XINPUT and asks it
 * questions. A pad with analogue sticks moves as far as it is pushed;
 * one without moves at full speed on its d-pad, so a one button
 * joystick plays every game, if not every part of it.
 *
 * The functions are static inline, so a game that leaves one out is not
 * warned about it.
 */

#ifndef XINPUT_H
#define XINPUT_H

#include <stdint.h>
#include <string.h>

#include "../../src/xpad.h"

typedef struct
{
    XPAD_PAD pad[XPAD_MAX_PADS];     /* this frame's state       */
    uint32_t pressed[XPAD_MAX_PADS]; /* went down this frame     */
} XINPUT;

/* The sticks, for xinput_axis(). */
#define XINPUT_LX 0
#define XINPUT_LY 1
#define XINPUT_RX 2
#define XINPUT_RY 3

/* Below this a stick counts as centred. Providers fold the left stick
 * into the d-pad at about 40; this is lower, so a gentle push moves
 * slowly rather than not at all. */
#define XINPUT_DEADZONE 24

static inline void xinput_init(XINPUT *in)
{
    memset(in, 0, sizeof(*in));
}

/*
 * Take pad i's state for this frame. ok is what xpad_read() returned:
 * a read that could not be made consistent keeps last frame's state
 * and presses nothing, since a torn read can show a button pressed
 * that never was.
 */
static inline void xinput_take(XINPUT *in, int i, int ok, const XPAD_PAD *now)
{
    if (i < 0 || i >= XPAD_MAX_PADS)
        return;

    if (!ok)
    {
        in->pressed[i] = 0;
        return;
    }

    in->pressed[i] = now->buttons & ~in->pad[i].buttons;
    in->pad[i] = *now;
}

/* Whether a pad is connected in slot i. */
static inline int xinput_here(const XINPUT *in, int i)
{
    return i >= 0 && i < XPAD_MAX_PADS && in->pad[i].type != XPAD_TYPE_NONE;
}

/* Whether pad i is holding any of mask, or pressed any of it this frame. */
static inline int xinput_held(const XINPUT *in, int i, uint32_t mask)
{
    return i >= 0 && i < XPAD_MAX_PADS && (in->pad[i].buttons & mask) != 0;
}

static inline int xinput_pressed(const XINPUT *in, int i, uint32_t mask)
{
    return i >= 0 && i < XPAD_MAX_PADS && (in->pressed[i] & mask) != 0;
}

/* The first pad other than not that pressed any of mask this frame, or
 * -1. Pass -1 as not to accept any pad. */
static inline int xinput_first(const XINPUT *in, int count, uint32_t mask, int not)
{
    int i;

    for (i = 0; i < count && i < XPAD_MAX_PADS; i++)
        if (i != not && (in->pressed[i] & mask))
            return i;

    return -1;
}

/*
 * One axis of a stick, -127..127, screen oriented: +x right, +y down.
 * With analogue sticks, the stick itself, 0 inside the deadzone. The
 * left stick of a pad without them is its d-pad at full deflection;
 * the right stick of one is centred, so a game that wants it must
 * offer the left as well.
 */
static inline int xinput_axis(const XPAD_PAD *p, int axis)
{
    int v;

    if (p->flags & XPAD_PAD_ANALOG)
    {
        switch (axis)
        {
        case XINPUT_LX: v = p->lx; break;
        case XINPUT_LY: v = p->ly; break;
        case XINPUT_RX: v = p->rx; break;
        default:        v = p->ry; break;
        }

        if (v > -XINPUT_DEADZONE && v < XINPUT_DEADZONE)
            return 0;

        return v < -127 ? -127 : v;
    }

    if (axis == XINPUT_LX)
        return (p->buttons & XPAD_LEFT)    ? -127
               : (p->buttons & XPAD_RIGHT) ? 127
                                           : 0;
    if (axis == XINPUT_LY)
        return (p->buttons & XPAD_UP)     ? -127
               : (p->buttons & XPAD_DOWN) ? 127
                                          : 0;
    return 0;
}

/*
 * The left stick's axis, or the d-pad's where the d-pad is held: a pad
 * with sticks still steers with its d-pad, which some players prefer
 * for games that move in steps.
 */
static inline int xinput_move(const XPAD_PAD *p, int axis)
{
    if (axis == XINPUT_LX && (p->buttons & (XPAD_LEFT | XPAD_RIGHT)) &&
        !(p->flags & XPAD_PAD_ANALOG && (p->lx <= -XINPUT_DEADZONE ||
                                         p->lx >= XINPUT_DEADZONE)))
        return (p->buttons & XPAD_LEFT) ? -127 : 127;
    if (axis == XINPUT_LY && (p->buttons & (XPAD_UP | XPAD_DOWN)) &&
        !(p->flags & XPAD_PAD_ANALOG && (p->ly <= -XINPUT_DEADZONE ||
                                         p->ly >= XINPUT_DEADZONE)))
        return (p->buttons & XPAD_UP) ? -127 : 127;

    return xinput_axis(p, axis);
}

/*
 * A trigger, 0..255: the right one if right, else the left. A pad
 * without analogue triggers gives all or nothing from the digitised
 * button, and one without triggers at all gives 0.
 */
static inline int xinput_trigger(const XPAD_PAD *p, int right)
{
    if (p->flags & XPAD_PAD_ANALOG)
    {
        int v = right ? p->rt : p->lt;

        if (v)
            return v;
    }

    return (p->buttons & (right ? XPAD_TR2 : XPAD_TL2)) ? 255 : 0;
}

/*
 * An axis, -127..127, as a speed of -max..max, rounded and the same
 * either way. 16 bit operands and a shift, so a 68000 does it in one
 * MULU and no libcall. max is at most 255; a trigger, 0..255, gives up
 * to twice max.
 */
static inline int xinput_scale(int v, int max)
{
    uint16_t m = (uint16_t)(v < 0 ? -v : v);
    int s = (int)(((uint32_t)(uint16_t)(m * (uint16_t)max) + 64) >> 7);

    return v < 0 ? -s : s;
}

#endif
