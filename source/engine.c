#include "engine.h"
#include <stdlib.h>
#include <string.h>

static BotId sBot = BOT_TAL_1100;

void Clock_Init(ClockState *c, int baseSec, int incSec) {
    if (!c) return;
    c->whiteMs = baseSec * 1000;
    c->blackMs = baseSec * 1000;
    c->incrementMs = incSec * 1000;
    c->running = true;
}

void Clock_Tick(ClockState *c, int sideToMove, int elapsedMs) {
    if (!c || !c->running || elapsedMs <= 0) return;
    if (sideToMove == SIDE_WHITE) {
        c->whiteMs = (c->whiteMs > elapsedMs) ? (c->whiteMs - elapsedMs) : 0;
    } else {
        c->blackMs = (c->blackMs > elapsedMs) ? (c->blackMs - elapsedMs) : 0;
    }
}

void Clock_OnMove(ClockState *c, int moverSide) {
    if (!c) return;
    if (moverSide == SIDE_WHITE) c->whiteMs += c->incrementMs;
    else c->blackMs += c->incrementMs;
}

void Engine_SetBot(BotId bot) {
    sBot = (BotId)(bot % BOT_COUNT);
}

BotId Engine_GetBot(void) {
    return sBot;
}

static int score_move(const ChessState *s, ChessMove m) {
    int victim = s->board[m.to];
    int attacker = s->board[m.from];
    int v = (victim < 0) ? -victim : victim;
    int a = (attacker < 0) ? -attacker : attacker;
    int mvvLva = v * 100 - a * 5;
    if (sBot == BOT_KARPOV_1400) return mvvLva + (m.to >= 27 && m.to <= 36 ? 25 : 0);
    if (sBot == BOT_TAL_1100)    return mvvLva * 2 + (rand() % 35);
    return rand() % 80;
}

bool Engine_ChooseMove(const ChessState *s, ChessMove *outMove) {
    if (!s || !outMove) return false;
    ChessMove moves[256];
    int n = Chess_GenerateLegal(s, moves, 256);
    if (n <= 0) return false;

    int bestIdx = 0;
    int bestScore = score_move(s, moves[0]);
    for (int i = 1; i < n; i++) {
        int sc = score_move(s, moves[i]);
        if (sc > bestScore) {
            bestScore = sc;
            bestIdx = i;
        }
    }
    *outMove = moves[bestIdx];
    return true;
}
