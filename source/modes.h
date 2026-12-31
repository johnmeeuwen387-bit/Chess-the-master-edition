#ifndef MODES_H
#define MODES_H

#include <stdbool.h>
#include "chess.h"

typedef enum {
    BLIND_RANK_BRONZE = 0,
    BLIND_RANK_SILVER,
    BLIND_RANK_GOLD,
    BLIND_RANK_MASTER,
    BLIND_RANK_GM
} BlindRank;

typedef struct {
    int puzzleRating;
    int puzzleStreak;
    int puzzleBestStreak;
    int rushScore;
    int rushBest;
    int rushTimerSec;
    int puzzleIndex;

    int studyChapter;
    int studyStep;

    int blindPoints;
    int blindReveals;
    bool blindBoardVisible;
    char lastMoveAnnounce[32];
} ModeState;

void Modes_Init(ModeState *m);
void Modes_Enter(ModeState *m, ChessState *g, int mode);
void Modes_OnMove(ModeState *m, const ChessState *g, const char *san, int mode, bool solved);
bool Modes_RevealBlindBoard(ModeState *m);
BlindRank Modes_GetBlindRank(int points);
const char *Modes_BlindRankName(BlindRank r);

int Modes_StudyChapterCount(void);
const char *Modes_StudyTitle(int chapter);
const char *Modes_StudyConcept(int chapter);
int Modes_StudyLineCount(int chapter);
const char *Modes_StudyMove(int chapter, int step);

const char *Modes_PuzzlePrompt(int index);

#endif
