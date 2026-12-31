#ifndef AUDIO_NDSP_H
#define AUDIO_NDSP_H

#include <stdbool.h>

typedef enum {
    AUDIO_CUE_PAWN = 0,
    AUDIO_CUE_KNIGHT,
    AUDIO_CUE_BISHOP,
    AUDIO_CUE_ROOK,
    AUDIO_CUE_QUEEN,
    AUDIO_CUE_KING,
    AUDIO_CUE_CAPTURE,
    AUDIO_CUE_CASTLE,
    AUDIO_CUE_CHECK,
    AUDIO_CUE_MATE,
    AUDIO_CUE_DRAW,
    AUDIO_CUE_PREMOVE,
    AUDIO_CUE_PUZZLE_OK,
    AUDIO_CUE_PUZZLE_BAD,
    AUDIO_CUE_BOOK_PAGE,
    AUDIO_CUE_STYLE
} AudioCueId;

bool Audio_Init(void);
void Audio_Exit(void);
bool Audio_PlayWav(const char *path, float volume);
bool Audio_TryPlayWav(const char *path, float volume);
bool Audio_PlayCue(AudioCueId cue, float volume);

#endif
