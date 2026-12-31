#ifndef REVIEW_H
#define REVIEW_H

#include <stdbool.h>
#include "chess.h"

typedef enum {
    MOVE_CLASS_NONE = 0,
    MOVE_CLASS_BRILLIANT,
    MOVE_CLASS_BEST,
    MOVE_CLASS_GOOD,
    MOVE_CLASS_INACCURACY,
    MOVE_CLASS_MISTAKE,
    MOVE_CLASS_BLUNDER
} MoveClass;

typedef struct {
    char san[16];
    int evalBefore;
    int evalAfter;
    MoveClass cls;
    ChessState snapshot;
} ReviewEntry;

typedef struct {
    ReviewEntry entries[256];
    int count;
    int cursor;
    ChessState startSnapshot;
    bool hasStart;
} ReviewLog;

void Review_Init(ReviewLog *log);
void Review_SetStart(ReviewLog *log, const ChessState *start);
void Review_Record(ReviewLog *log, const ChessState *before, const ChessState *after, const char *san);
void Review_Step(ReviewLog *log, int delta);
int Review_JumpNextBlunder(ReviewLog *log);
const ChessState *Review_GetBoardAtCursor(const ReviewLog *log);
float Review_ComputeAccuracy(const ReviewLog *log, int side);
const char *Review_ClassLabel(MoveClass cls);

#endif
