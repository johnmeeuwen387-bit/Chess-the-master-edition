#ifndef REVIEW_H
#define REVIEW_H

#include <stdbool.h>
#include "chess.h"

#define REVIEW_MAX_MOVES 256

typedef enum {
    MOVE_TAG_NONE = 0,
    MOVE_TAG_BRILLIANT,
    MOVE_TAG_BEST,
    MOVE_TAG_GOOD,
    MOVE_TAG_INACCURACY,
    MOVE_TAG_MISTAKE,
    MOVE_TAG_BLUNDER
} MoveTag;

typedef struct {
    int ply;
    int sideMoved;
    int evalBefore;
    int evalAfter;
    int delta;
    bool sacrificedMaterial;
    MoveTag tag;
    char san[16];
} ReviewEntry;

typedef struct {
    int count;
    int cursor;
    ReviewEntry entries[REVIEW_MAX_MOVES];
} ReviewLog;

void Review_Reset(ReviewLog *log);
void Review_Record(ReviewLog *log, int ply, int evalBefore, int evalAfter, const char *san);
void Review_RecordEx(ReviewLog *log, int ply, int sideMoved, int evalBefore, int evalAfter,
                     bool sacrificedMaterial, const char *san);
const char *Review_TagName(MoveTag tag);

#endif
