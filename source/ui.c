#include "ui.h"
#include "storage.h"
#include <stdio.h>
#include <string.h>

static UIMode mode = MODE_PLAY;
static UserProfile profile = {"Magician", 820, 0, 0, 0};
static ModeState modeState;
static ReviewLog reviewLog;
static ClockState clockState;

static int cursor = 12, selected = -1, theme = 0, pieceSet = 0;
static int lastPly = -1;
static int redrawFrames = 2;
static u64 lastTickMs = 0;

static const char *themeNames[5] = {"Green", "Wood", "Night", "2DS", "Neon"};
static const char *modeNames[5] = {"PLAY", "PUZZLE", "STUDY", "BLIND", "REVIEW"};
static const char *pieceSetNames[3] = {"CLASSIC", "HOLLOW", "BOLD"};
static const char *flairNames[4] = {"MAGICIAN", "BOA", "TAL FLAME", "KARPOV WALL"};

typedef struct { u8 r, g, b; } Color;
typedef struct {
    Color bg, panel, lightSq, darkSq, accent, text, muted, cursor, select;
} ThemePalette;

static const ThemePalette palettes[5] = {
    {{18, 28, 22}, {28, 42, 34}, {235, 236, 208}, {115, 149, 82}, {129, 182, 76}, {245, 245, 245}, {170, 190, 175}, {255, 215, 0}, {80, 180, 255}},
    {{38, 24, 16}, {56, 36, 24}, {240, 217, 181}, {181, 136, 99}, {222, 174, 118}, {250, 240, 225}, {200, 175, 150}, {255, 220, 60}, {90, 210, 255}},
    {{14, 16, 24}, {24, 28, 42}, {180, 190, 210}, {65, 78, 110}, {100, 145, 255}, {235, 240, 255}, {140, 155, 190}, {255, 210, 70}, {80, 230, 170}},
    {{235, 238, 242}, {210, 216, 224}, {245, 245, 245}, {120, 155, 205}, {230, 60, 60}, {25, 30, 38}, {90, 100, 115}, {255, 180, 0}, {0, 160, 255}},
    {{10, 10, 18}, {20, 16, 36}, {54, 42, 82}, {24, 18, 44}, {255, 64, 160}, {240, 250, 255}, {140, 190, 220}, {0, 255, 220}, {255, 220, 0}}
};

static const u8 font5x7[][5] = {
    [' '-32] = {0x00,0x00,0x00,0x00,0x00}, ['!'-32] = {0x00,0x00,0x5F,0x00,0x00},
    ['&'-32] = {0x36,0x49,0x55,0x22,0x50}, ['('-32] = {0x00,0x1C,0x22,0x41,0x00},
    [')'-32] = {0x00,0x41,0x22,0x1C,0x00}, ['+'-32] = {0x08,0x08,0x3E,0x08,0x08},
    ['-'-32] = {0x08,0x08,0x08,0x08,0x08}, ['.'-32] = {0x00,0x60,0x60,0x00,0x00},
    ['/'-32] = {0x20,0x10,0x08,0x04,0x02}, ['?'-32] = {0x02,0x01,0x51,0x09,0x06},
    ['0'-32] = {0x3E,0x51,0x49,0x45,0x3E}, ['1'-32] = {0x00,0x42,0x7F,0x40,0x00},
    ['2'-32] = {0x42,0x61,0x51,0x49,0x46}, ['3'-32] = {0x21,0x41,0x45,0x4B,0x31},
    ['4'-32] = {0x18,0x14,0x12,0x7F,0x10}, ['5'-32] = {0x27,0x45,0x45,0x45,0x39},
    ['6'-32] = {0x3C,0x4A,0x49,0x49,0x30}, ['7'-32] = {0x01,0x71,0x09,0x05,0x03},
    ['8'-32] = {0x36,0x49,0x49,0x49,0x36}, ['9'-32] = {0x06,0x49,0x49,0x29,0x1E},
    [':'-32] = {0x00,0x36,0x36,0x00,0x00}, ['#'-32] = {0x14,0x7F,0x14,0x7F,0x14},
    ['A'-32] = {0x7E,0x11,0x11,0x11,0x7E}, ['B'-32] = {0x7F,0x49,0x49,0x49,0x36},
    ['C'-32] = {0x3E,0x41,0x41,0x41,0x22}, ['D'-32] = {0x7F,0x41,0x41,0x22,0x1C},
    ['E'-32] = {0x7F,0x49,0x49,0x49,0x41}, ['F'-32] = {0x7F,0x09,0x09,0x09,0x01},
    ['G'-32] = {0x3E,0x41,0x49,0x49,0x7A}, ['H'-32] = {0x7F,0x08,0x08,0x08,0x7F},
    ['I'-32] = {0x00,0x41,0x7F,0x41,0x00}, ['J'-32] = {0x20,0x40,0x41,0x3F,0x01},
    ['K'-32] = {0x7F,0x08,0x14,0x22,0x41}, ['L'-32] = {0x7F,0x40,0x40,0x40,0x40},
    ['M'-32] = {0x7F,0x02,0x0C,0x02,0x7F}, ['N'-32] = {0x7F,0x04,0x08,0x10,0x7F},
    ['O'-32] = {0x3E,0x41,0x41,0x41,0x3E}, ['P'-32] = {0x7F,0x09,0x09,0x09,0x06},
    ['Q'-32] = {0x3E,0x41,0x51,0x21,0x5E}, ['R'-32] = {0x7F,0x09,0x19,0x29,0x46},
    ['S'-32] = {0x46,0x49,0x49,0x49,0x31}, ['T'-32] = {0x01,0x01,0x7F,0x01,0x01},
    ['U'-32] = {0x3F,0x40,0x40,0x40,0x3F}, ['V'-32] = {0x1F,0x20,0x40,0x20,0x1F},
    ['W'-32] = {0x3F,0x40,0x38,0x40,0x3F}, ['X'-32] = {0x63,0x14,0x08,0x14,0x63},
    ['Y'-32] = {0x07,0x08,0x70,0x08,0x07}, ['Z'-32] = {0x61,0x51,0x49,0x45,0x43}
};

static const u16 pieceSprites[7][12] = {
    {0},
    {0x000,0x000,0x0E0,0x1F0,0x1F0,0x0E0,0x1F0,0x0E0,0x1F0,0x3F8,0x7FC,0x000},
    {0x000,0x0C0,0x1E0,0x3F0,0x770,0x7F0,0x0E0,0x1E0,0x3E0,0x7F0,0x7F8,0x000},
    {0x000,0x040,0x0E0,0x1B0,0x1F0,0x0E0,0x0E0,0x1F0,0x1F0,0x3F8,0x7FC,0x000},
    {0x000,0x6DB,0x6DB,0x7FF,0x3FE,0x1FC,0x1FC,0x1FC,0x3FE,0x7FF,0x7FF,0x000},
    {0x000,0x492,0x5B5,0x3FE,0x3FE,0x1FC,0x1FC,0x1FC,0x3FE,0x7FF,0x7FF,0x000},
    {0x040,0x1F0,0x040,0x3FE,0x7FF,0x7FF,0x3FE,0x1FC,0x3FE,0x7FF,0x7FF,0x000}
};

#define BOARD_X 56
#define BOARD_Y 16
#define SQ_SIZE 26

static void put_px(u8 *fb, int w, int h, int x, int y, Color c) {
    if (x < 0 || x >= w || y < 0 || y >= h) return;
    int idx = (h - 1 - y + x * h) * 3;
    fb[idx + 0] = c.b; fb[idx + 1] = c.g; fb[idx + 2] = c.r;
}

static void fill_rect(u8 *fb, int w, int h, int x, int y, int rw, int rh, Color c) {
    for (int dy = 0; dy < rh; dy++) for (int dx = 0; dx < rw; dx++) put_px(fb, w, h, x + dx, y + dy, c);
}

static void stroke_rect(u8 *fb, int w, int h, int x, int y, int rw, int rh, int t, Color c) {
    fill_rect(fb, w, h, x, y, rw, t, c);
    fill_rect(fb, w, h, x, y + rh - t, rw, t, c);
    fill_rect(fb, w, h, x, y, t, rh, c);
    fill_rect(fb, w, h, x + rw - t, y, t, rh, c);
}

static void draw_circle(u8 *fb, int w, int h, int cx, int cy, int r, Color c) {
    int rr = r * r;
    for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++)
        if (dx * dx + dy * dy <= rr) put_px(fb, w, h, cx + dx, cy + dy, c);
}

static void draw_char(u8 *fb, int w, int h, int x, int y, char ch, Color c, int scale) {
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch < 32 || ch > 126) ch = ' ';
    const u8 *glyph = font5x7[ch - 32];
    for (int col = 0; col < 5; col++) {
        u8 bits = glyph[col];
        for (int row = 0; row < 7; row++)
            if (bits & (1 << row)) fill_rect(fb, w, h, x + col * scale, y + row * scale, scale, scale, c);
    }
}

static void draw_text(u8 *fb, int w, int h, int x, int y, const char *s, Color c, int scale) {
    int cx = x;
    while (*s) { draw_char(fb, w, h, cx, y, *s++, c, scale); cx += 6 * scale; }
}

static void draw_piece(u8 *fb, int w, int h, int sx, int sy, int piece) {
    int t = piece < 0 ? -piece : piece;
    if (t < 1 || t > 6) return;
    bool isWhite = piece > 0;
    Color fill = isWhite ? (Color){248, 248, 242} : (Color){28, 30, 36};
    Color outline = isWhite ? (Color){32, 32, 36} : (Color){225, 225, 232};
    int scale = 2;
    int ox = sx + 1, oy = sy + 1;

    if (pieceSet != 1) {
        for (int r = 0; r < 12; r++) {
            u16 row = pieceSprites[t][r];
            for (int c = 0; c < 12; c++)
                if (row & (1 << (11 - c)))
                    fill_rect(fb, w, h, ox + c * scale - 1, oy + r * scale - 1, scale + 2, scale + 2, outline);
        }
        for (int r = 0; r < 12; r++) {
            u16 row = pieceSprites[t][r];
            for (int c = 0; c < 12; c++)
                if (row & (1 << (11 - c)))
                    fill_rect(fb, w, h, ox + c * scale, oy + r * scale, scale, scale, fill);
        }
    } else {
        for (int r = 0; r < 12; r++) {
            u16 row = pieceSprites[t][r];
            for (int c = 0; c < 12; c++)
                if (row & (1 << (11 - c)))
                    stroke_rect(fb, w, h, ox + c * scale, oy + r * scale, scale, scale, 1, outline);
        }
    }
}

static int board_material(const ChessState *g) {
    static const int vals[7] = {0, 100, 320, 330, 500, 900, 0};
    int sum = 0;
    for (int sq = 0; sq < 64; sq++) {
        int p = g->board[sq];
        if (!p) continue;
        int t = p < 0 ? -p : p;
        if (t >= 1 && t <= 6) sum += (p > 0) ? vals[t] : -vals[t];
    }
    return sum;
}

static void play_sfx_cue(const char *name) {
    char path[128];
    snprintf(path, sizeof(path), "sdmc:/3ds/magician_boa/sfx/%s.wav", name);
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
}

void UI_Init(void) {
    gfxSetDoubleBuffering(GFX_TOP, true);
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    Modes_Init(&modeState);
    Review_Reset(&reviewLog);
    Clock_Init(&clockState, TC_5_3);
    lastTickMs = osGetTime();
    redrawFrames = 2;
    lastPly = -1;
}

UIMode UI_GetMode(void) { return mode; }
const UserProfile *UI_GetProfile(void) { return &profile; }
const ClockState *UI_GetClock(void) { return &clockState; }
const ReviewLog *UI_GetReview(void) { return &reviewLog; }

void UI_RecordMoveReview(const ChessState *before, const ChessState *after, const char *san) {
    int eb = Engine_Evaluation(before);
    int ea = Engine_Evaluation(after);
    int mb = board_material(before);
    int ma = board_material(after);
    int sideMoved = before->sideToMove;

    bool sac = false;
    if (sideMoved == SIDE_WHITE && (ma - mb) <= -250) sac = true;
    if (sideMoved == SIDE_BLACK && (ma - mb) >= 250)  sac = true;

    Review_RecordEx(&reviewLog, after->ply, sideMoved, eb, ea, sac, san);
    Modes_OnMove(&modeState, after, san, (int)mode, true);

    MoveTag tag = reviewLog.entries[reviewLog.count - 1].tag;
    play_sfx_cue(tag == MOVE_TAG_BRILLIANT ? "brilliant" : "move");
}

static int sq_from_touch(touchPosition t) {
    if (t.px < BOARD_X || t.px >= BOARD_X + SQ_SIZE * 8 ||
        t.py < BOARD_Y || t.py >= BOARD_Y + SQ_SIZE * 8) return -1;
    int f = (t.px - BOARD_X) / SQ_SIZE;
    int r = 7 - (t.py - BOARD_Y) / SQ_SIZE;
    if (f < 0 || f > 7 || r < 0 || r > 7) return -1;
    return r * 8 + f;
}

static void cycle_mode(ChessState *g, int delta) {
    mode = (UIMode)((mode + delta + 5) % 5);
    selected = -1;
    Modes_Enter(&modeState, g, (int)mode);
    redrawFrames = 3;
}

void UI_Update(ChessState *g, u32 down, u32 held) {
    (void)held;
    u64 now = osGetTime();
    int elapsed = (lastTickMs > 0 && now > lastTickMs) ? (int)(now - lastTickMs) : 0;
    lastTickMs = now;

    if (mode == MODE_PLAY && !g->gameOver) {
        Clock_Tick(&clockState, g->sideToMove, elapsed);
    }

    if (down) redrawFrames = 3;

    if (down & KEY_X) { cycle_mode(g, 1); }
    if (down & KEY_Y) { theme = (theme + 1) % 5; profile.theme = theme; }
    if (down & KEY_L) {
        if (mode == MODE_REVIEW && reviewLog.cursor > 0) reviewLog.cursor--;
        else if (mode == MODE_STUDY) modeState.studyChapter = (modeState.studyChapter + 3) % Modes_StudyChapterCount();
        else Engine_SetStyle((EngineStyle)((Engine_GetStyle() + 1) % 3));
    }
    if (down & KEY_R) {
        if (mode == MODE_REVIEW && reviewLog.cursor + 1 < reviewLog.count) reviewLog.cursor++;
        else if (mode == MODE_STUDY) modeState.studyChapter = (modeState.studyChapter + 1) % Modes_StudyChapterCount();
        else { Chess_Init(g); selected = -1; lastPly = -1; Review_Reset(&reviewLog); Clock_Init(&clockState, clockState.tc); }
    }
    if (down & KEY_SELECT) {
        if (mode == MODE_BLIND) {
            Modes_RevealBlindBoard(&modeState);
        } else if (mode == MODE_PLAY) {
            Engine_SetBot((BotId)((Engine_GetBot() + 1) % BOT_COUNT));
            Clock_Init(&clockState, (TimeControlId)((clockState.tc + 1) % TC_COUNT));
        } else {
            pieceSet = (pieceSet + 1) % 3;
        }
    }

    if (down & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) {
        if ((down & KEY_LEFT) && (cursor % 8) > 0) cursor--;
        if ((down & KEY_RIGHT) && (cursor % 8) < 7) cursor++;
        if ((down & KEY_UP) && cursor < 56) cursor += 8;
        if ((down & KEY_DOWN) && cursor >= 8) cursor -= 8;
    }

    if (down & KEY_A) {
        if (mode == MODE_BLIND && !modeState.blindBoardVisible) {
            Modes_RevealBlindBoard(&modeState);
        } else if (selected < 0) {
            selected = cursor;
        } else {
            ChessState before = *g;
            ChessMove m = {(int8_t)selected, (int8_t)cursor, 0};
            if (Chess_ApplyMove(g, &m)) {
                Clock_OnMove(&clockState, before.sideToMove);
                UI_RecordMoveReview(&before, g, g->san);
                selected = -1;
            } else {
                selected = cursor;
            }
        }
    }

    if (down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if (t.py >= 220) {
            cycle_mode(g, 1);
        } else if (mode == MODE_BLIND && !modeState.blindBoardVisible) {
            Modes_RevealBlindBoard(&modeState);
        } else {
            int sq = sq_from_touch(t);
            if (sq >= 0) {
                cursor = sq;
                if (selected < 0) {
                    selected = sq;
                } else {
                    ChessState before = *g;
                    ChessMove m = {(int8_t)selected, (int8_t)sq, 0};
                    if (Chess_ApplyMove(g, &m)) {
                        Clock_OnMove(&clockState, before.sideToMove);
                        UI_RecordMoveReview(&before, g, g->san);
                        selected = -1;
                    } else {
                        selected = sq;
                    }
                }
            }
        }
    }

    if (down & KEY_B) selected = -1;
}

void UI_Draw(const ChessState *g, bool sdReady) {
    if (redrawFrames <= 0 && g->ply == lastPly && mode != MODE_PLAY) return;
    if (g->ply != lastPly) { lastPly = g->ply; redrawFrames = 3; }
    if (redrawFrames > 0) redrawFrames--;

    const ThemePalette *pal = &palettes[theme];
    char buf[128];

    u16 tw = 0, th = 0;
    u8 *top = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &th, &tw);
    int W = (int)tw, H = (int)th;
    fill_rect(top, W, H, 0, 0, W, H, pal->bg);

    fill_rect(top, W, H, 0, 0, W, 30, pal->panel);
    fill_rect(top, W, H, 0, 29, W, 2, pal->accent);
    snprintf(buf, sizeof(buf), "LINKHUB STUDIO  [%s]", modeNames[mode]);
    draw_text(top, W, H, 12, 8, buf, pal->text, 2);

    fill_rect(top, W, H, 12, 40, 376, 48, pal->panel);
    snprintf(buf, sizeof(buf), "%s | %d ELO | FLAIR:%s | %s",
             profile.username, profile.elo, flairNames[profile.flair % 4], pieceSetNames[pieceSet]);
    draw_text(top, W, H, 20, 48, buf, pal->text, 1);

    if (mode == MODE_PUZZLES) {
        snprintf(buf, sizeof(buf), "RATING:%d  STREAK:%d  RUSH:%d (BEST %d)",
                 modeState.puzzleRating, modeState.puzzleStreak, modeState.rushScore, modeState.rushBest);
        draw_text(top, W, H, 20, 66, buf, pal->accent, 1);
    } else if (mode == MODE_STUDY) {
        snprintf(buf, sizeof(buf), "BOOK: %s", Modes_StudyTitle(modeState.studyChapter));
        draw_text(top, W, H, 20, 66, buf, pal->accent, 1);
    } else if (mode == MODE_BLIND) {
        BlindRank br = Modes_GetBlindRank(modeState.blindPoints);
        snprintf(buf, sizeof(buf), "PTS:%d  RANK:%s  REVEALS:%d",
                 modeState.blindPoints, Modes_BlindRankName(br), modeState.blindReveals);
        draw_text(top, W, H, 20, 66, buf, pal->accent, 1);
    } else if (mode == MODE_REVIEW) {
        if (reviewLog.count > 0) {
            const ReviewEntry *e = &reviewLog.entries[reviewLog.cursor];
            Color tagCol = (e->tag == MOVE_TAG_BRILLIANT) ? (Color){0, 220, 220} : pal->accent;
            snprintf(buf, sizeof(buf), "REVIEW %d/%d: %s (%s %+d)",
                     reviewLog.cursor + 1, reviewLog.count, e->san, Review_TagName(e->tag), e->delta);
            draw_text(top, W, H, 20, 66, buf, tagCol, 1);
        } else {
            draw_text(top, W, H, 20, 66, "REVIEW: PLAY A GAME FIRST", pal->accent, 1);
        }
    } else {
        snprintf(buf, sizeof(buf), "BOT:%s (%d)  CLK:%s  W:%ds B:%ds",
                 Engine_BotName(Engine_GetBot()), Engine_BotElo(Engine_GetBot()),
                 Clock_Name(clockState.tc), clockState.whiteMs / 1000, clockState.blackMs / 1000);
        draw_text(top, W, H, 20, 66, buf, pal->accent, 1);
    }

    int eval = Engine_Evaluation(g);
    snprintf(buf, sizeof(buf), "EVAL:%+.2f", (float)eval / 100.0f);
    draw_text(top, W, H, 12, 98, buf, pal->text, 1);
    fill_rect(top, W, H, 104, 96, 284, 14, (Color){30, 30, 35});
    int cl = eval > 1000 ? 1000 : (eval < -1000 ? -1000 : eval);
    int ww = 142 + (cl * 142) / 1000;
    fill_rect(top, W, H, 104, 96, ww, 14, (Color){245, 245, 240});
    fill_rect(top, W, H, 246, 96, 2, 14, pal->accent);

    fill_rect(top, W, H, 12, 120, 376, 62, pal->panel);
    if (mode == MODE_STUDY) {
        draw_text(top, W, H, 20, 128, Modes_StudyConcept(modeState.studyChapter), pal->text, 1);
        snprintf(buf, sizeof(buf), "LINE: %s %s %s %s",
                 Modes_StudyMove(modeState.studyChapter, 0),
                 Modes_StudyMove(modeState.studyChapter, 1),
                 Modes_StudyMove(modeState.studyChapter, 2),
                 Modes_StudyMove(modeState.studyChapter, 3));
        draw_text(top, W, H, 20, 150, buf, pal->muted, 1);
    } else if (mode == MODE_PUZZLES) {
        draw_text(top, W, H, 20, 128, Modes_PuzzlePrompt(modeState.puzzleIndex), pal->text, 1);
        draw_text(top, W, H, 20, 150, "SOLVE FOR RATING + RUSH STREAK", pal->muted, 1);
    } else if (mode == MODE_BLIND) {
        snprintf(buf, sizeof(buf), "LAST MOVE: %s", modeState.lastMoveAnnounce);
        draw_text(top, W, H, 20, 128, buf, pal->text, 2);
        draw_text(top, W, H, 20, 154, "A OR SELECT: REVEAL BOARD (-1 PT)", pal->muted, 1);
    } else {
        size_t sanLen = strlen(g->san);
        const char *sanView = sanLen > 54 ? g->san + (sanLen - 54) : g->san;
        draw_text(top, W, H, 20, 128, "MOVES", pal->accent, 1);
        draw_text(top, W, H, 20, 148, g->san[0] ? sanView : "1. (START)", pal->text, 1);
    }

    snprintf(buf, sizeof(buf), "THEME:%s  SD:%s  %s",
             themeNames[theme], sdReady ? "READY" : "OFF", clockState.flagged ? "FLAGGED!" : "OK");
    draw_text(top, W, H, 12, 192, buf, pal->text, 1);

    fill_rect(top, W, H, 0, 214, W, 26, pal->panel);
    draw_text(top, W, H, 12, 223, "X:MODE Y:THEME L/R:BOOK/REV SEL:BOT/SET", pal->muted, 1);

    u16 bw = 0, bh = 0;
    u8 *bot = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &bh, &bw);
    int BW = (int)bw, BH = (int)bh;
    fill_rect(bot, BW, BH, 0, 0, BW, BH, pal->bg);

    if (mode == MODE_BLIND && !modeState.blindBoardVisible) {
        fill_rect(bot, BW, BH, 24, 48, 272, 144, pal->panel);
        stroke_rect(bot, BW, BH, 24, 48, 272, 144, 2, pal->accent);
        draw_text(bot, BW, BH, 78, 72, "BLINDFOLD ACTIVE", pal->text, 2);
        snprintf(buf, sizeof(buf), "MOVE: %s", modeState.lastMoveAnnounce);
        draw_text(bot, BW, BH, 66, 108, buf, pal->accent, 2);
        snprintf(buf, sizeof(buf), "POINTS: %d   RANK: %s",
                 modeState.blindPoints, Modes_BlindRankName(Modes_GetBlindRank(modeState.blindPoints)));
        draw_text(bot, BW, BH, 48, 146, buf, pal->text, 1);
        draw_text(bot, BW, BH, 56, 168, "PRESS A FOR REVEAL (-1 PT)", pal->muted, 1);
        return;
    }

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
            fill_rect(bot, BW, BH, dx, dy, SQ_SIZE, SQ_SIZE, dark ? pal->darkSq : pal->lightSq);

            if (sq == selected) stroke_rect(bot, BW, BH, dx, dy, SQ_SIZE, SQ_SIZE, 2, pal->select);
            if (sq == cursor)   stroke_rect(bot, BW, BH, dx + 1, dy + 1, SQ_SIZE - 2, SQ_SIZE - 2, 2, pal->cursor);

            if (g->board[sq] != 0) draw_piece(bot, BW, BH, dx, dy, g->board[sq]);

            if (selected >= 0) {
                for (int i = 0; i < legalN; i++) {
                    if (legal[i].from == selected && legal[i].to == sq) {
                        if (g->board[sq] == 0) draw_circle(bot, BW, BH, dx + SQ_SIZE / 2, dy + SQ_SIZE / 2, 4, pal->select);
                        else stroke_rect(bot, BW, BH, dx + 2, dy + 2, SQ_SIZE - 4, SQ_SIZE - 4, 2, pal->accent);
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
