/* SPDX-License-Identifier: BSD-2-Clause */
/* SPDX-FileCopyrightText: 2026 Neil Rackett */

/*
 * BREAKPAD: a simple Breakout for one player, on whichever pad of the
 * installed Xpad provider starts it. Low resolution, so it needs a
 * colour monitor.
 *
 * EXAMPLE GAME. Ported from the BREAKPAD example of MD/SideBlaster
 * (formerly MD/Sidepad), which hooked the IKBD's joystick and mouse
 * vectors and asked which to use; this reads nothing but Xpad, through
 * ../common/xgame.h, and the two sticks take the joystick's and the
 * mouse's places.
 *
 * Controls, on the pad that started the game:
 *
 *   left stick,    move the paddle, as fast as the stick is pushed;
 *   d-pad          the d-pad moves at full speed
 *   right stick    puts the paddle where the stick points, across the
 *                  whole width, like a paddle controller
 *   south, east,   launch the ball (it also goes by itself)
 *   shoulders
 *   start, south   start, from the title and after the game
 *   select         back: from a game to the title, from the title to
 *                  the desktop. Escape on the keyboard does the same
 *
 * Whichever stick moved last is in charge: the right stick takes over
 * when it leaves its deadzone, the left stick or the d-pad when either
 * is pushed, so a resting right stick never holds the paddle in the
 * middle while the left one is used.
 *
 * Rumble, wherever the provider offers it: a tap on the high motor for
 * each brick, a softer one on the low motor when the ball hits the
 * paddle, a thump when the ball is lost, a buzz when a wall is cleared
 * and a long one at the end of the game.
 *
 * Limitations: the right stick springs back to the centre, so letting
 * go of it while it is in charge brings the paddle back to the middle.
 * A pad without analogue sticks has only the left stick's half, from
 * its d-pad.
 */

#include <string.h>

#include "../common/xgame.h"

#define LINE_BYTES 160
#define SCREEN_SIZE 32000L

/* launch, and the buttons that start a game */
#define FIRE (XPAD_SOUTH | XPAD_EAST | XPAD_TL | XPAD_TR)
#define GO (XPAD_SOUTH | XPAD_START)
#define BACK XPAD_SELECT

/* ball position/velocity is fixed point, 1/16 pixel. Speeds are per
 * frame, and half the original's: it cleared the whole screen every
 * frame and ran at 12.5 frames a second, this runs at 25. */
#define FP 4

#define PADDLE_W 32
#define PADDLE_H 5
#define PADDLE_Y 188
#define PADDLE_SPEED 3 /* px/frame, at full deflection */

#define BALL_W 4
#define BALL_VY 25 /* base vertical speed, 1/16 px/frame */
#define BALL_VYMAX 30

#define BRICK_ROWS 6
#define BRICK_COLS 20
#define BRICK_TOP 28 /* grid pitch is 16x8 */

#define TOP_Y 16 /* ball bounces here, below the status bar */

/* --- sprites (16-bit rows, MSB = leftmost pixel) --- */

static const unsigned short spr_brick[7] = {0xFFFE, 0xFFFE, 0xFFFE, 0xFFFE,
                                            0xFFFE, 0xFFFE, 0xFFFE};

static const unsigned short spr_paddle[PADDLE_H] = {0xFFFF, 0xFFFF, 0xFFFF,
                                                    0xFFFF, 0xFFFF};

static const unsigned short spr_ball[BALL_W] = {0x6000, 0xF000, 0xF000, 0x6000};

static const unsigned short spr_life[3] = {0xFFC0, 0xFFC0, 0xFFC0};

/* colour of each brick row, top to bottom (palette indices) */
static const int row_color[BRICK_ROWS] = {2, 3, 4, 5, 6, 7};

/* 8x8 font, only the glyphs the game needs */
static const char font_chars[] = "0123456789ABCDEFGHIJKLMNOPRSTUVY=";
static const unsigned char font[][8] = {
    {0x7C, 0xC6, 0xCE, 0xD6, 0xE6, 0xC6, 0x7C, 0x00}, /* 0 */
    {0x18, 0x38, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00}, /* 1 */
    {0x7C, 0xC6, 0x06, 0x1C, 0x30, 0x60, 0xFE, 0x00}, /* 2 */
    {0x7C, 0xC6, 0x06, 0x1C, 0x06, 0xC6, 0x7C, 0x00}, /* 3 */
    {0x1C, 0x3C, 0x6C, 0xCC, 0xFE, 0x0C, 0x0C, 0x00}, /* 4 */
    {0xFE, 0xC0, 0xFC, 0x06, 0x06, 0xC6, 0x7C, 0x00}, /* 5 */
    {0x3C, 0x60, 0xC0, 0xFC, 0xC6, 0xC6, 0x7C, 0x00}, /* 6 */
    {0xFE, 0x06, 0x0C, 0x18, 0x30, 0x30, 0x30, 0x00}, /* 7 */
    {0x7C, 0xC6, 0xC6, 0x7C, 0xC6, 0xC6, 0x7C, 0x00}, /* 8 */
    {0x7C, 0xC6, 0xC6, 0x7E, 0x06, 0x0C, 0x78, 0x00}, /* 9 */
    {0x38, 0x6C, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0x00}, /* A */
    {0xFC, 0xC6, 0xC6, 0xFC, 0xC6, 0xC6, 0xFC, 0x00}, /* B */
    {0x7C, 0xC6, 0xC0, 0xC0, 0xC0, 0xC6, 0x7C, 0x00}, /* C */
    {0xF8, 0xCC, 0xC6, 0xC6, 0xC6, 0xCC, 0xF8, 0x00}, /* D */
    {0xFE, 0xC0, 0xC0, 0xF8, 0xC0, 0xC0, 0xFE, 0x00}, /* E */
    {0xFE, 0xC0, 0xC0, 0xF8, 0xC0, 0xC0, 0xC0, 0x00}, /* F */
    {0x7C, 0xC6, 0xC0, 0xDE, 0xC6, 0xC6, 0x7C, 0x00}, /* G */
    {0xC6, 0xC6, 0xC6, 0xFE, 0xC6, 0xC6, 0xC6, 0x00}, /* H */
    {0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00}, /* I */
    {0x1E, 0x0C, 0x0C, 0x0C, 0x0C, 0xCC, 0x78, 0x00}, /* J */
    {0xC6, 0xCC, 0xD8, 0xF0, 0xD8, 0xCC, 0xC6, 0x00}, /* K */
    {0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0, 0xFE, 0x00}, /* L */
    {0xC6, 0xEE, 0xFE, 0xD6, 0xC6, 0xC6, 0xC6, 0x00}, /* M */
    {0xC6, 0xE6, 0xF6, 0xDE, 0xCE, 0xC6, 0xC6, 0x00}, /* N */
    {0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00}, /* O */
    {0xFC, 0xC6, 0xC6, 0xFC, 0xC0, 0xC0, 0xC0, 0x00}, /* P */
    {0xFC, 0xC6, 0xC6, 0xFC, 0xD8, 0xCC, 0xC6, 0x00}, /* R */
    {0x7C, 0xC6, 0xC0, 0x7C, 0x06, 0xC6, 0x7C, 0x00}, /* S */
    {0xFE, 0x38, 0x38, 0x38, 0x38, 0x38, 0x38, 0x00}, /* T */
    {0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00}, /* U */
    {0xC6, 0xC6, 0xC6, 0xC6, 0x6C, 0x38, 0x10, 0x00}, /* V */
    {0xC6, 0xC6, 0x6C, 0x38, 0x38, 0x38, 0x38, 0x00}, /* Y */
    {0x00, 0x00, 0xFE, 0x00, 0xFE, 0x00, 0x00, 0x00}, /* = */
};

/* 3x5 mini-font for the splash credit (low 3 bits per row, MSB = left) */
static const char font3_chars[] = ".COMNEILRAKT";
static const unsigned char font3[][5] = {
    {0, 0, 0, 0, 2}, /* . */
    {7, 4, 4, 4, 7}, /* C */
    {7, 5, 5, 5, 7}, /* O */
    {5, 7, 7, 5, 5}, /* M */
    {6, 5, 5, 5, 5}, /* N */
    {7, 4, 6, 4, 7}, /* E */
    {7, 2, 2, 2, 7}, /* I */
    {4, 4, 4, 4, 7}, /* L */
    {6, 5, 6, 5, 5}, /* R */
    {2, 5, 7, 5, 5}, /* A */
    {5, 6, 4, 6, 5}, /* K */
    {7, 2, 2, 2, 2}, /* T */
};

/* --- screen --- */

static unsigned char *buf[2]; /* double buffer */
static int draw_buf;
static unsigned char *back; /* buffer being drawn into */

/* --- game state --- */

static int pad;         /* the Xpad slot playing */
static int right_stick; /* the right stick is in charge of the paddle */
static unsigned char brick[BRICK_ROWS][BRICK_COLS];
static int brick_count;
static int ppx;              /* paddle x, pixels */
static int bx, by, bvx, bvy; /* ball, 1/16 px */
static int ball_stuck, stuck_timer;
static long score;
static int lives, level;
static int drawn_y[2];  /* the ball's line in each buffer */
static int full_clears; /* buffers still to clear whole    */

/* clear the back buffer, eight longs a pass */
static void clear_back(void)
{
    unsigned long *p = (unsigned long *)back;
    int n = (int)(SCREEN_SIZE / 32);

    do
    {
        p[0] = 0;
        p[1] = 0;
        p[2] = 0;
        p[3] = 0;
        p[4] = 0;
        p[5] = 0;
        p[6] = 0;
        p[7] = 0;
        p += 8;
    } while (--n);
}

/* OR a sprite into every bitplane set in color (palette index 1-15) */
static void draw_sprite(int x, int y, const unsigned short *rows, int h,
                        int color)
{
    unsigned char *p = back + (long)y * LINE_BYTES + ((x >> 4) << 3);
    int shift = x & 15;
    int last_group = (x >> 4) >= 19;
    int i, pl;

    /* the ball can be drawn a few lines past the bottom as it is lost:
     * clip, or it writes past the screen (a bus error where the screen
     * is at the top of RAM) */
    if (y + h > 200)
        h = 200 - y;
    for (i = 0; i < h; i++)
    {
        unsigned long d = ((unsigned long)rows[i] << 16) >> shift;
        unsigned short hi = (unsigned short)(d >> 16);
        unsigned short lo = (unsigned short)d;
        for (pl = 0; pl < 4; pl++)
        {
            if (color & (1 << pl))
            {
                *(unsigned short *)(p + (pl << 1)) |= hi;
                if (lo && !last_group)
                    *(unsigned short *)(p + (pl << 1) + 8) |= lo;
            }
        }
        p += LINE_BYTES;
    }
}

/* spread the 8 bits of b over 16 bits (each pixel doubled) */
static unsigned short double_bits(unsigned char b)
{
    unsigned short r = 0;
    int i;

    for (i = 0; i < 8; i++)
        if (b & (0x80 >> i))
            r |= 0xC000 >> (i * 2);
    return r;
}

static void draw_text(int x, int y, const char *s, int color)
{
    while (*s)
    {
        if (*s != ' ')
        {
            int g = 0;
            while (font_chars[g] && font_chars[g] != *s)
                g++;
            if (font_chars[g])
            {
                unsigned short rows[8];
                int i;
                for (i = 0; i < 8; i++)
                    rows[i] = (unsigned short)font[g][i] << 8;
                draw_sprite(x, y, rows, 8, color);
            }
        }
        x += 8;
        s++;
    }
}

/* draw_text at double size (16x16 glyphs) */
static void draw_text2x(int x, int y, const char *s, int color)
{
    while (*s)
    {
        if (*s != ' ')
        {
            int g = 0;
            while (font_chars[g] && font_chars[g] != *s)
                g++;
            if (font_chars[g])
            {
                unsigned short rows[16];
                int i;
                for (i = 0; i < 8; i++)
                {
                    rows[i * 2] = double_bits(font[g][i]);
                    rows[i * 2 + 1] = rows[i * 2];
                }
                draw_sprite(x, y, rows, 16, color);
            }
        }
        x += 16;
        s++;
    }
}

/* big text with each letter in a different colour */
static void draw_text2x_rainbow(int x, int y, const char *s)
{
    char one[2];
    int i = 0;

    one[1] = '\0';
    while (*s)
    {
        one[0] = *s;
        draw_text2x(x, y, one, row_color[i % BRICK_ROWS]);
        x += 16;
        s++;
        i++;
    }
}

/* 3x5 mini text; advance 4px per char (3 wide + 1 gap) */
static void draw_text3x5(int x, int y, const char *s, int color)
{
    while (*s)
    {
        if (*s != ' ')
        {
            int g = 0;
            while (font3_chars[g] && font3_chars[g] != *s)
                g++;
            if (font3_chars[g])
            {
                unsigned short rows[5];
                int i;
                for (i = 0; i < 5; i++)
                    rows[i] = (unsigned short)font3[g][i] << 13;
                draw_sprite(x, y, rows, 5, color);
            }
        }
        x += 4;
        s++;
    }
}

static void draw_paddle(int x, int y)
{
    draw_sprite(x, y, spr_paddle, PADDLE_H, 6);
    draw_sprite(x + 16, y, spr_paddle, PADDLE_H, 6);
}

/*
 * The bricks sit on 16 pixel boundaries, so each line of one is two
 * longs, planes 0-1 and 2-3. Every line of the brick rows is stored
 * whole, gaps and broken bricks as 0, which also wipes whatever the
 * ball left there.
 */
static void draw_bricks(void)
{
    unsigned long *p = (unsigned long *)(back + BRICK_TOP * LINE_BYTES);
    int r, c, i;

    for (r = 0; r < BRICK_ROWS; r++)
    {
        int color = row_color[r];
        unsigned long w01 =
            ((color & 1) ? 0xFFFE0000UL : 0) | ((color & 2) ? 0xFFFEUL : 0);
        unsigned long w23 =
            ((color & 4) ? 0xFFFE0000UL : 0) | ((color & 8) ? 0xFFFEUL : 0);

        for (i = 0; i < 8; i++)
            for (c = 0; c < BRICK_COLS; c++)
            {
                int on = i < 7 && brick[r][c];

                *p++ = on ? w01 : 0;
                *p++ = on ? w23 : 0;
            }
    }
}

/* clear lines y0..y1-1, all planes */
static void clear_lines(int y0, int y1)
{
    unsigned long *p = (unsigned long *)(back + y0 * LINE_BYTES);
    int n = (y1 - y0) * (LINE_BYTES / 16);

    while (n--)
    {
        p[0] = 0;
        p[1] = 0;
        p[2] = 0;
        p[3] = 0;
        p += 4;
    }
}

static void draw_status(void)
{
    /* the digits by subtraction: a 68000 has no 32 bit divide */
    static const long tens[6] = {100000L, 10000L, 1000L, 100L, 10L, 1L};
    char digits[7];
    long s = score;
    int i;

    for (i = 0; i < 6; i++)
    {
        digits[i] = '0';
        while (s >= tens[i])
        {
            s -= tens[i];
            digits[i]++;
        }
    }
    digits[6] = '\0';
    draw_text(8, 4, "SCORE", 1);
    draw_text(56, 4, digits, 1);
    for (i = 0; i < lives; i++)
        draw_sprite(304 - i * 14, 6, spr_life, 3, 6);
    /* grey line under the status bar; the ball bounces off it */
    for (i = 0; i < 20; i++)
    {
        *(unsigned short *)(back + 14L * LINE_BYTES + (i << 3) + 6) = 0xFFFF;
        *(unsigned short *)(back + 15L * LINE_BYTES + (i << 3) + 6) = 0xFFFF;
    }
}

/* show what was just drawn, start drawing into the other buffer */
static void flip(void)
{
    Setscreen(buf[draw_buf ^ 1], buf[draw_buf], -1);
    draw_buf ^= 1;
    back = buf[draw_buf];
    Vsync();
}

/* select on the playing pad, or Escape: back */
static int back_pressed(void)
{
    int b = xgame_escape();

    if (xinput_pressed(&xgame_in, pad, BACK))
        b = 1;
    return b;
}

/* --- game logic --- */

static void reset_ball(void)
{
    ball_stuck = 1;
    stuck_timer = 100;
    bvx = 0;
    bvy = 0;
}

static void reset_level(void)
{
    memset(brick, 1, sizeof(brick));
    brick_count = BRICK_ROWS * BRICK_COLS;
    ppx = (320 - PADDLE_W) / 2;
    right_stick = 0;
    full_clears = 2;
    reset_ball();
}

static void reset_game(void)
{
    score = 0;
    lives = 3;
    level = 0;
    reset_level();
}

static void launch_ball(void)
{
    int spd = BALL_VY + level * 3;

    if (spd > BALL_VYMAX)
        spd = BALL_VYMAX;
    ball_stuck = 0;
    bvy = -spd;
    bvx = (Random() & 1) ? 12 : -12;
}

static void ball_lost(void)
{
    int i;

    lives--;
    reset_ball();
    if (lives > 0)
        xgame_feel(pad, 220, 80, 18);
    else
        xgame_feel(pad, 255, 200, 50);
    for (i = 0; i < 25; i++)
    {
        xgame_read(); /* so the rumble ends on time */
        Vsync();
    }
}

/*
 * The paddle. The left stick or the d-pad moves it at a speed; the
 * right stick, once it leaves its deadzone, sets where it is, from
 * -128..127 across the 0..286 the paddle can be at, in 16 bits:
 * (rx + 128) * 9 / 8. It stays in charge until the left one moves.
 */
static void move_paddle(void)
{
    const XPAD_PAD *p = xgame_pad(pad);
    int lx = xinput_move(p, XINPUT_LX);

    if (lx)
    {
        right_stick = 0;
        ppx += xinput_scale(lx, PADDLE_SPEED);
    }
    else if (p->flags & XPAD_PAD_ANALOG)
    {
        if (xinput_axis(p, XINPUT_RX))
            right_stick = 1;
        if (right_stick)
            ppx = (int)(((uint16_t)(p->rx + 128) * 9u) >> 3);
    }
    if (ppx < 0)
        ppx = 0;
    if (ppx > 320 - PADDLE_W)
        ppx = 320 - PADDLE_W;
}

static void play_frame(void)
{
    int cx, cy;

    move_paddle();

    if (ball_stuck)
    {
        bx = (ppx + PADDLE_W / 2 - BALL_W / 2) << FP;
        by = (PADDLE_Y - BALL_W) << FP;
        if (--stuck_timer <= 0 || xinput_pressed(&xgame_in, pad, FIRE))
            launch_ball();
        return;
    }

    bx += bvx;
    by += bvy;

    /* walls */
    if (bx < 0)
    {
        bx = 0;
        bvx = -bvx;
    }
    if (bx > (320 - BALL_W) << FP)
    {
        bx = (320 - BALL_W) << FP;
        bvx = -bvx;
    }
    if (by < TOP_Y << FP)
    {
        by = TOP_Y << FP;
        bvy = -bvy;
    }

    /* paddle */
    if (bvy > 0 && (by >> FP) + BALL_W >= PADDLE_Y &&
        (by >> FP) + BALL_W <= PADDLE_Y + PADDLE_H + 2 &&
        (bx >> FP) + BALL_W > ppx && (bx >> FP) < ppx + PADDLE_W)
    {
        int off = (bx >> FP) + BALL_W / 2 - (ppx + PADDLE_W / 2);
        bvx = off * 3 / 2;
        if (bvx > -4 && bvx < 4)
            bvx = bvx < 0 ? -4 : 4;
        bvy = -bvy;
        by = (PADDLE_Y - BALL_W) << FP;
        xgame_feel(pad, 70, 0, 2);
    }

    /* bricks (check at the ball centre; one brick per frame) */
    cx = (bx >> FP) + BALL_W / 2;
    cy = (by >> FP) + BALL_W / 2;
    if (cy >= BRICK_TOP && cy < BRICK_TOP + BRICK_ROWS * 8)
    {
        int r = (cy - BRICK_TOP) >> 3;
        int c = cx >> 4;
        if (c >= 0 && c < BRICK_COLS && brick[r][c])
        {
            brick[r][c] = 0;
            brick_count--;
            score += (BRICK_ROWS - r) * 10;
            bvy = -bvy;
            xgame_feel(pad, 0, 90, 2);
        }
    }

    /* floor */
    if ((by >> FP) > 200)
        ball_lost();
}

/*
 * A game frame. Clearing the whole screen costs more than a frame on
 * an 8 MHz ST, so only what moves is wiped: the status bar, the
 * paddle's lines, and the ball where it was drawn in this buffer two
 * frames ago. The brick rows wipe themselves. A new level or game
 * clears both buffers whole first (full_clears).
 */

static void draw_frame(void)
{
    int y = by >> FP;

    if (full_clears)
    {
        full_clears--;
        clear_back();
    }
    else
    {
        int y0 = drawn_y[draw_buf];

        if (y0 < 200)
            clear_lines(y0, y0 + BALL_W > 200 ? 200 : y0 + BALL_W);
        clear_lines(0, 14);
        clear_lines(PADDLE_Y, PADDLE_Y + PADDLE_H);
    }
    drawn_y[draw_buf] = y;
    draw_status();
    draw_bricks();
    draw_paddle(ppx, PADDLE_Y);
    draw_sprite(bx >> FP, y, spr_ball, BALL_W, 1);
    flip();
}

/* After the game: start or south plays again on the same pad. Returns
 * 1 for back to the title. */
static int wait_go(const char *msg)
{
    for (;;)
    {
        xgame_read();
        clear_back();
        draw_status();
        draw_text((int)(320 - 8 * strlen(msg)) / 2, 96, msg, 1);
        flip();
        if (back_pressed())
            return 1;
        if (xinput_pressed(&xgame_in, pad, GO))
            return 0;
    }
}

/* The title. Returns the pad that pressed start or fire, or -1 for
 * select or Escape, back to the desktop. */
static int splash(void)
{
    int t = 0, demo_x = 60, demo_dir = 3, demo_p, r, c, p;

    for (;;)
    {
        xgame_read();
        clear_back();
        /* decorative brick rows */
        for (r = 0; r < 3; r++)
            for (c = 0; c < BRICK_COLS; c++)
                draw_sprite(c << 4, 16 + (r << 3), spr_brick, 7,
                            row_color[r * 2]);
        draw_text2x_rainbow(96, 64, "BREAKPAD");
        if ((t & 63) < 44) /* blink */
            draw_text(120, 104, "PRESS FIRE", 1);
        draw_text(72, 124, "LEFT STICK  = SPEED", 8);
        draw_text(72, 136, "RIGHT STICK = POSITION", 8);
        /* bouncing demo ball with a paddle chasing it */
        draw_sprite(demo_x, 162, spr_ball, BALL_W, 1);
        demo_p = demo_x - PADDLE_W / 2 + BALL_W / 2;
        if (demo_p < 0)
            demo_p = 0;
        if (demo_p > 320 - PADDLE_W)
            demo_p = 320 - PADDLE_W;
        draw_paddle(demo_p, 172);
        draw_text3x5(130, 192, "NEILRACKETT.COM", 1);
        flip();
        t++;
        demo_x += demo_dir;
        if (demo_x < 8 || demo_x > 308)
            demo_dir = -demo_dir;
        if (xgame_escape() ||
            xinput_first(&xgame_in, xgame_count(), BACK, -1) >= 0)
            return -1;
        p = xinput_first(&xgame_in, xgame_count(), GO | FIRE, -1);
        if (p >= 0)
            return p;
    }
}

int main(void)
{
    void *old_phys, *old_log, *blk;
    short old_palette[16];
    int old_rez, i;

    old_rez = (int)Getrez();
    if (old_rez == 2)
    {
        (void)Cconws("This game needs a colour monitor (ST low res).\r\n");
        return 1;
    }
    if (!xgame_open("BREAKPAD"))
        return 1;

    blk = (void *)Malloc(SCREEN_SIZE + 256);
    if (!blk)
    {
        (void)Cconws("Out of memory.\r\n");
        return 1;
    }

    old_phys = Physbase();
    old_log = Logbase();
    for (i = 0; i < 16; i++)
        old_palette[i] = Setcolor(i, -1);

    buf[0] = (unsigned char *)old_phys;
    buf[1] = (unsigned char *)(((unsigned long)blk + 255) & ~255UL);
    memset(buf[0], 0, SCREEN_SIZE);
    memset(buf[1], 0, SCREEN_SIZE);
    draw_buf = 1;
    back = buf[1];
    Setscreen(buf[0], buf[0], 0); /* low res */
    (void)Setcolor(0, 0x000);     /* black */
    (void)Setcolor(1, 0x777);     /* white: ball, text */
    (void)Setcolor(2, 0x700);     /* red */
    (void)Setcolor(3, 0x750);     /* orange */
    (void)Setcolor(4, 0x770);     /* yellow */
    (void)Setcolor(5, 0x070);     /* green */
    (void)Setcolor(6, 0x077);     /* cyan: paddle, lives */
    (void)Setcolor(7, 0x707);     /* magenta */
    (void)Setcolor(8, 0x444);     /* grey: status bar line, help */
    for (i = 9; i < 16; i++)
        (void)Setcolor(i, 0x000);

    while ((pad = splash()) >= 0)
    {
        for (;;)
        {
            reset_game();
            while (lives > 0)
            {
                xgame_read();
                if (back_pressed())
                    break;
                play_frame();
                if (brick_count == 0)
                {
                    level++;
                    xgame_feel(pad, 0, 160, 12);
                    reset_level();
                }
                draw_frame();
            }
            if (lives > 0 || wait_go("GAME OVER"))
                break; /* back to the title */
        }
    }

    /* restore everything */
    xgame_close();
    Setscreen(old_log, old_phys, old_rez);
    for (i = 0; i < 16; i++)
        (void)Setcolor(i, old_palette[i]);
    (void)Mfree(blk);

    return 0;
}
