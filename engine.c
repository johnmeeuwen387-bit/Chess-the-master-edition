#include "engine.h"
#include <stdlib.h>

static EngineStyle g_style = STYLE_GOTHAM;
static int nodes = 0;

void Engine_Init(void) {
    g_style = STYLE_GOTHAM;
    nodes = 0;
}

void Engine_SetStyle(EngineStyle s) { g_style = s; }
EngineStyle Engine_GetStyle(void) { return g_style; }

int Engine_Evaluation(const ChessState *s) {
    int v = Chess_Evaluate(s);
    if (g_style == STYLE_KARPOV && Chess_InCheck(s, s->sideToMove)) v -= 18;
    return v;
}

static int search(const ChessState *s, int depth, int alpha, int beta) {
    if (depth == 0) return Engine_Evaluation(s);
    ChessMove moves[256];
    int n = Chess_GenerateLegal(s, moves, 256);
    if (!n) return Chess_InCheck(s, s->sideToMove) ? (-30000 + depth) : 0;
    if (nodes > 18000) return Engine_Evaluation(s);

    int best = -32000;
    for (int i = 0; i < n; i++) {
        ChessState c = *s;
        ChessMove mv = moves[i];
        Chess_ApplyMove(&c, &mv);
        nodes++;
        int v = -search(&c, depth - 1, -beta, -alpha);
        if (v > best) best = v;
        if (v > alpha) alpha = v;
        if (alpha >= beta) break;
    }
    return best;
}

bool Engine_ChooseMove(const ChessState *s, ChessMove *out) {
    if (!s || !out) return false;
    ChessMove moves[256];
    int n = Chess_GenerateLegal(s, moves, 256);
    if (n <= 0) return false;

    nodes = 0;
    int best = -32000;
    int chosen = 0;
    int depth = (g_style == STYLE_TAL) ? 3 : 2;

    for (int i = 0; i < n; i++) {
        ChessState c = *s;
        ChessMove mv = moves[i];
        Chess_ApplyMove(&c, &mv);
        int v = -search(&c, depth - 1, -32000, 32000);
        if (g_style == STYLE_TAL && Chess_InCheck(&c, c.sideToMove)) v += 22;
        if (g_style == STYLE_KARPOV && Chess_InCheck(&c, c.sideToMove)) v -= 12;
        if (v > best) {
            best = v;
            chosen = i;
        }
    }
    *out = moves[chosen];
    return true;
}
