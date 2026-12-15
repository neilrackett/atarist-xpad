/* SPDX-License-Identifier: BSD-2-Clause */
/* SPDX-FileCopyrightText: 2026 Neil Rackett */

/*
 * The example games' input, on the host: presses, the sticks with the
 * d-pad standing in for them, the triggers and the scaling, from
 * examples/common/xinput.h. Host only: the decisions have no TOS in
 * them.
 */

#include <stdio.h>
#include <string.h>

#include "../examples/common/xinput.h"

static int failures;

static void check(int ok, const char *what)
{
    printf("%-52s %s\n", what, ok ? "ok" : "FAIL");
    if (!ok)
        failures++;
}

static XPAD_PAD pad(uint8_t flags, uint32_t buttons, int8_t lx, int8_t ly,
                    int8_t rx, uint8_t rt)
{
    XPAD_PAD p;

    memset(&p, 0, sizeof(p));
    p.type = flags ? XPAD_TYPE_XBOX : XPAD_TYPE_JOYSTICK;
    p.flags = flags;
    p.buttons = buttons;
    p.lx = lx;
    p.ly = ly;
    p.rx = rx;
    p.rt = rt;
    return p;
}

int main(void)
{
    XINPUT in;
    XPAD_PAD p;

    printf("xinput: the example games' input\n\n");

    /* presses */
    xinput_init(&in);
    check(!xinput_here(&in, 0), "an empty slot is not here");
    p = pad(0, XPAD_SOUTH, 0, 0, 0, 0);
    xinput_take(&in, 0, 1, &p);
    check(xinput_here(&in, 0), "a joystick is here");
    check(xinput_pressed(&in, 0, XPAD_SOUTH), "south pressed the first frame");
    xinput_take(&in, 0, 1, &p);
    check(!xinput_pressed(&in, 0, XPAD_SOUTH), "and not while held");
    check(xinput_held(&in, 0, XPAD_SOUTH), "but held");
    p = pad(0, 0, 0, 0, 0, 0);
    xinput_take(&in, 0, 1, &p);
    p = pad(0, XPAD_SOUTH, 0, 0, 0, 0);
    xinput_take(&in, 0, 0, &p);
    check(!xinput_pressed(&in, 0, XPAD_SOUTH) && !xinput_held(&in, 0, XPAD_SOUTH),
          "a failed read presses nothing and keeps the last");
    xinput_take(&in, 1, 1, &p);
    check(xinput_first(&in, 4, XPAD_SOUTH, -1) == 1, "first finds pad 1");
    check(xinput_first(&in, 4, XPAD_SOUTH, 1) == -1, "and skips the one excluded");
    check(!xinput_pressed(&in, 9, XPAD_SOUTH) && !xinput_here(&in, -1),
          "out of range slots are nothing");

    /* the sticks */
    p = pad(0, XPAD_LEFT | XPAD_DOWN, 0, 0, 0, 0);
    check(xinput_axis(&p, XINPUT_LX) == -127 && xinput_axis(&p, XINPUT_LY) == 127,
          "a joystick's d-pad is its left stick");
    check(xinput_axis(&p, XINPUT_RX) == 0, "and its right stick is centred");
    p = pad(XPAD_PAD_ANALOG, 0, 60, -10, -90, 0);
    check(xinput_axis(&p, XINPUT_LX) == 60, "an analogue stick as far as pushed");
    check(xinput_axis(&p, XINPUT_LY) == 0, "zero inside the deadzone");
    check(xinput_axis(&p, XINPUT_RX) == -90, "the right stick too");
    p = pad(XPAD_PAD_ANALOG, 0, -128, 0, 0, 0);
    check(xinput_axis(&p, XINPUT_LX) == -127, "-128 is held to -127");
    p = pad(XPAD_PAD_ANALOG, XPAD_RIGHT, 0, 0, 0, 0);
    check(xinput_move(&p, XINPUT_LX) == 127, "the d-pad steers a pad with sticks");
    p = pad(XPAD_PAD_ANALOG, XPAD_RIGHT, 50, 0, 0, 0);
    check(xinput_move(&p, XINPUT_LX) == 50,
          "but a pushed stick wins over its own fold");

    /* the triggers */
    p = pad(XPAD_PAD_ANALOG, 0, 0, 0, 0, 100);
    check(xinput_trigger(&p, 1) == 100, "an analogue trigger");
    p = pad(0, XPAD_TR2, 0, 0, 0, 0);
    check(xinput_trigger(&p, 1) == 255 && xinput_trigger(&p, 0) == 0,
          "a digital trigger is all or nothing");

    /* scaling */
    check(xinput_scale(127, 3) == 3 && xinput_scale(-127, 3) == -3,
          "full deflection is the full speed, either way");
    check(xinput_scale(0, 3) == 0 && xinput_scale(30, 3) == 1,
          "nothing is nothing, a little is a little");
    check(xinput_scale(-30, 3) == -xinput_scale(30, 3), "and the same either way");
    check(xinput_scale(255, 255) == 508, "a trigger gives up to twice");

    printf("\n%s\n", failures ? "FAILED" : "all passed");
    return failures != 0;
}
