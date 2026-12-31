#ifndef UI_H
#define UI_H
#include <3ds.h>
#include "chess.h"
typedef enum { MODE_PLAY=0, MODE_PUZZLES=1, MODE_STUDY=2, MODE_BLINDFOLD=3 } UIMode;
typedef struct { char username[32]; int elo; int flair; int pfp; int theme; } UserProfile;
void UI_Init(void);
void UI_Update(ChessState *game, u32 down, u32 held);
void UI_Draw(const ChessState *game, bool sdReady);
UIMode UI_GetMode(void);
const UserProfile *UI_GetProfile(void);
#endif
