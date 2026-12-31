#ifndef STORAGE_H
#define STORAGE_H

#include <stdbool.h>
#include "chess.h"
#include "ui.h"

bool Storage_Init(void);
bool Storage_SaveProfile(const UserProfile *p);
bool Storage_ExportPGN(const ChessState *s);
bool Storage_AppendMove(const ChessState *s, ChessMove move);

#endif
