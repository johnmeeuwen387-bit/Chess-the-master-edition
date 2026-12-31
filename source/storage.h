#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>
#include "chess.h"

typedef struct {
    char username[32];
    int elo;
    int flair;
    int pfp;
    int frame;
    int theme;
    int pieceSet;
} StorageProfile;

bool Storage_Init(void);
void Storage_SetAvailable(bool available);
bool Storage_IsAvailable(void);
bool Storage_SaveProfile(const StorageProfile *p);
bool Storage_ExportPGN(const ChessState *s);
bool Storage_ExportSlotPGN(const ChessState *s, int slot);
bool Storage_AppendMove(const ChessState *s, ChessMove move);
bool Storage_LoadFEN(const char *path, char *outFen, int maxLen);

#endif
