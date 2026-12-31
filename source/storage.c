#include "storage.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <string.h>

#define ROOT "sdmc:/3ds/magician_boa"

static bool make_dir(const char *path) {
    if (mkdir(path, 0777) == 0) return true;
    struct stat st;
    return stat(path, &st) == 0;
}

bool Storage_Init(void) {
    if (!make_dir("sdmc:/3ds")) return false;
    if (!make_dir(ROOT)) return false;
    if (!make_dir(ROOT "/pfp")) return false;
    if (!make_dir(ROOT "/sfx")) return false;
    return true;
}

bool Storage_SaveProfile(const UserProfile *p) {
    if (!p) return false;
    FILE *f = fopen(ROOT "/profile.json", "w");
    if (!f) return false;
    int n = fprintf(f,
                    "{\n  \"username\": \"%s\",\n  \"elo\": %d,\n  \"flair\": %d,\n  \"pfp\": %d,\n  \"theme\": %d\n}\n",
                    p->username, p->elo, p->flair, p->pfp, p->theme);
    return n > 0 && fclose(f) == 0;
}

bool Storage_ExportPGN(const ChessState *s) {
    if (!s) return false;
    FILE *f = fopen(ROOT "/game.pgn", "w");
    if (!f) return false;
    fprintf(f, "[Event \"Magician & Boa LinkHub\"]\n[White \"Magician\"]\n[Black \"Trainer Engine\"]\n[Result \"*\"]\n\n%s *\n", s->san);
    return fclose(f) == 0;
}

bool Storage_AppendMove(const ChessState *s, ChessMove move) {
    (void)s;
    (void)move;
    return true;
}
