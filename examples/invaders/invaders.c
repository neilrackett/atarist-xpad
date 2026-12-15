/* SPDX-License-Identifier: BSD-2-Clause */
/* SPDX-FileCopyrightText: 2026 Neil Rackett */

/*
 * Xpad Invaders: Space Invaders for one player, or two side by side, on
 * whatever pads the installed Xpad provider has. Low resolution, so it
 * needs a colour monitor.
 *
 * EXAMPLE GAME. Ported from the INVADERS example of MD/SideBlaster
 * (formerly MD/Sidepad), which hooked the IKBD's joystick vector and
 * read joystick 1; this reads nothing but Xpad, through
 * ../common/xgame.h.
 *
 * Controls, on any pad:
 *
 *   left, right    move your cannon. A pad with analogue sticks moves
 *                  as far as the left one is pushed; the d-pad moves at
 *                  full speed
 *   south, east,   fire. Hold it down to fire whenever your last shot
 *   right shoulder has gone
 *   or trigger
 *   start, south   start, from the title and after the game
 *   select         back: from a game to the title, from the title to
 *                  the desktop. Escape on the keyboard does the same
 *
 * A second player joins at any time by pressing fire on another pad,
 * and gets a cannon of their own. The two share the lives and the
 * score.
 *
 * Rumble, wherever the provider offers it: a tap when your shot hits,
 * a thump when your cannon is hit, and a long one for whoever is
 * playing when the invasion lands.
 *
 * Limitations: a player whose pad goes away keeps their cannon, still,
 * until the game ends.
 */

#include <string.h>

#include "../common/xgame.h"

#define LINE_BYTES 160
#define SCREEN_SIZE 32000L

/* fire, and the buttons that start a game */
#define FIRE (XPAD_SOUTH | XPAD_EAST | XPAD_TR | XPAD_TR2)
#define GO (XPAD_SOUTH | XPAD_START)
#define BACK XPAD_SELECT

#define PLAYERS 2

#define PLAYER_W 13
#define PLAYER_H 8
#define PLAYER_Y 184
#define PLAYER_SPEED 3

#define ALIEN_W 11
#define ALIEN_H 8
#define ALIEN_ROWS 4
#define ALIEN_COLS 8
#define ALIEN_DX 24  /* column pitch */
#define ALIEN_DY 14  /* row pitch */
#define ALIEN_STEP 4 /* horizontal step */
#define ALIEN_DROP 6 /* descent on edge hit */

#define BULLET_W 1
#define BULLET_H 5
#define BULLET_SPEED 6
#define MAX_BOMBS 3
#define BOMB_W 2
#define BOMB_H 6
#define BOMB_SPEED 2

/* --- sprites (16-bit rows, MSB = leftmost pixel) --- */

/* two walk frames, toggled on every group step */
static const unsigned short spr_alien[2][ALIEN_H] = {
    {0x2080, 0x1100, 0x3F80, 0x6EC0, 0xFFE0, 0xBFA0, 0xA0A0, 0x1B00},
    {0x2080, 0x9120, 0xBFA0, 0xEEE0, 0xFFE0, 0x7FC0, 0x2080, 0x4040}};

static const unsigned short spr_player[PLAYER_H] = {
    0x0200, 0x0700, 0x0700, 0x7FF0, 0xFFF8, 0xFFF8, 0xFFF8, 0xFFF8};

static const unsigned short spr_bullet[BULLET_H] = {0x8000, 0x8000, 0x8000,
                                                    0x8000, 0x8000};

static const unsigned short spr_bomb[BOMB_H] = {0x8000, 0x4000, 0x8000,
                                                0x4000, 0x8000, 0x4000};

/* two debris frames for the exploding ship */
static const unsigned short spr_boom[2][PLAYER_H] = {
    {0x1084, 0x4420, 0x1290, 0x844A, 0x2921, 0x4288, 0x1424, 0x8942},
    {0x4212, 0x0920, 0x2409, 0x48A4, 0x1248, 0x9122, 0x2484, 0x4851}};

/* 8x8 font, only the glyphs the game needs */
static const char font_chars[] = "0123456789ACDEFGIMNOPRSVX";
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
    {0x7C, 0xC6, 0xC0, 0xC0, 0xC0, 0xC6, 0x7C, 0x00}, /* C */
    {0xF8, 0xCC, 0xC6, 0xC6, 0xC6, 0xCC, 0xF8, 0x00}, /* D */
    {0xFE, 0xC0, 0xC0, 0xF8, 0xC0, 0xC0, 0xFE, 0x00}, /* E */
    {0xFE, 0xC0, 0xC0, 0xF8, 0xC0, 0xC0, 0xC0, 0x00}, /* F */
    {0x7C, 0xC6, 0xC0, 0xDE, 0xC6, 0xC6, 0x7C, 0x00}, /* G */
    {0x7E, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7E, 0x00}, /* I */
    {0xC6, 0xEE, 0xFE, 0xD6, 0xC6, 0xC6, 0xC6, 0x00}, /* M */
    {0xC6, 0xE6, 0xF6, 0xDE, 0xCE, 0xC6, 0xC6, 0x00}, /* N */
    {0x7C, 0xC6, 0xC6, 0xC6, 0xC6, 0xC6, 0x7C, 0x00}, /* O */
    {0xFC, 0xC6, 0xC6, 0xFC, 0xC0, 0xC0, 0xC0, 0x00}, /* P */
    {0xFC, 0xC6, 0xC6, 0xFC, 0xD8, 0xCC, 0xC6, 0x00}, /* R */
    {0x7C, 0xC6, 0xC0, 0x7C, 0x06, 0xC6, 0x7C, 0x00}, /* S */
    {0xC6, 0xC6, 0xC6, 0xC6, 0x6C, 0x38, 0x10, 0x00}, /* V */
    {0xC6, 0xC6, 0x6C, 0x38, 0x6C, 0xC6, 0xC6, 0x00}, /* X */
};

/* --- screen --- */

static unsigned char *buf[2]; /* double buffer */
static int draw_buf;
static unsigned char *back; /* buffer being drawn into */

/* --- game state --- */

static unsigned char alien_alive[ALIEN_ROWS][ALIEN_COLS];
static int alien_count;
static int gx, gy, gdir, step_timer; /* alien group */
static int anim;                     /* alien walk frame */
static struct
{
    int on;  /* playing                        */
    int pad; /* the Xpad slot playing it        */
    int x;   /* the cannon                      */
    int bullet_x, bullet_y, bullet_on;
} player[PLAYERS];
static struct
{
    int x, y, on;
} bombs[MAX_BOMBS];
static long score;
static int lives, wave;

/* clear planes 0 and 1 (planes 2/3 stay black after init) */
static void clear_back(void)
{
    unsigned long *p = (unsigned long *)back;
    int n = 200 * 20;
    do
    {
        *p = 0; /* plane 0 + plane 1 words */
        p += 2; /* skip planes 2/3 */
    } while (--n);
}

/* OR a sprite into one bitplane; plane 0 = white, plane 1 = green */
static void draw_sprite(int x, int y, const unsigned short *rows, int h,
                        int plane)
{
    unsigned char *p =
        back + (long)y * LINE_BYTES + ((x >> 4) << 3) + (plane << 1);
    int shift = x & 15;
    int last_group = (x >> 4) >= 19;
    int i;

    for (i = 0; i < h; i++)
    {
        unsigned long d = ((unsigned long)rows[i] << 16) >> shift;
        *(unsigned short *)p |= (unsigned short)(d >> 16);
        if ((d & 0xFFFF) && !last_group)
            *(unsigned short *)(p + 8) |= (unsigned short)d;
        p += LINE_BYTES;
    }
}

static void draw_text(int x, int y, const char *s, int plane)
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
                draw_sprite(x, y, rows, 8, plane);
            }
        }
        x += 8;
        s++;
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

/* draw_text at double size (16x16 glyphs) */
static void draw_text2x(int x, int y, const char *s, int plane)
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
                draw_sprite(x, y, rows, 16, plane);
            }
        }
        x += 16;
        s++;
    }
}

static void draw_status(void)
{
    char digits[7];
    long s = score;
    int i;

    for (i = 5; i >= 0; i--)
    {
        digits[i] = (char)('0' + (s % 10));
        s /= 10;
    }
    digits[6] = '\0';
    draw_text(8, 4, "SCORE", 0);
    draw_text(56, 4, digits, 0);
    for (i = 0; i < lives; i++)
        draw_sprite(316 - 18 * (i + 1), 4, spr_player, PLAYER_H, 1);
}

/* A cannon in its player's colour: green for the first, yellow (both
 * planes) for the second. */
static void draw_cannon(int i, const unsigned short *rows, int x)
{
    draw_sprite(x, PLAYER_Y, rows, PLAYER_H, 1);
    if (i == 1)
        draw_sprite(x, PLAYER_Y, rows, PLAYER_H, 0);
}

/* Somebody with a pad who is not yet playing, invited to join. */
static int joinable(void)
{
    int i;

    if (player[1].on)
        return 0;
    for (i = 0; i < xgame_count(); i++)
        if (i != player[0].pad && xinput_here(&xgame_in, i))
            return 1;
    return 0;
}

/* show what was just drawn, start drawing into the other buffer */
static unsigned long frame_count;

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
        if (player[i].on && xinput_pressed(&xgame_in, player[i].pad, BACK))
            b = 1;
    return b;
}

/* --- game logic --- */

static void reset_wave(void)
{
    int i;

    memset(alien_alive, 1, sizeof(alien_alive));
    alien_count = ALIEN_ROWS * ALIEN_COLS;
    gx = 20;
    gy = 32;
    gdir = 1;
    anim = 0;
    step_timer = 1;
    for (i = 0; i < MAX_BOMBS; i++)
        bombs[i].on = 0;
    for (i = 0; i < PLAYERS; i++)
    {
        player[i].bullet_on = 0;
        player[i].x = player[1].on ? (i ? 200 : 107) : (320 - PLAYER_W) / 2;
    }
}

/* A new game for the pad that started it, alone until somebody joins. */
static void reset_game(int pad)
{
    player[0].on = 1;
    player[0].pad = pad;
    player[1].on = 0;
    score = 0;
    lives = 3;
    wave = 0;
    reset_wave();
}

static void alien_bounds(int *lo, int *hi)
{
    int r, c;

    *lo = ALIEN_COLS - 1;
    *hi = 0;
    for (c = 0; c < ALIEN_COLS; c++)
        for (r = 0; r < ALIEN_ROWS; r++)
            if (alien_alive[r][c])
            {
                if (c < *lo)
                    *lo = c;
                if (c > *hi)
                    *hi = c;
            }
}

static void spawn_bomb(void)
{
    int i, r, c;

    for (i = 0; i < MAX_BOMBS; i++)
        if (!bombs[i].on)
            break;
    if (i == MAX_BOMBS)
        return;
    c = (int)(Random() % ALIEN_COLS);
    for (r = ALIEN_ROWS - 1; r >= 0; r--)
        if (alien_alive[r][c])
        {
            bombs[i].on = 1;
            bombs[i].x = gx + c * ALIEN_DX + ALIEN_W / 2;
            bombs[i].y = gy + r * ALIEN_DY + ALIEN_H;
            return;
        }
}

static void draw_aliens(void)
{
    int r, c;

    for (r = 0; r < ALIEN_ROWS; r++)
        for (c = 0; c < ALIEN_COLS; c++)
            if (alien_alive[r][c])
                draw_sprite(gx + c * ALIEN_DX, gy + r * ALIEN_DY,
                            spr_alien[anim], ALIEN_H, 0);
}

static void player_hit(int who)
{
    int i, j;

    lives--;
    xgame_feel(player[who].pad, 255, 160, 25);
    for (i = 0; i < MAX_BOMBS; i++)
        bombs[i].on = 0;
    for (j = 0; j < PLAYERS; j++)
        player[j].bullet_on = 0;
    /* the ship explodes in a flicker of debris; the aliens pause */
    for (i = 0; i < 40; i++)
    {
        xgame_read(); /* so the rumble ends on time */
        clear_back();
        draw_status();
        draw_aliens();
        for (j = 0; j < PLAYERS; j++)
            if (player[j].on && j != who)
                draw_cannon(j, spr_player, player[j].x);
        draw_sprite(player[who].x - 2, PLAYER_Y, spr_boom[(i >> 2) & 1],
                    PLAYER_H, (i >> 3) & 1);
        flip();
    }
}

/* A second player joining: a pad that is not the first presses fire. */
static void check_join(void)
{
    int pad;

    if (player[1].on)
        return;
    pad = xinput_first(&xgame_in, xgame_count(), FIRE | XPAD_START,
                       player[0].pad);
    if (pad < 0)
        return;
    player[1].on = 1;
    player[1].pad = pad;
    player[1].x = player[0].x < 160 ? 200 : 107;
    player[1].bullet_on = 0;
    xgame_feel(pad, 0, 120, 6);
}

/* One player's cannon and shot for a frame. */
static void move_player(int i)
{
    const XPAD_PAD *p = xgame_pad(player[i].pad);
    int r, c;

    player[i].x += xinput_scale(xinput_move(p, XINPUT_LX), PLAYER_SPEED);
    if (player[i].x < 4)
        player[i].x = 4;
    if (player[i].x > 320 - PLAYER_W - 4)
        player[i].x = 320 - PLAYER_W - 4;
    if ((p->buttons & FIRE) && !player[i].bullet_on)
    {
        player[i].bullet_on = 1;
        player[i].bullet_x = player[i].x + PLAYER_W / 2;
        player[i].bullet_y = PLAYER_Y - BULLET_H;
    }

    if (!player[i].bullet_on)
        return;
    player[i].bullet_y -= BULLET_SPEED;
    if (player[i].bullet_y <= 14)
    {
        player[i].bullet_on = 0;
        return;
    }
    for (r = 0; r < ALIEN_ROWS; r++)
        for (c = 0; c < ALIEN_COLS; c++)
        {
            int ax, ay;
            if (!alien_alive[r][c])
                continue;
            ax = gx + c * ALIEN_DX;
            ay = gy + r * ALIEN_DY;
            if (player[i].bullet_x + BULLET_W > ax &&
                player[i].bullet_x < ax + ALIEN_W &&
                player[i].bullet_y + BULLET_H > ay &&
                player[i].bullet_y < ay + ALIEN_H)
            {
                alien_alive[r][c] = 0;
                alien_count--;
                score += (ALIEN_ROWS - r) * 10L;
                player[i].bullet_on = 0;
                xgame_feel(player[i].pad, 0, 90, 3);
                return;
            }
        }
}

static void play_frame(void)
{
    int r, c, i, j;

    check_join();
    for (i = 0; i < PLAYERS; i++)
        if (player[i].on)
            move_player(i);

    /* alien group step */
    if (alien_count > 0 && --step_timer <= 0)
    {
        int lo, hi, nx;

        step_timer = alien_count / 2 + 3 - wave * 2;
        if (step_timer < 1)
            step_timer = 1;
        alien_bounds(&lo, &hi);
        nx = gx + gdir * ALIEN_STEP;
        if (nx + lo * ALIEN_DX < 4 || nx + hi * ALIEN_DX + ALIEN_W > 316)
        {
            gdir = -gdir;
            gy += ALIEN_DROP;
        }
        else
        {
            gx = nx;
        }
        anim ^= 1;
        if ((Random() & 3) == 0)
            spawn_bomb();
        /* invasion complete? */
        for (r = ALIEN_ROWS - 1; r >= 0; r--)
            for (c = 0; c < ALIEN_COLS; c++)
                if (alien_alive[r][c] &&
                    gy + r * ALIEN_DY + ALIEN_H >= PLAYER_Y)
                {
                    lives = 0;
                    for (j = 0; j < PLAYERS; j++)
                        if (player[j].on)
                            xgame_feel(player[j].pad, 255, 255, 50);
                    return;
                }
    }

    /* bombs */
    for (i = 0; i < MAX_BOMBS; i++)
    {
        if (!bombs[i].on)
            continue;
        bombs[i].y += BOMB_SPEED;
        if (bombs[i].y > 200 - BOMB_H)
        {
            bombs[i].on = 0;
            continue;
        }
        for (j = 0; j < PLAYERS; j++)
            if (player[j].on && bombs[i].x + BOMB_W > player[j].x &&
                bombs[i].x < player[j].x + PLAYER_W &&
                bombs[i].y + BOMB_H > PLAYER_Y &&
                bombs[i].y < PLAYER_Y + PLAYER_H)
            {
                bombs[i].on = 0;
                player_hit(j);
                return;
            }
    }
}

static void draw_frame(void)
{
    int i;

    clear_back();
    draw_status();
    draw_aliens();
    for (i = 0; i < PLAYERS; i++)
    {
        if (!player[i].on)
            continue;
        draw_cannon(i, spr_player, player[i].x);
        if (player[i].bullet_on)
            draw_sprite(player[i].bullet_x, player[i].bullet_y, spr_bullet,
                        BULLET_H, 0);
    }
    for (i = 0; i < MAX_BOMBS; i++)
        if (bombs[i].on)
            draw_sprite(bombs[i].x, bombs[i].y, spr_bomb, BOMB_H, 0);
    if (joinable() && (frame_count & 63) < 44)
        draw_text(108, 4 + 8 + 4, "P2 PRESS FIRE", 0);
    flip();
}

/* After the game: a playing pad's start or fire plays again, as the
 * same players. Returns 1 for back to the title. */
static int wait_fire(const char *msg)
{
    int i;

    for (;;)
    {
        xgame_read();
        clear_back();
        draw_status();
        draw_text((int)(320 - 8 * strlen(msg)) / 2, 92, msg, 0);
        flip();
        if (back_pressed())
            return 1;
        for (i = 0; i < PLAYERS; i++)
            if (player[i].on && xinput_pressed(&xgame_in, player[i].pad, GO))
                return 0;
    }
}

/* title screen: big title, marching aliens, blinking prompt.
 * Returns 1 if ESC was hit, 0 when fire starts the game. */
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
static void draw_text3x5(int x, int y, const char *s, int plane)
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
                draw_sprite(x, y, rows, 5, plane);
            }
        }
        x += 4;
        s++;
    }
}

/* The title. Returns the pad that pressed start or fire, or -1 for
 * select or Escape, back to the desktop. */
static int splash(void)
{
    int t = 0, mx = 60, mdir = 1, i, pad;

    for (;;)
    {
        xgame_read();
        clear_back();
        draw_text2x(56, 40, "XPAD INVADERS", 1);
        for (i = 0; i < 5; i++)
            draw_sprite(mx + i * 28, 92, spr_alien[(t >> 4) & 1], ALIEN_H, 0);
        if ((t & 63) < 44) /* blink */
            draw_text(120, 144, "PRESS FIRE", 0);
        draw_text3x5(130, 190, "NEILRACKETT.COM", 0);
        flip();
        t++;
        if ((t & 3) == 0)
        { /* slow drift, bounce at the edges */
            mx += mdir;
            if (mx <= 24 || mx >= 320 - 24 - (4 * 28 + ALIEN_W))
                mdir = -mdir;
        }
        if (xgame_escape() ||
            xinput_first(&xgame_in, xgame_count(), BACK, -1) >= 0)
            return -1;
        pad = xinput_first(&xgame_in, xgame_count(), GO | FIRE, -1);
        if (pad >= 0)
            return pad;
    }
}

int main(void)
{
    void *old_phys, *old_log, *blk;
    short old_palette[16];
    int old_rez, i, pad;

    old_rez = (int)Getrez();
    if (old_rez == 2)
    {
        (void)Cconws("This game needs a colour monitor (ST low res).\r\n");
        return 1;
    }
    if (!xgame_open("XPAD INVADERS"))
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
    (void)Setcolor(0, 0x000);     /* background */
    (void)Setcolor(1, 0x777);     /* plane 0: aliens, shots, text */
    (void)Setcolor(2, 0x070);     /* plane 1: player 1, lives */
    (void)Setcolor(3, 0x773);     /* both: player 2 */

    while ((pad = splash()) >= 0)
    {
        reset_game(pad);
        for (;;)
        {
            while (lives > 0)
            {
                xgame_read();
                if (back_pressed())
                    break;
                play_frame();
                if (alien_count == 0)
                {
                    wave++;
                    for (i = 0; i < PLAYERS; i++)
                        if (player[i].on)
                            xgame_feel(player[i].pad, 0, 140, 10);
                    reset_wave();
                }
                draw_frame();
            }
            if (lives > 0 || wait_fire("GAME OVER"))
                break; /* back to the title */
            score = 0;
            lives = 3;
            wave = 0;
            reset_wave();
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
