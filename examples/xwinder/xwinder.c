/* SPDX-License-Identifier: BSD-2-Clause */
/* SPDX-FileCopyrightText: 2026 Neil Rackett */

/*
 * Xwinder: Snake for one player, or two against each other, on
 * whatever pads the installed Xpad provider has. Low resolution, so it
 * needs a colour monitor.
 *
 * EXAMPLE GAME. Ported from the SIDEWINDER example of MD/SideBlaster
 * (formerly MD/Sidepad), which hooked the IKBD's joystick vector and
 * read joystick 1; this reads nothing but Xpad, through
 * ../common/xgame.h.
 *
 * Steer around the pit, eat the apples, and don't bite yourself, the
 * walls or the other snake. Every apple makes you longer, and every few
 * make both snakes faster.
 *
 * Controls, on any pad:
 *
 *   d-pad or       steer. A stick turns the snake the way it is pushed
 *   left stick     furthest; a snake cannot reverse into itself
 *   south, start   ready, join, start a round
 *   select         back: from a game to the title, from the title to
 *                  the desktop. Escape on the keyboard does the same
 *
 * On the title, the first pad to press south or start is player 1. A
 * second pad pressing south joins as player 2, and either then starts.
 * With one player, the score is the apples eaten. With two, the first
 * snake to crash loses the round, and the wins are counted until you
 * go back to the title; two crashing at once is a draw.
 *
 * Rumble, wherever the provider offers it: a tap when you eat an apple,
 * a thump when your snake crashes, and a long buzz for the winner of a
 * round.
 *
 * Limitations: a player whose pad goes away keeps their snake, going
 * straight on, until it crashes.
 */

#include <string.h>

#include "../common/xgame.h"

#define LINE_BYTES 160
#define SCREEN_SIZE 32000L

/* ready, join and start; and back */
#define GO (XPAD_SOUTH | XPAD_START)
#define BACK XPAD_SELECT

/* how far a stick must be pushed to turn */
#define STEER 40

#define PLAYERS 2

/* 8x8 cells: 40 columns; rows 3..24 are the walled pit */
#define COLS 40
#define ROW_TOP 3
#define ROW_BOT 24
#define MAXLEN 760

#define START_LEN 4
#define GROW_PER 3 /* segments per apple */
#define FOOD_SCORE 10
#define START_SPEED 7 /* frames per step */
#define MIN_SPEED 3
#define SPEEDUP_AT 4 /* apples per speed-up */

/* directions: 0 up, 1 right, 2 down, 3 left */
static const int dirx[4] = {0, 1, 0, -1};
static const int diry[4] = {-1, 0, 1, 0};

/* 8x8 font, only the glyphs the game needs */
static const char font_chars[] = "0123456789ABCDEFGHIJKLMNOPRSTUVWXY=";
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
    {0xC6, 0xC6, 0xC6, 0xD6, 0xFE, 0xEE, 0xC6, 0x00}, /* W */
    {0xC6, 0xC6, 0x6C, 0x38, 0x6C, 0xC6, 0xC6, 0x00}, /* X */
    {0xC6, 0xC6, 0x6C, 0x38, 0x38, 0x38, 0x38, 0x00}, /* Y */
    {0x00, 0x00, 0xFE, 0x00, 0xFE, 0x00, 0x00, 0x00}, /* = */
};

/* rainbow colours for the title letters */
static const int rainbow[6] = {2, 3, 4, 5, 6, 7};

/* 8x8 apple */
static const unsigned char spr_apple[8] = {0x18, 0x10, 0x7C, 0xFE,
                                           0xFE, 0xFE, 0x7C, 0x38};

/* --- screen --- */

static unsigned char *buf[2]; /* double buffer */
static int draw_buf;
static unsigned char *back; /* buffer being drawn into */
static unsigned long frame_count;

/* --- game state --- */

typedef struct
{
    int on, pad;                        /* playing, on which pad */
    int head_color, body_color;         /* the head's is its text's */
    unsigned char x[MAXLEN], y[MAXLEN]; /* segment ring buffer   */
    int head, len, dir, want, growing;
    long score;
    int wins;
} SNAKE;

static SNAKE snake[PLAYERS];
static unsigned char occ[COLS][ROW_BOT + 1]; /* cell occupied by a snake? */
static int fx, fy;                           /* apple cell */
static int speed, apples;

static void clear_back(void)
{
    memset(back, 0, SCREEN_SIZE);
}

/* OR a sprite into every bitplane set in color (palette index 1-15) */
static void draw_sprite(int x, int y, const unsigned short *rows, int h,
                        int color)
{
    unsigned char *p = back + y * LINE_BYTES + ((x >> 4) << 3);
    int shift = x & 15;
    int last_group = (x >> 4) >= 19;
    int i, pl;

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

/* solid 8x8 block at cell (cx, cy) */
static void draw_cell(int cx, int cy, int color)
{
    static const unsigned short solid[8] = {0xFF00, 0xFF00, 0xFF00, 0xFF00,
                                            0xFF00, 0xFF00, 0xFF00, 0xFF00};

    draw_sprite(cx << 3, cy << 3, solid, 8, color);
}

static void draw_apple(int cx, int cy)
{
    unsigned short rows[8];
    int i;

    for (i = 0; i < 8; i++)
        rows[i] = (unsigned short)spr_apple[i] << 8;
    draw_sprite(cx << 3, cy << 3, rows, 8, 2);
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

/* draw_text, centred across the screen */
static void draw_centred(int y, const char *s, int color)
{
    draw_text((int)(320 - 8 * strlen(s)) / 2, y, s, color);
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
        draw_text2x(x, y, one, rainbow[i % 6]);
        x += 16;
        s++;
        i++;
    }
}

static int rnd(int n)
{
    return (int)(Random() % n);
}

/* show what was just drawn, start drawing into the other buffer */
static void flip(void)
{
    frame_count++;
    Setscreen(buf[draw_buf ^ 1], buf[draw_buf], -1);
    draw_buf ^= 1;
    back = buf[draw_buf];
    Vsync();
}

/* select on a playing pad, or Escape: back */
static int back_pressed(void)
{
    int i, b = xgame_escape();

    for (i = 0; i < PLAYERS; i++)
        if (snake[i].on && xinput_pressed(&xgame_in, snake[i].pad, BACK))
            b = 1;
    return b;
}

/* --- game drawing --- */

static void draw_walls(void)
{
    int c, r;

    for (c = 0; c < COLS; c++)
    {
        draw_cell(c, ROW_TOP, 8);
        draw_cell(c, ROW_BOT, 8);
    }
    for (r = ROW_TOP + 1; r < ROW_BOT; r++)
    {
        draw_cell(0, r, 8);
        draw_cell(COLS - 1, r, 8);
    }
}

/* n as a number of digits */
static void digits(char *d, long n, int count)
{
    d[count] = '\0';
    while (count--)
    {
        d[count] = (char)('0' + (n % 10));
        n /= 10;
    }
}

static void draw_status(void)
{
    char d[7];
    int i;

    if (!snake[1].on)
    {
        digits(d, snake[0].score, 6);
        draw_text(8, 8, "SCORE", 1);
        draw_text(56, 8, d, 1);
        digits(d, snake[0].len, 3);
        draw_text(232, 8, "LENGTH", 1);
        draw_text(284, 8, d, 1);
        return;
    }

    for (i = 0; i < PLAYERS; i++)
    {
        int x = i ? 192 : 8;
        int c = snake[i].head_color;

        draw_text(x, 2, i ? "P2" : "P1", c);
        digits(d, snake[i].score, 6);
        draw_text(x + 24, 2, d, c);
        draw_text(x, 12, "WINS", c);
        digits(d, snake[i].wins, 2);
        draw_text(x + 40, 12, d, c);
    }
}

/* head bright, body darker; or all of it in color, if it isn't 0 */
static void draw_snake(const SNAKE *s, int color)
{
    int i, idx = s->head;

    for (i = 0; i < s->len; i++)
    {
        draw_cell(s->x[idx], s->y[idx],
                  color    ? color
                  : i == 0 ? s->head_color
                           : s->body_color);
        if (--idx < 0)
            idx = MAXLEN - 1;
    }
}

static void draw_frame(void)
{
    int i;

    clear_back();
    draw_status();
    draw_walls();
    for (i = 0; i < PLAYERS; i++)
        if (snake[i].on)
            draw_snake(&snake[i], 0);
    draw_apple(fx, fy);
    flip();
}

/* --- game logic --- */

static void place_apple(void)
{
    do
    {
        fx = 1 + rnd(COLS - 2);
        fy = ROW_TOP + 1 + rnd(ROW_BOT - ROW_TOP - 1);
    } while (occ[fx][fy]);
}

/* a snake of START_LEN along row, its head at hx, going dir */
static void lay_snake(SNAKE *s, int hx, int row, int dir)
{
    int i, cx = hx - dirx[dir] * (START_LEN - 1);

    for (i = 0; i < START_LEN; i++)
    {
        s->x[i] = (unsigned char)cx;
        s->y[i] = (unsigned char)row;
        occ[cx][row] = 1;
        cx += dirx[dir];
    }
    s->head = START_LEN - 1;
    s->len = START_LEN;
    s->dir = dir;
    s->want = dir;
    s->growing = 0;
    s->score = 0;
}

static void reset_round(void)
{
    memset(occ, 0, sizeof(occ));
    if (snake[1].on)
    {
        lay_snake(&snake[0], 11, 9, 1);  /* top left, going right */
        lay_snake(&snake[1], 28, 18, 3); /* bottom right, going left */
    }
    else
        lay_snake(&snake[0], 11, 14, 1);
    speed = START_SPEED;
    apples = 0;
    place_apple();
}

/*
 * Latch the way a snake's pad points: the d-pad, or the stick's
 * furthest axis. Pushed diagonally, it turns rather than goes straight
 * on. Reversing is ignored.
 */
static void read_dir(SNAKE *s)
{
    const XPAD_PAD *p = xgame_pad(s->pad);
    int x = xinput_move(p, XINPUT_LX);
    int y = xinput_move(p, XINPUT_LY);
    int ax = x < 0 ? -x : x;
    int ay = y < 0 ? -y : y;
    int d;

    if (ax < STEER && ay < STEER)
        return;
    if (ax > ay || (ax == ay && !(s->dir & 1)))
        d = x < 0 ? 3 : 1;
    else
        d = y < 0 ? 0 : 2;
    if (d != ((s->dir + 2) & 3))
        s->want = d;
}

/* Advance every snake one cell. Returns a bit for each that crashed. */
static int step(void)
{
    int nx[PLAYERS], ny[PLAYERS];
    int i, dead = 0;

    /* where each head goes, and the walls */
    for (i = 0; i < PLAYERS; i++)
    {
        SNAKE *s = &snake[i];

        if (!s->on)
            continue;
        s->dir = s->want;
        nx[i] = s->x[s->head] + dirx[s->dir];
        ny[i] = s->y[s->head] + diry[s->dir];
        if (nx[i] <= 0 || nx[i] >= COLS - 1 || ny[i] <= ROW_TOP ||
            ny[i] >= ROW_BOT)
            dead |= 1 << i;
    }

    /* every tail that moves leaves its cell first */
    for (i = 0; i < PLAYERS; i++)
    {
        SNAKE *s = &snake[i];
        int tail = s->head - s->len + 1;

        if (!s->on || s->growing)
            continue;
        if (tail < 0)
            tail += MAXLEN;
        occ[s->x[tail]][s->y[tail]] = 0;
    }

    /* then a snake, its own or the other, or both heads in one cell */
    for (i = 0; i < PLAYERS; i++)
        if (snake[i].on && !(dead & (1 << i)) && occ[nx[i]][ny[i]])
            dead |= 1 << i;
    if (snake[1].on && !dead && nx[0] == nx[1] && ny[0] == ny[1])
        dead = 3;
    if (dead)
        return dead;

    for (i = 0; i < PLAYERS; i++)
    {
        SNAKE *s = &snake[i];

        if (!s->on)
            continue;
        if (++s->head == MAXLEN)
            s->head = 0;
        s->x[s->head] = (unsigned char)nx[i];
        s->y[s->head] = (unsigned char)ny[i];
        occ[nx[i]][ny[i]] = 1;
        if (s->growing)
        {
            s->growing--;
            s->len++;
        }

        if (nx[i] == fx && ny[i] == fy)
        {
            s->score += FOOD_SCORE;
            s->growing += GROW_PER;
            apples++;
            if (apples % SPEEDUP_AT == 0 && speed > MIN_SPEED)
                speed--;
            xgame_feel(s->pad, 0, 100, 4);
            place_apple();
        }
    }
    return 0;
}

/* flash the snakes that crashed, and shake their pads */
static void death_anim(int dead)
{
    int t, i;

    for (i = 0; i < PLAYERS; i++)
        if (dead & (1 << i))
            xgame_feel(snake[i].pad, 255, 200, 25);

    for (t = 0; t < 24; t++)
    {
        xgame_read(); /* so the rumble ends on time */
        clear_back();
        draw_status();
        draw_walls();
        for (i = 0; i < PLAYERS; i++)
        {
            if (!snake[i].on)
                continue;
            if (!(dead & (1 << i)))
                draw_snake(&snake[i], 0);
            else if (t & 2)
                draw_snake(&snake[i], 2);
        }
        draw_apple(fx, fy);
        flip();
    }
}

/* After a round: a playing pad's south or start plays again, as the
 * same players. Returns 1 for back to the title. */
static int wait_fire(const char *msg, int color)
{
    int i;

    for (;;)
    {
        xgame_read();
        clear_back();
        draw_status();
        draw_walls();
        draw_text2x((int)(320 - 16 * strlen(msg)) / 2, 88, msg, color);
        if ((frame_count & 63) < 44) /* blink */
            draw_centred(128, "PRESS FIRE", 1);
        flip();
        if (back_pressed())
            return 1;
        for (i = 0; i < PLAYERS; i++)
            if (snake[i].on && xinput_pressed(&xgame_in, snake[i].pad, GO))
                return 0;
    }
}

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

/* Somebody with a pad who is not yet playing, invited to join. */
static int joinable(void)
{
    int i;

    if (snake[1].on)
        return 0;
    for (i = 0; i < xgame_count(); i++)
        if (i != snake[0].pad && xinput_here(&xgame_in, i))
            return 1;
    return 0;
}

/*
 * The title, where a snake slithers across behind the name. The first
 * pad to press south or start is player 1, a second pressing south
 * joins as player 2, and either of them pressing it again starts.
 * Returns 0 to play, or 1 for select or Escape, back to the desktop.
 */
static int splash(void)
{
    /* sin(2*pi*k/32) * 256, for the demo snake's wave */
    static const int sin32[32] = {
        0,    50,   98,   142,  181,  213,  236,  251,  256,  251,  236,
        213,  181,  142,  98,   50,   0,    -50,  -98,  -142, -181, -213,
        -236, -251, -256, -251, -236, -213, -181, -142, -98,  -50};
    int i, hx = 0, tick = 0, pad;
    int blink;

    snake[0].on = 0;
    snake[1].on = 0;
    for (;;)
    {
        xgame_read();
        blink = (frame_count & 63) < 44;
        clear_back();
        draw_text2x_rainbow(104, 32, "XWINDER");
        for (i = 0; i < 14; i++)
        {
            int cx = (hx - i + COLS) % COLS;
            int cy = 14 + (sin32[(cx * 3) & 31] * 3 >> 8);
            draw_cell(cx, cy, i == 0 ? 4 : 5);
        }
        draw_apple((hx + 6) % COLS, 14);
        if (!snake[0].on)
        {
            if (blink)
                draw_centred(160, "PRESS FIRE", 1);
        }
        else
        {
            draw_centred(148, "P1 READY", snake[0].head_color);
            if (snake[1].on)
                draw_centred(160, "P2 READY", snake[1].head_color);
            else if (joinable() && blink)
                draw_centred(160, "P2 PRESS FIRE TO JOIN", snake[1].head_color);
            if (blink)
                draw_centred(172, "FIRE TO START", 1);
        }
        draw_text3x5(130, 190, "NEILRACKETT.COM", 1);
        flip();
        if (++tick >= 5)
        {
            tick = 0;
            hx = (hx + 1) % COLS;
        }

        if (xgame_escape() ||
            xinput_first(&xgame_in, xgame_count(), BACK, -1) >= 0)
            return 1;
        if (!snake[0].on)
        {
            pad = xinput_first(&xgame_in, xgame_count(), GO, -1);
            if (pad >= 0)
            {
                snake[0].on = 1;
                snake[0].pad = pad;
                xgame_feel(pad, 0, 120, 6);
            }
            continue;
        }
        for (i = 0; i < PLAYERS; i++)
            if (snake[i].on && xinput_pressed(&xgame_in, snake[i].pad, GO))
                return 0;
        pad = xinput_first(&xgame_in, xgame_count(), GO, snake[0].pad);
        if (pad >= 0)
        {
            snake[1].on = 1;
            snake[1].pad = pad;
            xgame_feel(pad, 0, 120, 6);
        }
    }
}

/* Play rounds until back. Returns when a player goes back. */
static void play(void)
{
    int tick, dead, w;

    snake[0].wins = 0;
    snake[1].wins = 0;
    for (;;)
    {
        reset_round();
        draw_frame();
        tick = 0;
        dead = 0;
        while (!dead)
        {
            xgame_read();
            if (back_pressed())
                return;
            read_dir(&snake[0]);
            if (snake[1].on)
                read_dir(&snake[1]);
            if (++tick >= speed)
            {
                tick = 0;
                dead = step();
                if (!dead)
                    draw_frame();
            }
            else
                Vsync();
        }
        death_anim(dead);

        if (!snake[1].on)
        {
            if (wait_fire("GAME OVER", 2))
                return;
            continue;
        }
        if (dead == 3)
        {
            if (wait_fire("DRAW", 1))
                return;
            continue;
        }
        w = dead == 1 ? 1 : 0;
        snake[w].wins++;
        xgame_feel(snake[w].pad, 160, 255, 40);
        if (wait_fire(w ? "P2 WINS" : "P1 WINS", snake[w].head_color))
            return;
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
    if (!xgame_open("XWINDER"))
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
    (void)Setcolor(1, 0x777);     /* white: text */
    (void)Setcolor(2, 0x700);     /* red: apple, crashes */
    (void)Setcolor(3, 0x750);     /* orange */
    (void)Setcolor(4, 0x770);     /* yellow: player 1's head */
    (void)Setcolor(5, 0x070);     /* green: player 1's body */
    (void)Setcolor(6, 0x077);     /* cyan: player 2's head */
    (void)Setcolor(7, 0x707);     /* magenta */
    (void)Setcolor(8, 0x444);     /* grey: walls */
    (void)Setcolor(9, 0x037);     /* blue: player 2's body */
    for (i = 10; i < 16; i++)
        (void)Setcolor(i, 0x000);

    snake[0].head_color = 4;
    snake[0].body_color = 5;
    snake[1].head_color = 6;
    snake[1].body_color = 9;

    while (!splash())
        play();

    /* restore everything */
    xgame_close();
    Setscreen(old_log, old_phys, old_rez);
    for (i = 0; i < 16; i++)
        (void)Setcolor(i, old_palette[i]);
    (void)Mfree(blk);

    return 0;
}
