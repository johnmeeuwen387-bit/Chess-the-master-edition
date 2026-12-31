#include "engine.h"
#include <stdlib.h>

static EngineStyle currentStyle = STYLE_GOTHAM;
static BotId currentBot = BOT_BOA_850;

static const char *botNames[BOT_COUNT] = {
    "Pawnling", "Clubber", "Boa Spar", "Tal Jr", "Karpov Wall"
};
static const int botElos[BOT_COUNT] = {400, 650, 850, 1100, 1400};
static const int pieceVals[7] = {0, 100, 320, 330, 500, 900, 20000};

void Engine_SetStyle(EngineStyle style) { currentStyle = style; }
EngineStyle Engine_GetStyle(void) { return currentStyle; }

void Engine_SetBot(BotId bot) { currentBot = (BotId)(bot % BOT_COUNT); }
BotId Engine_GetBot(void) { return currentBot; }
const char *Engine_BotName(BotId bot) { return botNames[bot % BOT_COUNT]; }
int Engine_BotElo(BotId bot) { return botElos[bot % BOT_COUNT]; }

void Clock_Init(ClockState *clk, TimeControlId tc) {
    clk->tc = tc;
    clk->flagged = false;
    switch (tc) {
        case TC_3_0:  clk->whiteMs = 3 * 60 * 1000; clk->blackMs = 3 * 60 * 1000; clk->incMs = 0; break;
        case TC_5_3:  clk->whiteMs = 5 * 60 * 1000; clk->blackMs = 5 * 60 * 1000; clk->incMs = 3000; break;
        case TC_10_0: clk->whiteMs = 10 * 60 * 1000; clk->blackMs = 10 * 60 * 1000; clk->incMs = 0; break;
        default:      clk->whiteMs = 0; clk->blackMs = 0; clk->incMs = 0; break;
    }
}

const char *Clock_Name(TimeControlId tc) {
    switch (tc) {
        case TC_3_0:  return "3+0";
        case TC_5_3:  return "5+3";
        case TC_10_0: return "10+0";
        default:      return "OFF";
    }
}

void Clock_Tick(ClockState *clk, int sideToMove, int elapsedMs) {
    if (!clk || clk->tc == TC_NONE || clk->flagged || elapsedMs <= 0) return;
    if (sideToMove == SIDE_WHITE) {
        clk->whiteMs -= elapsedMs;
        if (clk->whiteMs <= 0) { clk->whiteMs = 0; clk->flagged = true; }
    } else {
        clk->blackMs -= elapsedMs;
        if (clk->blackMs <= 0) { clk->blackMs = 0; clk->flagged = true; }
    }
}

void Clock_OnMove(ClockState *clk, int sideMoved) {
    if (!clk || clk->tc == TC_NONE || clk->incMs <= 0) return;
    if (sideMoved == SIDE_WHITE) clk->whiteMs += clk->incMs;
    else clk->blackMs += clk->incMs;
}

int Engine_Evaluation(const ChessState *g) {
    int score = 0;
    for (int sq = 0; sq < 64; sq++) {
        int p = g->board[sq];
        if (!p) continue;
        int t = p < 0 ? -p : p;
        int v = pieceVals[t];
        int r = sq / 8, f = sq % 8;
        int center = (3 - (r > 3 ? r - 4 : 3 - r)) + (3 - (f > 3 ? f - 4 : 3 - f));
        v += center * 4;
        if (currentStyle == STYLE_TAL && t >= 2 && t <= 5) v += center * 3;
        if (currentStyle == STYLE_KARPOV && t == 6) v += center * 2;
        score += (p > 0) ? v : -v;
    }
    return score;
}

static int move_score_hint(const ChessState *g, const ChessMove *m) {
    int target = g->board[(int)m->to];
    int mover = g->board[(int)m->from];
    int s = 0;
    if (target != 0) {
        int vt = target < 0 ? -target : target;
        int vm = mover < 0 ? -mover : mover;
        s += pieceVals[vt] * 10 - pieceVals[vm];
    }
    if (m->to == 27 || m->to == 28 || m->to == 35 || m->to == 36) s += 20;
    return s;
}

static int alpha_beta(const ChessState *g, int depth, int alpha, int beta, bool maximizing) {
    if (depth <= 0 || g->gameOver) return Engine_Evaluation(g);
    ChessMove moves[128];
    int n = Chess_GenerateLegal(g, moves, 128);
    if (n <= 0) return Engine_Evaluation(g);

    for (int i = 0; i < n && i < 16; i++) {
        int best = i;
        int bestS = move_score_hint(g, &moves[i]);
        for (int j = i + 1; j < n; j++) {
            int sj = move_score_hint(g, &moves[j]);
            if (sj > bestS) { best = j; bestS = sj; }
        }
        if (best != i) { ChessMove tmp = moves[i]; moves[i] = moves[best]; moves[best] = tmp; }
    }

    int limit = n > 24 ? 24 : n;
    if (maximizing) {
        int bestVal = -999999;
        for (int i = 0; i < limit; i++) {
            ChessState next = *g;
            if (!Chess_ApplyMove(&next, &moves[i])) continue;
            int val = alpha_beta(&next, depth - 1, alpha, beta, false);
            if (val > bestVal) bestVal = val;
            if (bestVal > alpha) alpha = bestVal;
            if (beta <= alpha) break;
        }
        return bestVal;
    } else {
        int bestVal = 999999;
        for (int i = 0; i < limit; i++) {
            ChessState next = *g;
            if (!Chess_ApplyMove(&next, &moves[i])) continue;
            int val = alpha_beta(&next, depth - 1, alpha, beta, true);
            if (val < bestVal) bestVal = val;
            if (bestVal < beta) beta = bestVal;
            if (beta <= alpha) break;
        }
        return bestVal;
    }
}

bool Engine_ChooseMove(const ChessState *g, ChessMove *outMove) {
    if (!g || !outMove) return false;
    ChessMove moves[256];
    int n = Chess_GenerateLegal(g, moves, 256);
    if (n <= 0) return false;

    int depth = (currentBot >= BOT_TAL_1100) ? 3 : 2;
    int blunderChance = (currentBot == BOT_PAWNLING_400) ? 45 :
                        (currentBot == BOT_CLUBBER_650) ? 25 :
                        (currentBot == BOT_BOA_850) ? 12 : 4;

    if ((rand() % 100) < blunderChance) {
        *outMove = moves[rand() % n];
        return true;
    }

    bool whiteTurn = (g->sideToMove == SIDE_WHITE);
    int bestScore = whiteTurn ? -999999 : 999999;
    ChessMove bestMove = moves[0];

    for (int i = 0; i < n; i++) {
        ChessState next = *g;
        if (!Chess_ApplyMove(&next, &moves[i])) continue;
        int sc = alpha_beta(&next, depth - 1, -999999, 999999, !whiteTurn);
        sc += (rand() % 15) - 7;
        if (whiteTurn ? (sc > bestScore) : (sc < bestScore)) {
            bestScore = sc;
            bestMove = moves[i];
        }
    }

    *outMove = bestMove;
    return true;
}
