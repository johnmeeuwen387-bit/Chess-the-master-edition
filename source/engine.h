#ifndef ENGINE_H
#define ENGINE_H

#include <stdbool.h>
#include <stdint.h>
#include "chess.h"

typedef enum {
    STYLE_TAL = 0,
    STYLE_KARPOV,
    STYLE_GOTHAM
} EngineStyle;

typedef enum {
    BOT_PAWNLING_400 = 0,
    BOT_CLUBBER_650,
    BOT_BOA_850,
    BOT_TAL_1100,
    BOT_KARPOV_1400,
    BOT_COUNT
} BotId;

typedef enum {
    TC_NONE = 0,
    TC_3_0,
    TC_5_3,
    TC_10_0,
    TC_COUNT
} TimeControlId;

typedef struct {
    TimeControlId tc;
    int whiteMs;
    int blackMs;
    int incMs;
    bool flagged;
} ClockState;

void Engine_SetStyle(EngineStyle style);
EngineStyle Engine_GetStyle(void);

void Engine_SetBot(BotId bot);
BotId Engine_GetBot(void);
const char *Engine_BotName(BotId bot);
int Engine_BotElo(BotId bot);

void Clock_Init(ClockState *clk, TimeControlId tc);
const char *Clock_Name(TimeControlId tc);
void Clock_Tick(ClockState *clk, int sideToMove, int elapsedMs);
void Clock_OnMove(ClockState *clk, int sideMoved);

int Engine_Evaluation(const ChessState *g);
bool Engine_ChooseMove(const ChessState *g, ChessMove *outMove);

#endif
