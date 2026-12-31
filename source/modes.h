#ifndef MODES_H
#define MODES_H

#include <stdbool.h>
#include "chess.h"
#include "engine.h"

typedef enum {
    MODE_PLAY = 0,
    MODE_PUZZLES,
    MODE_STUDY,
    MODE_BLIND,
    MODE_REVIEW
} UIMode;

typedef struct {
    int id;
    char fen[128];
    char bestUci[16];
    char hint[64];
} ChessPuzzle;

typedef struct {
    int rushTimerSec;
    int rushScore;
    int rushBest;
    int puzzleStreak;
    int currentPuzzleIdx;
    int studyLineIdx;
    int studyPly;
    bool studyCompleted;
    int blindPoints;
    bool boardHidden;
    char lastBlindSan[16];
    ChessPuzzle puzzles[32];
    int puzzleCount;
} ModeState;

void Modes_Init(ModeState *m);
void Modes_Enter(ModeState *m, UIMode mode, ChessState *game);
void Modes_Tick(ModeState *m, int elapsedMs);
bool Modes_CheckPuzzleMove(ModeState *m, ChessMove move, ChessState *game);
bool Modes_CheckStudyMove(ModeState *m, ChessMove move, ChessState *game);
void Modes_RevealBlind(ModeState *m);
const ChessPuzzle *Modes_GetPuzzle(const ModeState *m);
const char *Modes_BlindRank(int points);
bool Modes_PickBotOpeningMove(BotStyle style, const ChessState *game, ChessMove *outMove);

#endif
