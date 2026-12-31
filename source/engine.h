#ifndef ENGINE_H
#define ENGINE_H

#include <stdbool.h>
#include "chess.h"

typedef enum {
    BOT_PAWNLING_600 = 0,
    BOT_TAL_1100,
    BOT_KARPOV_1400,
    BOT_COUNT
} BotId;

typedef struct {
    int whiteMs;
    int blackMs;
    int incrementMs;
    bool running;
} ClockState;

void Clock_Init(ClockState *c, int baseSec, int incSec);
void Clock_Tick(ClockState *c, int sideToMove, int elapsedMs);
void Clock_OnMove(ClockState *c, int moverSide);

void Engine_SetBot(BotId bot);
BotId Engine_GetBot(void);
bool Engine_ChooseMove(const ChessState *s, ChessMove *outMove);

#endif
