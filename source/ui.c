#include "ui.h"
#include "engine.h"
#include <stdio.h>
#include <string.h>

static PrintConsole topConsole;
static PrintConsole bottomConsole;
static UIMode mode = MODE_PLAY;
static UserProfile profile = {"Magician", 820, 0, 0, 0};
static int cursor = 0, selected = -1, theme = 0, drill = 60;
static int lastPly = -1;
static bool needsRedraw = true;
static const char *themes[] = {"Green", "Wood", "Night", "2DS", "Neon"};
static const char *modes[] = {"PLAY", "PUZZLE", "STUDY", "BLIND"};

void UI_Init(void) {
    consoleInit(GFX_TOP, &topConsole);
    consoleInit(GFX_BOTTOM, &bottomConsole);
    needsRedraw = true;
    lastPly = -1;
}

UIMode UI_GetMode(void) { return mode; }
const UserProfile *UI_GetProfile(void) { return &profile; }

static int sq_from_touch(touchPosition t) {
    if (t.px < 32 || t.px >= 288 || t.py < 12 || t.py >= 220) return -1;
    int f = (t.px - 32) / 32;
    int r = 7 - (t.py - 12) / 26;
    if (f < 0 || f > 7 || r < 0 || r > 7) return -1;
    return r * 8 + f;
}

void UI_Update(ChessState *g, u32 down, u32 held) {
    (void)held;
    if (!down && g->ply == lastPly) return;
    needsRedraw = true;

    if (down & KEY_X) { mode = (UIMode)((mode + 1) % 4); selected = -1; }
    if (down & KEY_Y) { theme = (theme + 1) % 5; profile.theme = theme; }
    if (down & KEY_L) { Engine_SetStyle((EngineStyle)((Engine_GetStyle() + 1) % 3)); }
    if (down & KEY_R) { Chess_Init(g); selected = -1; lastPly = -1; }
    if (mode == MODE_BLINDFOLD && drill > 0 && down) drill--;

    if (down & (KEY_LEFT | KEY_RIGHT | KEY_UP | KEY_DOWN)) {
        if (down & KEY_LEFT && (cursor % 8) > 0) cursor--;
        if (down & KEY_RIGHT && (cursor % 8) < 7) cursor++;
        if (down & KEY_UP && cursor >= 8) cursor -= 8;
        if (down & KEY_DOWN && cursor < 56) cursor += 8;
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
        } else if (t.py > 220) {
            mode = (UIMode)((mode + 1) % 4);
            selected = -1;
        }
    }

    if (down & KEY_B) selected = -1;
}

void UI_Draw(const ChessState *g, bool sdReady) {
    if (!needsRedraw && g->ply == lastPly) return;
    needsRedraw = false;
    lastPly = g->ply;

    consoleSelect(&topConsole);
    consoleClear();
    printf("Magician & Boa: LinkHub Chess Studio\n");
    printf("%s | %d Elo | Flair: %s\n",
           profile.username, profile.elo, profile.flair == 0 ? "Magician" : "Boa");
    printf("Style: %s\n",
           Engine_GetStyle() == STYLE_TAL ? "Mikhail Tal" :
           Engine_GetStyle() == STYLE_KARPOV ? "Anatoly Karpov" : "Gotham Trainer");

    int eval = Engine_Evaluation(g);
    printf("Eval: %+.2f [", (float)eval / 100.0f);
    int bar = eval / 200;
    if (bar > 10) bar = 10;
    if (bar < -10) bar = -10;
    for (int i = -10; i < 10; i++) putchar(i < bar ? '#' : (i == bar ? '|' : '.'));
    printf("]\n");

    size_t sanLen = strlen(g->san);
    const char *sanView = sanLen > 38 ? g->san + (sanLen - 38) : g->san;
    printf("Moves: %s\n", g->san[0] ? sanView : "1. (start)");
    printf("Mode: %s | %s | Theme: %s\n",
           modes[mode], g->gameOver ? "GAME OVER" : "Your turn", themes[theme]);
    printf("X:Mode Y:Theme L:Style R:Reset START:Quit\n");

    consoleSelect(&bottomConsole);
    consoleClear();
    printf("     A  B  C  D  E  F  G  H\n");
    ChessMove legal[256];
    int n = Chess_GenerateLegal(g, legal, 256);

    for (int r = 7; r >= 0; r--) {
        printf("  %d ", r + 1);
        for (int f = 0; f < 8; f++) {
            int sq = r * 8 + f, p = g->board[sq];
            bool dark = ((r + f) & 1) != 0;
            char bg = dark ? '#' : '.';
            char ch = p ? Chess_PieceChar(p) : bg;
            if (p < 0 && ch >= 'A' && ch <= 'Z') ch = (char)(ch - 'A' + 'a');
            if (sq == cursor) printf("[%c]", ch);
            else if (selected == sq) printf("{%c}", ch);
            else printf(" %c ", ch);
        }
        printf(" %d\n", r + 1);
    }
    printf("     A  B  C  D  E  F  G  H\n");

    int legalCount = 0;
    for (int i = 0; i < n; i++) if (legal[i].from == selected) legalCount++;
    printf("Legal: %d | Check: %s\n", legalCount, Chess_InCheck(g, g->sideToMove) ? "YES" : "no");
    printf("A/Touch:Move B:Cancel D-pad:Cursor\n");
    printf("SD: %s | PGN saves on exit\n", sdReady ? "Ready" : "Offline");
}
