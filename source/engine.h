#ifndef ENGINE_H
#define ENGINE_H
#include "chess.h"
typedef enum { STYLE_TAL=0, STYLE_KARPOV=1, STYLE_GOTHAM=2 } EngineStyle;
void Engine_Init(void);
void Engine_SetStyle(EngineStyle style);
EngineStyle Engine_GetStyle(void);
bool Engine_ChooseMove(const ChessState *state, ChessMove *move);
int Engine_Evaluation(const ChessState *state);
#endif
