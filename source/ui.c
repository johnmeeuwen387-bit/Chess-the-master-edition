#include "ui.h"
#include "engine.h"
#include <stdio.h>
#include <string.h>

static UIMode mode = MODE_PLAY;
static UserProfile profile = {"Magician", 820, 0, 0, 0};
static int cursor = 12, selected = -1, theme = 0, drill = 60;
static int lastPly = -1;
static int redrawFrames = 2;

static const char *themeNames[5] = {"Green", "Wood", "Night", "2DS", "Neon"};
static const char *modeNames[4] = {"PLAY", "PUZZLE", "STUDY", "BLIND"};

typedef struct {
    u8 r, g, b;
} Color;

typedef struct {
    Color bg;
    Color panel;
    Color lightSq;
    Color darkSq;
    Color accent;
    Color text;
    Color muted;
    Color cursor;
    Color select;
} ThemePalette;

static const ThemePalette palettes[5] = {
    /* Green */
    {{18, 28, 22}, {28, 42, 34}, {235, 236, 208}, {115, 149, 82}, {129, 182, 76}, {245, 245, 245}, {170, 190, 175}, {255, 215, 0}, {80, 180, 255}},
    /* Wood */
    {{38, 24, 16}, {56, 36, 24}, {240, 217, 181}, {181, 136, 99}, {222, 174, 118}, {250, 240, 225}, {200, 175, 150}, {255, 220, 60}, {90, 210, 255}},
    /* Night */
    {{14, 16, 24}, {24, 28, 42}, {180, 190, 210}, {65, 78, 110}, {100, 145, 255}, {235, 240, 255}, {140, 155, 190}, {255, 210, 70}, {80, 230, 170}},
    /* 2DS */
    {{235, 238, 242}, {210, 216, 224}, {245, 245, 245}, {120, 155, 205}, {230, 60, 60}, {25, 30, 38}, {90, 100, 115}, {255, 180, 0}, {0, 160, 255}},
    /* Neon */
    {{10, 10, 18}, {20, 16, 36}, {54, 42, 82}, {24, 18, 44}, {255, 64, 160}, {240, 250, 255}, {140, 190, 220}, {0, 255, 220}, {255, 220, 0}}
};

/* Compact 5x7 uppercase/ASCII font (columns 0..4, bit 0 = top row) */
static const u8 font5x7[][5] = {
    [' '-32] = {0x00,0x00,0x00,0x00,0x00},
    ['!'-32] = {0x00,0x00,0x5F,0x00,0x00},
    ['&'-32] = {0x36,0x49,0x55,0x22,0x50},
    ['('-32] = {0x00,0x1C,0x22,0x41,0x00},
    [')'-32] = {0x00,0x41,0x22,0x1C,0x00},
    ['+'-32] = {0x08,0x08,0x3E,0x08,0x08},
    ['-'-32] = {0x08,0x08,0x08,0x08,0x08},
    ['.'-32] = {0x00,0x60,0x60,0x00,0x00},
    ['/'-32] = {0x20,0x10,0x08,0x04,0x02},
    ['0'-32] = {0x3E,0x51,0x49,0x45,0x3E},
    ['1'-32] = {0x00,0x42,0x7F,0x40,0x00},
    ['2'-32] = {0x42,0x61,0x51,0x49,0x46},
    ['3'-32] = {0x21,0x41,0x45,0x4B,0x31},
    ['4'-32] = {0x18,0x14,0x12,0x7F,0x10},
    ['5'-32] = {0x27,0x45,0x45,0x45,0x39},
    ['6'-32] = {0x3C,0x4A,0x49,0x49,0x30},
    ['7'-32] = {0x01,0x71,0x09,0x05,0x03},
    ['8'-32] = {0x36,0x49,0x49,0x49,0x36},
    ['9'-32] = {0x06,0x49,0x49,0x29,0x1E},
    [':'-32] = {0x00,0x36,0x36,0x00,0x00},
    ['='-32] = {0x14,0x14,0x14,0x14,0x14},
    ['A'-32] = {0x7E,0x11,0x11,0x11,0x7E},
    ['B'-32] = {0x7F,0x49,0x49,0x49,0x36},
    ['C'-32] = {0x3E,0x41,0x41,0x41,0x22},
    ['D'-32] = {0x7F,0x41,0x41,0x22,0x1C},
    ['E'-32] = {0x7F,0x49,0x49,0x49,0x41},
    ['F'-32] = {0x7F,0x09,0x09,0x09,0x01},
    ['G'-32] = {0x3E,0x41,0x49,0x49,0x7A},
    ['H'-32] = {0x7F,0x08,0x08,0x08,0x7F},
    ['I'-32] = {0x00,0x41,0x7F,0x41,0x00},
    ['J'-32] = {0x20,0x40,0x41,0x3F,0x01},
    ['K'-32] = {0x7F,0x08,0x14,0x22,0x41},
    ['L'-32] = {0x7F,0x40,0x40,0x40,0x40},
    ['M'-32] = {0x7F,0x02,0x0C,0x02,0x7F},
    ['N'-32] = {0x7F,0x04,0x08,0x10,0x7F},
    ['O'-32] = {0x3E,0x41,0x41,0x41,0x3E},
    ['P'-32] = {0x7F,0x09,0x09,0x09,0x06},
    ['Q'-32] = {0x3E,0x41,0x51,0x21,0x5E},
    ['R'-32] = {0x7F,0x09,0x19,0x29,0x46},
    ['S'-32] = {0x46,0x49,0x49,0x49,0x31},
    ['T'-32] = {0x01,0x01,0x7F,0x01,0x01},
    ['U'-32] = {0x3F,0x40,0x40,0x40,0x3F},
    ['V'-32] = {0x1F,0x20,0x40,0x20,0x1F},
    ['W'-32] = {0x3F,0x40,0x38,0x40,0x3F},
    ['X'-32] = {0x63,0x14,0x08,0x14,0x63},
    ['Y'-32] = {0x07,0x08,0x70,0x08,0x07},
    ['Z'-32] = {0x61,0x51,0x49,0x45,0x43},
    ['['-32] = {0x00,0x7F,0x41,0x41,0x00},
    [']'-32] = {0x00,0x41,0x41,0x7F,0x00},
    ['|'-32] = {0x00,0x00,0x7F,0x00,0x00},
    ['#'-32] = {0x14,0x7F,0x14,0x7F,0x14}
};

/* 12x12 1-bit pixel art chess pieces (indexed by PT_PAWN..PT_KING) */
static const u16 pieceSprites[7][12] = {
    {0},
    /* Pawn */
    {0x000,0x000,0x0E0,0x1F0,0x1F0,0x0E0,0x1F0,0x0E0,0x1F0,0x3F8,0x7FC,0x000},
    /* Knight */
    {0x000,0x0C0,0x1E0,0x3F0,0x770,0x7F0,0x0E0,0x1E0,0x3E0,0x7F0,0x7F8,0x000},
    /* Bishop */
    {0x000,0x040,0x0E0,0x1B0,0x1F0,0x0E0,0x0E0,0x1F0,0x1F0,0x3F8,0x7FC,0x000},
    /* Rook */
    {0x000,0x6DB,0x6DB,0x7FF,0x3FE,0x1FC,0x1FC,0x1FC,0x3FE,0x7FF,0x7FF,0x000},
    /* Queen */
    {0x000,0x492,0x5B5,0x3FE,0x3FE,0x1FC,0x1FC,0x1FC,0x3FE,0x7FF,0x7FF,0x000},
    /* King */
    {0x040,0x1F0,0x040,0x3FE,0x7FF,0x7FF,0x3FE,0x1FC,0x3FE,0x7FF,0x7FF,0x000}
};

/* Bottom board geometry (320x240) */
#define BOARD_X 56
#define BOARD_Y 16
#define SQ_SIZE 26

static void put_px(u8 *fb, int w, int h, int x, int y, Color c) {
    if (x < 0 || x >= w || y < 0 || y >= h) return;
    int idx = (h - 1 - y + x * h) * 3;
    fb[idx + 0] = c.b;
    fb[idx + 1] = c.g;
    fb[idx + 2] = c.r;
}

static void fill_rect(u8 *fb, int w, int h, int x, int y, int rw, int rh, Color c) {
    for (int dy = 0; dy < rh; dy++) {
        for (int dx = 0; dx < rw; dx++) {
            put_px(fb, w, h, x + dx, y + dy, c);
        }
    }
}

static void stroke_rect(u8 *fb, int w, int h, int x, int y, int rw, int rh, int t, Color c) {
    fill_rect(fb, w, h, x, y, rw, t, c);
    fill_rect(fb, w, h, x, y + rh - t, rw, t, c);
    fill_rect(fb, w, h, x, y, t, rh, c);
    fill_rect(fb, w, h, x + rw - t, y, t, rh, c);
}

static void draw_circle(u8 *fb, int w, int h, int cx, int cy, int r, Color c) {
    int rr = r * r;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy <= rr) {
                put_px(fb, w, h, cx + dx, cy + dy, c);
            }
        }
    }
}

static void draw_char(u8 *fb, int w, int h, int x, int y, char ch, Color c, int scale) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch < 32 || ch > 126) ch = ' ';
    const u8 *glyph = font5x7[ch - 32];
    for (int col = 0; col < 5; col++) {
        u8 bits = glyph[col];
        for (int row = 0; row < 7; row++) {
            if (bits & (1 << row)) {
                fill_rect(fb, w, h, x + col * scale, y + row * scale, scale, scale, c);
            }
        }
    }
}

static void draw_text(u8 *fb, int w, int h, int x, int y, const char *s, Color c, int scale) {
    int cx = x;
    while (*s) {
        draw_char(fb, w, h, cx, y, *s++, c, scale);
        cx += 6 * scale;
    }
}

static void draw_piece(u8 *fb, int w, int h, int sx, int sy, int piece) {
    int t = piece < 0 ? -piece : piece;
    if (t < 1 || t > 6) return;
    bool isWhite = piece > 0;
    Color fill = isWhite ? (Color){248, 248, 242} : (Color){28, 30, 36};
    Color outline = isWhite ? (Color){32, 32, 36} : (Color){225, 225, 232};

    int ox = sx + 1;
    int oy = sy + 1;
    for (int r = 0; r < 12; r++) {
        u16 row = pieceSprites[t][r];
        for (int c = 0; c < 12; c++) {
            if (row & (1 << (11 - c))) {
                fill_rect(fb, w, h, ox + c * 2 - 1, oy + r * 2 - 1, 4, 4, outline);
            }
        }
    }
    for (int r = 0; r < 12; r++) {
        u16 row = pieceSprites[t][r];
        for (int c = 0; c < 12; c++) {
            if (row & (1 << (11 - c))) {
                fill_rect(fb, w, h, ox + c * 2, oy + r * 2, 2, 2, fill);
            }
        }
    }
}

void UI_Init(void) {
    gfxSetDoubleBuffering(GFX_TOP, true);
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    redrawFrames = 2;
    lastPly = -1;
}

UIMode UI_GetMode(void) { return mode; }
const UserProfile *UI_GetProfile(void) { return &profile; }

static int sq_from_touch(touchPosition t) {
    if (t.px < BOARD_X || t.px >= BOARD_X + SQ_SIZE * 8 ||
        t.py < BOARD_Y || t.py >= BOARD_Y + SQ_SIZE * 8) {
        return -1;
    }
    int f = (t.px - BOARD_X) / SQ_SIZE;
    int r = 7 - (t.py - BOARD_Y) / SQ_SIZE;
    if (f < 0 || f > 7 || r < 0 || r > 7) return -1;
    return r * 8 + f;
}

void UI_Update(ChessState *g, u32 down, u32 held) {
    (void)held;
    if (!down && g->ply == lastPly) return;
    redrawFrames = 2;

    if (down & KEY_X) { mode = (UIMode)((mode + 1) % 4); selected = -1; }
    if (down & KEY_Y) { theme = (theme + 1) % 5; profile.theme = theme; }
    if (down & KEY_L) { Engine_SetStyle((EngineStyle)((Engine_GetStyle() + 1) % 3)); }
    if (down & KEY_R) { Chess_Init(g); selected = -1; lastPly = -1; }
    if (mode == MODE_BLINDFOLD && drill > 0 && down) drill--;

    if (down & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) {
        if ((down & KEY_LEFT) && (cursor % 8) > 0) cursor--;
        if ((down & KEY_RIGHT) && (cursor % 8) < 7) cursor++;
        if ((down & KEY_UP) && cursor < 56) cursor += 8;
        if ((down & KEY_DOWN) && cursor >= 8) cursor -= 8;
    }

    if (down & KEY_A) {
        if (selected < 0) {
            selected = cursor;
        } else {
            ChessMove m = {(int8_t)selected, (int8_t)cursor, 0};
            if (Chess_ApplyMove(g, &m)) selected = -1;
            else selected = cursor;
        }
    }

    if (down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        int sq = sq_from_touch(t);
        if (sq >= 0) {
            cursor = sq;
            if (selected < 0) {
                selected = sq;
            } else {
                ChessMove m = {(int8_t)selected, (int8_t)sq, 0};
                if (Chess_ApplyMove(g, &m)) selected = -1;
                else selected = sq;
            }
        } else if (t.py > BOARD_Y + SQ_SIZE * 8) {
            mode = (UIMode)((mode + 1) % 4);
            selected = -1;
        }
    }

    if (down & KEY_B) selected = -1;
}

void UI_Draw(const ChessState *g, bool sdReady) {
    if (redrawFrames <= 0 && g->ply == lastPly) return;
    if (g->ply != lastPly) {
        lastPly = g->ply;
        redrawFrames = 2;
    }
    redrawFrames--;

    const ThemePalette *pal = &palettes[theme];

    /* --- TOP SCREEN (400x240) --- */
    u16 tw = 0, th = 0;
    u8 *top = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &th, &tw);
    int W = (int)tw, H = (int)th;
    fill_rect(top, W, H, 0, 0, W, H, pal->bg);

    /* Header bar */
    fill_rect(top, W, H, 0, 0, W, 30, pal->panel);
    fill_rect(top, W, H, 0, 29, W, 2, pal->accent);
    draw_text(top, W, H, 12, 8, "MAGICIAN & BOA CHESS STUDIO", pal->text, 2);

    /* Profile card */
    char buf[96];
    fill_rect(top, W, H, 12, 42, 376, 46, pal->panel);
    snprintf(buf, sizeof(buf), "%s  |  %d ELO  |  %s",
             profile.username, profile.elo, profile.flair == 0 ? "MAGICIAN" : "BOA");
    draw_text(top, W, H, 22, 50, buf, pal->text, 1);

    const char *styleName = Engine_GetStyle() == STYLE_TAL ? "MIKHAIL TAL" :
                            Engine_GetStyle() == STYLE_KARPOV ? "ANATOLY KARPOV" : "GOTHAM TRAINER";
    snprintf(buf, sizeof(buf), "ENGINE: %s   THEME: %s", styleName, themeNames[theme]);
    draw_text(top, W, H, 22, 68, buf, pal->muted, 1);

    /* Evaluation bar */
    int eval = Engine_Evaluation(g);
    snprintf(buf, sizeof(buf), "EVAL: %+.2f", (float)eval / 100.0f);
    draw_text(top, W, H, 12, 100, buf, pal->text, 1);

    int barX = 100, barY = 98, barW = 288, barH = 14;
    fill_rect(top, W, H, barX, barY, barW, barH, (Color){30, 30, 35});
    int clamped = eval;
    if (clamped > 1000) clamped = 1000;
    if (clamped < -1000) clamped = -1000;
    int whiteW = (barW / 2) + (clamped * (barW / 2)) / 1000;
    fill_rect(top, W, H, barX, barY, whiteW, barH, (Color){245, 245, 240});
    fill_rect(top, W, H, barX + barW / 2, barY, 2, barH, pal->accent);

    /* Moves card */
    fill_rect(top, W, H, 12, 124, 376, 52, pal->panel);
    draw_text(top, W, H, 22, 132, "RECENT MOVES", pal->accent, 1);
    size_t sanLen = strlen(g->san);
    const char *sanView = sanLen > 56 ? g->san + (sanLen - 56) : g->san;
    draw_text(top, W, H, 22, 150, g->san[0] ? sanView : "1. (START)", pal->text, 1);

    /* Status & controls footer */
    const char *turnStr = g->gameOver ? "GAME OVER" :
                          (g->sideToMove == SIDE_WHITE ? "WHITE TO MOVE" : "BLACK THINKING");
    snprintf(buf, sizeof(buf), "MODE: %s  |  %s  |  SD: %s",
             modeNames[mode], turnStr, sdReady ? "READY" : "OFFLINE");
    draw_text(top, W, H, 12, 190, buf, pal->text, 1);

    fill_rect(top, W, H, 0, 212, W, 28, pal->panel);
    draw_text(top, W, H, 12, 222, "X:MODE  Y:THEME  L:STYLE  R:RESET  START:QUIT", pal->muted, 1);

    /* --- BOTTOM SCREEN (320x240) --- */
    u16 bw = 0, bh = 0;
    u8 *bot = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &bh, &bw);
    int BW = (int)bw, BH = (int)bh;
    fill_rect(bot, BW, BH, 0, 0, BW, BH, pal->bg);

    /* Board outer frame */
    fill_rect(bot, BW, BH, BOARD_X - 4, BOARD_Y - 4, SQ_SIZE * 8 + 8, SQ_SIZE * 8 + 8, pal->panel);

    ChessMove legal[256];
    int legalN = Chess_GenerateLegal(g, legal, 256);

    for (int r = 7; r >= 0; r--) {
        int dy = BOARD_Y + (7 - r) * SQ_SIZE;
        char rankCh[2] = {(char)('1' + r), '\0'};
        draw_text(bot, BW, BH, BOARD_X - 16, dy + 9, rankCh, pal->muted, 1);

        for (int f = 0; f < 8; f++) {
            int sq = r * 8 + f;
            int dx = BOARD_X + f * SQ_SIZE;
            bool dark = ((r + f) & 1) == 0;
            Color sqCol = dark ? pal->darkSq : pal->lightSq;
            fill_rect(bot, BW, BH, dx, dy, SQ_SIZE, SQ_SIZE, sqCol);

            if (sq == selected) {
                stroke_rect(bot, BW, BH, dx, dy, SQ_SIZE, SQ_SIZE, 2, pal->select);
            }
            if (sq == cursor) {
                stroke_rect(bot, BW, BH, dx + 1, dy + 1, SQ_SIZE - 2, SQ_SIZE - 2, 2, pal->cursor);
            }

            if (g->board[sq] != 0) {
                draw_piece(bot, BW, BH, dx, dy, g->board[sq]);
            }

            /* Legal move dots/rings */
            if (selected >= 0) {
                for (int i = 0; i < legalN; i++) {
                    if (legal[i].from == selected && legal[i].to == sq) {
                        if (g->board[sq] == 0) {
                            draw_circle(bot, BW, BH, dx + SQ_SIZE / 2, dy + SQ_SIZE / 2, 4, pal->select);
                        } else {
                            stroke_rect(bot, BW, BH, dx + 2, dy + 2, SQ_SIZE - 4, SQ_SIZE - 4, 2, pal->accent);
                        }
                        break;
                    }
                }
            }
        }
    }

    for (int f = 0; f < 8; f++) {
        char fileCh[2] = {(char)('A' + f), '\0'};
        draw_text(bot, BW, BH, BOARD_X + f * SQ_SIZE + 10, BOARD_Y + SQ_SIZE * 8 + 6, fileCh, pal->muted, 1);
    }

    if (Chess_InCheck(g, g->sideToMove)) {
        draw_text(bot, BW, BH, 8, 4, "CHECK!", (Color){255, 80, 80}, 1);
    }
}
