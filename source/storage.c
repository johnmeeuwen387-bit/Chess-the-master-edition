#include "storage.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static const char *ROOT = "sdmc:/3ds/magician_boa";
static bool sAvailable = false;

static void ensure_dir(const char *path) {
    mkdir(path, 0777);
}

bool Storage_Init(void) {
    ensure_dir("sdmc:/3ds");
    ensure_dir(ROOT);
    ensure_dir("sdmc:/3ds/magician_boa/pfp");
    ensure_dir("sdmc:/3ds/magician_boa/sfx");
    ensure_dir("sdmc:/3ds/magician_boa/pieces");
    ensure_dir("sdmc:/3ds/magician_boa/games");
    FILE *f = fopen("sdmc:/3ds/magician_boa/.probe", "w");
    if (!f) {
        sAvailable = false;
        return false;
    }
    fclose(f);
    sAvailable = true;
    return true;
}

void Storage_SetAvailable(bool available) {
    sAvailable = available;
}

bool Storage_IsAvailable(void) {
    return sAvailable;
}

bool Storage_SaveProfile(const StorageProfile *p) {
    if (!sAvailable || !p) return false;
    FILE *f = fopen("sdmc:/3ds/magician_boa/profile.json", "w");
    if (!f) return false;
    fprintf(f, "{\"username\":\"%s\",\"elo\":%d,\"flair\":%d,\"pfp\":%d,\"frame\":%d,\"theme\":%d,\"pieceSet\":%d}\n",
            p->username, p->elo, p->flair, p->pfp, p->frame, p->theme, p->pieceSet);
    fclose(f);
    return true;
}

bool Storage_ExportSlotPGN(const ChessState *s, int slot) {
    if (!sAvailable || !s) return false;
    int clamped = (slot < 1) ? 1 : (slot > 20 ? 20 : slot);
    char path[128];
    snprintf(path, sizeof(path), "%s/games/game_%02d.pgn", ROOT, clamped);
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fprintf(f, "[Event \"Magician & Boa LinkHub\"]\n[Site \"Nintendo 2DS\"]\n[PlyCount \"%d\"]\n\n%s\n",
            s->moveCount, s->pgnMoves);
    fclose(f);
    return true;
}

bool Storage_ExportPGN(const ChessState *s) {
    if (!sAvailable || !s) return false;
    FILE *f = fopen("sdmc:/3ds/magician_boa/game.pgn", "w");
    if (!f) return false;
    fprintf(f, "[Event \"Magician & Boa LinkHub\"]\n[Site \"Nintendo 2DS\"]\n[PlyCount \"%d\"]\n\n%s\n",
            s->moveCount, s->pgnMoves);
    fclose(f);
    return Storage_ExportSlotPGN(s, 1);
}

bool Storage_AppendMove(const ChessState *s, ChessMove move) {
    if (!sAvailable || !s) return false;
    FILE *f = fopen("sdmc:/3ds/magician_boa/live_session.pgn", "a");
    if (!f) return false;
    char fFile = (char)('a' + (move.from % 8));
    char fRank = (char)('1' + (move.from / 8));
    char tFile = (char)('a' + (move.to % 8));
    char tRank = (char)('1' + (move.to / 8));
    fprintf(f, "%d:%c%c%c%c ", s->moveCount, fFile, fRank, tFile, tRank);
    fclose(f);
    return true;
}

bool Storage_LoadFEN(const char *path, char *outFen, int maxLen) {
    if (!sAvailable || !path || !outFen || maxLen <= 1) return false;
    FILE *f = fopen(path, "r");
    if (!f) return false;
    if (!fgets(outFen, maxLen, f)) { fclose(f); return false; }
    fclose(f);
    outFen[strcspn(outFen, "\r\n")] = '\0';
    return outFen[0] != '\0';
}
