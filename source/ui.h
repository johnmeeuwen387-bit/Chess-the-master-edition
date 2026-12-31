#ifndef UI_H
#define UI_H

#include <3ds.h>
#include <stdbool.h>
#include "chess.h"
#include "engine.h"
#include "modes.h"
#include "review.h"
#include "storage.h"

typedef enum {
    FRAME_NONE = 0,
    FRAME_BRONZE,
    FRAME_GOLD,
    FRAME_DIAMOND,
    FRAME_NEON,
    FRAME_MII_CREST,
    FRAME_COUNT
} PfpFrameId;

typedef enum {
    PIECE_CLASSIC = 0,
    PIECE_NEO,
    PIECE_WOOD,
    PIECE_BASES,
    PIECE_ICY_SEA,
    PIECE_GLASS,
    PIECE_3D_STAUNTON,
    PIECE_COUNT
} PieceSetId;

typedef enum {
    SFX_MOVE = 0,
    SFX_CAPTURE,
    SFX_CHECK,
    SFX_PUZZLE_OK,
    SFX_PUZZLE_BAD,
    SFX_STYLE
} SfxCue;

void UI_Init(void);
void UI_Exit(void);
void UI_TickModes(int elapsedMs);
void UI_RecordMoveReview(const ChessState *before, const ChessState *after, const char *san);
void UI_Update(ChessState *game, u32 down, u32 held);
void UI_Draw(const ChessState *game, bool sdReady);

UIMode UI_GetMode(void);
ClockState *UI_GetClock(void);
ReviewLog *UI_GetReview(void);
const StorageProfile *UI_GetProfile(void);

#endif
