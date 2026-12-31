#include "review.h"
#include <stdio.h>
#include <string.h>

void Review_Reset(ReviewLog *log) {
    memset(log, 0, sizeof(*log));
}

static MoveTag classify_move(int delta, int evalAfter, int sideMoved, bool sacrificedMaterial) {
    int myEvalAfter = (sideMoved == SIDE_WHITE) ? evalAfter : -evalAfter;

    /* Tightened Brilliant check: real sacrifice + non-negative swing + healthy eval */
    if (sacrificedMaterial && delta >= 0 && myEvalAfter >= 50) {
        return MOVE_TAG_BRILLIANT;
    }
    if (delta >= 80)   return MOVE_TAG_BEST;
    if (delta >= -25)  return MOVE_TAG_GOOD;
    if (delta >= -90)  return MOVE_TAG_INACCURACY;
    if (delta >= -200) return MOVE_TAG_MISTAKE;
    return MOVE_TAG_BLUNDER;
}

void Review_RecordEx(ReviewLog *log, int ply, int sideMoved, int evalBefore, int evalAfter,
                     bool sacrificedMaterial, const char *san) {
    if (!log || log->count >= REVIEW_MAX_MOVES) return;
    ReviewEntry *e = &log->entries[log->count++];

    e->ply = ply;
    e->sideMoved = sideMoved;
    e->evalBefore = evalBefore;
    e->evalAfter = evalAfter;
    e->delta = (sideMoved == SIDE_WHITE) ? (evalAfter - evalBefore) : (evalBefore - evalAfter);
    e->sacrificedMaterial = sacrificedMaterial;
    e->tag = classify_move(e->delta, evalAfter, sideMoved, sacrificedMaterial);

    if (san && san[0]) {
        snprintf(e->san, sizeof(e->san), "%s", san);
    } else {
        snprintf(e->san, sizeof(e->san), "ply%d", ply);
    }
    log->cursor = log->count - 1;
}

void Review_Record(ReviewLog *log, int ply, int evalBefore, int evalAfter, const char *san) {
    int sideMoved = (ply > 0 && ((ply - 1) % 2 == 0)) ? SIDE_WHITE : SIDE_BLACK;
    Review_RecordEx(log, ply, sideMoved, evalBefore, evalAfter, false, san);
}

const char *Review_TagName(MoveTag tag) {
    switch (tag) {
        case MOVE_TAG_BRILLIANT:  return "BRILLIANT!!";
        case MOVE_TAG_BEST:       return "BEST!";
        case MOVE_TAG_GOOD:       return "GOOD";
        case MOVE_TAG_INACCURACY: return "INACC?!";
        case MOVE_TAG_MISTAKE:    return "MISTAKE?";
        case MOVE_TAG_BLUNDER:    return "BLUNDER??";
        default:                  return "-";
    }
}
