#ifndef MODES_H
#define MODES_H

#include <stdbool.h>
#include "chess.h"

typedef enum {
    MODE_PLAY = 0,
    MODE_PUZZLES,
    MODE_STUDY,
    MODE_BLIND,
    MODE_REVIEW
} UIMode;

typedef struct {
    int whiteMs;
    int blackMs;
    int incrementSec;
} ClockState;

typedef struct {
    char fen[128];
    char bestUci[16];
    char hint[64];
} ChessPuzzle;

typedef struct {
    int rushTimerSec;
    int rushScore;
    int rushBest;
    int puzzleStreak;
    int puzzleIndex;

    int studyLine;
    int studyPly;
    bool studyCompleted;

    int blindPoints;
    bool boardHidden;
    char lastBlindSan[16];
} ModeState;

void Clock_Init(ClockState *c, int baseSec, int incrementSec);
void Clock_OnMove(ClockState *c, int sideJustMoved);

void Modes_Init(ModeState *m);
void Modes_Enter(ModeState *m, UIMode mode, ChessState *game);
void Modes_Tick(ModeState *m, int elapsedMs);
const ChessPuzzle *Modes_GetPuzzle(const ModeState *m);
bool Modes_CheckPuzzleMove(ModeState *m, ChessMove move, ChessState *game);
bool Modes_CheckStudyMove(ModeState *m, ChessMove move, ChessState *game);
void Modes_RevealBlind(ModeState *m);
const char *Modes_BlindRank(int points);

#endif
