#ifndef MODES_H
#define MODES_H

#include <stdbool.h>
#include "chess.h"
#include "engine.h"

typedef enum {
    MODE_PLAY = 0,
    MODE_PUZZLES = 1,
    MODE_STUDY = 2,
    MODE_BLIND = 3,
    MODE_REVIEW = 4
} UIMode;

typedef enum {
    MOTIF_MATE1 = 0,
    MOTIF_FORK,
    MOTIF_PIN,
    MOTIF_SKEWER,
    MOTIF_DISCOVERY,
    MOTIF_BACK_RANK,
    MOTIF_ENDGAME,
    MOTIF_SACRIFICE
} PuzzleMotif;

typedef struct {
    int id;
    int rating;
    PuzzleMotif motif;
    int sideToMove;
    char fen[96];
    char bestUci[8];
    char hint[48];
    const char *styleTag;
} ChessPuzzle;

typedef struct {
    int puzzleRating;
    int puzzleStreak;
    int rushScore;
    int rushBest;
    int rushTimerSec;
    bool rushActive;
    int activePuzzleIdx;
    int recentPuzzleIds[6];
    int recentCursor;

    int studyIndex;
    int studyStep;
    int studyTotalSteps;
    bool studyCompleted;

    int blindPoints;
    int blindReveals;
    bool boardHidden;
    char lastBlindSan[16];
} ModeState;

void Modes_Init(ModeState *m);
void Modes_Enter(ModeState *m, UIMode mode, ChessState *game);
void Modes_Tick(ModeState *m, int elapsedMs);
bool Modes_CheckPuzzleMove(ModeState *m, ChessMove move, ChessState *game);
bool Modes_CheckStudyMove(ModeState *m, ChessMove move, const ChessState *game);
void Modes_RevealBlind(ModeState *m);
const char *Modes_BlindRank(int points);
const ChessPuzzle *Modes_GetPuzzle(const ModeState *m);
const char *Modes_MotifName(PuzzleMotif motif);
bool Modes_LoadCustomPuzzles(ModeState *m, const char *path);
bool Modes_PickBotOpeningMove(BotId bot, const ChessState *game, ChessMove *outMove);

#endif
