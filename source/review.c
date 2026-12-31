#include "review.h"
#include <stdio.h>
#include <string.h>

static int material_sum(const ChessState *s, int side) {
    static const int val[7] = {0, 1, 3, 3, 5, 9, 0};
    int sum = 0;
    for (int i = 0; i < 64; i++) {
        int p = s->board[i];
        if (side > 0 && p > 0) sum += val[p];
        if (side < 0 && p < 0) sum += val[-p];
    }
    return sum;
}

void Review_Init(ReviewLog *log) {
    memset(log, 0, sizeof(*log));
    log->cursor = -1;
}

void Review_SetStart(ReviewLog *log, const ChessState *start) {
    if (!log || !start) return;
    log->startSnapshot = *start;
    log->hasStart = true;
}

void Review_Record(ReviewLog *log, const ChessState *before, const ChessState *after, const char *san) {
    if (!log || !before || !after || log->count >= 256) return;
    if (!log->hasStart) Review_SetStart(log, before);

    ReviewEntry *e = &log->entries[log->count];
    snprintf(e->san, sizeof(e->san), "%s", san ? san : "?");
    e->evalBefore = before->evalCp;
    e->evalAfter = after->evalCp;
    e->snapshot = *after;

    int moverSign = (before->sideToMove == SIDE_WHITE) ? 1 : -1;
    int delta = (after->evalCp - before->evalCp) * moverSign;
    int matBefore = material_sum(before, moverSign);
    int matAfter = material_sum(after, moverSign);
    bool sacrificed = (matAfter < matBefore);

    if (sacrificed && delta >= 0 && (after->evalCp * moverSign) >= 50) {
        e->cls = MOVE_CLASS_BRILLIANT;
    } else if (delta >= 40) {
        e->cls = MOVE_CLASS_BEST;
    } else if (delta >= -25) {
        e->cls = MOVE_CLASS_GOOD;
    } else if (delta >= -90) {
        e->cls = MOVE_CLASS_INACCURACY;
    } else if (delta >= -220) {
        e->cls = MOVE_CLASS_MISTAKE;
    } else {
        e->cls = MOVE_CLASS_BLUNDER;
    }

    log->cursor = log->count;
    log->count++;
}

void Review_Step(ReviewLog *log, int delta) {
    if (!log || log->count <= 0) return;
    int next = log->cursor + delta;
    if (next < -1) next = -1;
    if (next >= log->count) next = log->count - 1;
    log->cursor = next;
}

int Review_JumpNextBlunder(ReviewLog *log) {
    if (!log || log->count <= 0) return -1;
    for (int i = log->cursor + 1; i < log->count; i++) {
        if (log->entries[i].cls == MOVE_CLASS_BLUNDER || log->entries[i].cls == MOVE_CLASS_MISTAKE) {
            log->cursor = i;
            return i;
        }
    }
    for (int i = 0; i <= log->cursor; i++) {
        if (log->entries[i].cls == MOVE_CLASS_BLUNDER || log->entries[i].cls == MOVE_CLASS_MISTAKE) {
            log->cursor = i;
            return i;
        }
    }
    return log->cursor;
}

const ChessState *Review_GetBoardAtCursor(const ReviewLog *log) {
    if (!log) return NULL;
    if (log->cursor < 0 || log->count == 0) return log->hasStart ? &log->startSnapshot : NULL;
    return &log->entries[log->cursor].snapshot;
}

float Review_ComputeAccuracy(const ReviewLog *log, int side) {
    if (!log || log->count == 0) return 100.0f;
    float total = 0.0f;
    int n = 0;
    for (int i = 0; i < log->count; i++) {
        int moveSide = (i % 2 == 0) ? SIDE_WHITE : SIDE_BLACK;
        if (moveSide != side) continue;
        float w = 100.0f;
        switch (log->entries[i].cls) {
            case MOVE_CLASS_BRILLIANT:  w = 100.0f; break;
            case MOVE_CLASS_BEST:       w = 98.0f;  break;
            case MOVE_CLASS_GOOD:       w = 88.0f;  break;
            case MOVE_CLASS_INACCURACY: w = 72.0f;  break;
            case MOVE_CLASS_MISTAKE:    w = 45.0f;  break;
            case MOVE_CLASS_BLUNDER:    w = 15.0f;  break;
            default:                    w = 85.0f;  break;
        }
        total += w;
        n++;
    }
    return (n > 0) ? (total / (float)n) : 100.0f;
}

const char *Review_ClassLabel(MoveClass cls) {
    switch (cls) {
        case MOVE_CLASS_BRILLIANT:  return "BRILLIANT!!";
        case MOVE_CLASS_BEST:       return "BEST!";
        case MOVE_CLASS_GOOD:       return "GOOD";
        case MOVE_CLASS_INACCURACY: return "INACC?!";
        case MOVE_CLASS_MISTAKE:    return "MISTAKE?";
        case MOVE_CLASS_BLUNDER:    return "BLUNDER??";
        default:                    return "-";
    }
}
