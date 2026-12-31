#ifndef UI_H
#define UI_H

#include <3ds.h>
#include <stdbool.h>
#include "chess.h"
#include "modes.h"
#include "review.h"
#include "engine.h"

typedef enum {
    MODE_PLAY = 0,
    MODE_PUZZLES = 1,
    MODE_STUDY = 2,
    MODE_BLIND = 3,
    MODE_REVIEW = 4
} UIMode;

typedef struct {
    char username[32];
    int elo;
    int flair;
    int pfp;
    int theme;
} UserProfile;

void UI_Init(void);
void UI_Update(ChessState *game, u32 down, u32 held);
void UI_Draw(const ChessState *game, bool sdReady);
UIMode UI_GetMode(void);
const UserProfile *UI_GetProfile(void);
const ClockState *UI_GetClock(void);
const ReviewLog *UI_GetReview(void);
void UI_RecordMoveReview(const ChessState *before, const ChessState *after, const char *san);

#endif
