#include "chess.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int side(int p) { return p > 0 ? SIDE_WHITE : SIDE_BLACK; }
static int abs_piece(int p) { return p < 0 ? -p : p; }
static bool inside(int f, int r) { return f >= 0 && f < 8 && r >= 0 && r < 8; }

char Chess_PieceChar(int p) {
    static const char chars[] = " PNBRQK";
    int t = abs_piece(p);
    return (t >= 1 && t <= 6) ? chars[t] : '.';
}

void Chess_Init(ChessState *s) {
    memset(s, 0, sizeof(*s));
    const int back[8] = {PT_ROOK, PT_KNIGHT, PT_BISHOP, PT_QUEEN, PT_KING, PT_BISHOP, PT_KNIGHT, PT_ROOK};
    for (int f = 0; f < 8; f++) {
        s->board[f] = (int8_t)back[f];
        s->board[8 + f] = PT_PAWN;
        s->board[48 + f] = -PT_PAWN;
        s->board[56 + f] = (int8_t)(-back[f]);
    }
    s->sideToMove = SIDE_WHITE;
    s->castling = 15;
    s->epSquare = 255;
    s->fullmove = 1;
}

bool Chess_IsAttacked(const ChessState *s, int sq, int by) {
    int f = sq % 8, r = sq / 8, pawnDir = (by == SIDE_WHITE) ? 1 : -1;
    int pr = r - pawnDir;
    for (int df = -1; df <= 1; df += 2) {
        if (inside(f + df, pr)) {
            int p = s->board[pr * 8 + f + df];
            if (p == (by == SIDE_WHITE ? PT_PAWN : -PT_PAWN)) return true;
        }
    }
    const int nf[8] = {1, 2, 2, 1, -1, -2, -2, -1};
    const int nr[8] = {2, 1, -1, -2, -2, -1, 1, 2};
    for (int i = 0; i < 8; i++) {
        if (inside(f + nf[i], r + nr[i])) {
            int p = s->board[(r + nr[i]) * 8 + f + nf[i]];
            if (p == (by == SIDE_WHITE ? PT_KNIGHT : -PT_KNIGHT)) return true;
        }
    }
    for (int df = -1; df <= 1; df++) {
        for (int dr = -1; dr <= 1; dr++) {
            if (!df && !dr) continue;
            int x = f + df, y = r + dr;
            bool first = true;
            while (inside(x, y)) {
                int p = s->board[y * 8 + x];
                if (p) {
                    if (side(p) == by) {
                        int t = abs_piece(p);
                        if (first && t == PT_KING) return true;
                        if ((df == 0 || dr == 0) && (t == PT_ROOK || t == PT_QUEEN)) return true;
                        if (df != 0 && dr != 0 && (t == PT_BISHOP || t == PT_QUEEN)) return true;
                    }
                    break;
                }
                first = false;
                x += df;
                y += dr;
            }
        }
    }
    return false;
}

bool Chess_InCheck(const ChessState *s, int who) {
    for (int i = 0; i < 64; i++) {
        if (s->board[i] == (who == SIDE_WHITE ? PT_KING : -PT_KING)) {
            return Chess_IsAttacked(s, i, 1 - who);
        }
    }
    return true;
}

static void push(ChessMove *o, int *n, int cap, int a, int b, int prom) {
    if (*n < cap) {
        o[*n].from = (int8_t)a;
        o[*n].to = (int8_t)b;
        o[*n].promotion = (int8_t)prom;
    }
    (*n)++;
}

static void pseudo(const ChessState *s, ChessMove *o, int *n, int cap) {
    *n = 0;
    int us = s->sideToMove;
    for (int a = 0; a < 64; a++) {
        int p = s->board[a];
        if (!p || side(p) != us) continue;
        int t = abs_piece(p), f = a % 8, r = a / 8, sgn = (us == SIDE_WHITE) ? 1 : -1;
        if (t == PT_PAWN) {
            int nr = r + sgn;
            if (inside(f, nr) && !s->board[nr * 8 + f]) {
                int prom = (nr == 0 || nr == 7) ? PT_QUEEN : 0;
                push(o, n, cap, a, nr * 8 + f, prom);
                if ((r == 1 && us == SIDE_WHITE) || (r == 6 && us == SIDE_BLACK)) {
                    int n2 = r + 2 * sgn;
                    if (!s->board[n2 * 8 + f]) push(o, n, cap, a, n2 * 8 + f, 0);
                }
            }
            for (int df = -1; df <= 1; df += 2) {
                if (inside(f + df, nr)) {
                    int b = nr * 8 + f + df;
                    int q = s->board[b];
                    if ((q && side(q) != us) || (uint8_t)b == s->epSquare) {
                        int prom = (nr == 0 || nr == 7) ? PT_QUEEN : 0;
                        push(o, n, cap, a, b, prom);
                    }
                }
            }
        } else if (t == PT_KNIGHT) {
            const int df[8] = {1, 2, 2, 1, -1, -2, -2, -1};
            const int dr[8] = {2, 1, -1, -2, -2, -1, 1, 2};
            for (int i = 0; i < 8; i++) {
                if (inside(f + df[i], r + dr[i])) {
                    int b = (r + dr[i]) * 8 + f + df[i];
                    if (!s->board[b] || side(s->board[b]) != us) push(o, n, cap, a, b, 0);
                }
            }
        } else {
            const int df0[8] = {1, -1, 0, 0, 1, 1, -1, -1};
            const int dr0[8] = {0, 0, 1, -1, 1, -1, 1, -1};
            for (int d = 0; d < 8; d++) {
                bool diagonal = d >= 4;
                if ((t == PT_BISHOP && !diagonal) || (t == PT_ROOK && diagonal)) continue;
                int x = f + df0[d], y = r + dr0[d];
                while (inside(x, y)) {
                    int b = y * 8 + x, q = s->board[b];
                    if (!q || side(q) != us) push(o, n, cap, a, b, 0);
                    if (q) break;
                    if (t == PT_KING) break;
                    x += df0[d];
                    y += dr0[d];
                }
            }
        }
    }
    if (us == SIDE_WHITE && s->board[4] == PT_KING && !Chess_InCheck(s, us)) {
        if ((s->castling & 1) && !s->board[5] && !s->board[6] &&
            !Chess_IsAttacked(s, 5, SIDE_BLACK) && !Chess_IsAttacked(s, 6, SIDE_BLACK)) {
            push(o, n, cap, 4, 6, 0);
        }
        if ((s->castling & 2) && !s->board[1] && !s->board[2] && !s->board[3] &&
            !Chess_IsAttacked(s, 3, SIDE_BLACK) && !Chess_IsAttacked(s, 2, SIDE_BLACK)) {
            push(o, n, cap, 4, 2, 0);
        }
    }
    if (us == SIDE_BLACK && s->board[60] == -PT_KING && !Chess_InCheck(s, us)) {
        if ((s->castling & 4) && !s->board[61] && !s->board[62] &&
            !Chess_IsAttacked(s, 61, SIDE_WHITE) && !Chess_IsAttacked(s, 62, SIDE_WHITE)) {
            push(o, n, cap, 60, 62, 0);
        }
        if ((s->castling & 8) && !s->board[57] && !s->board[58] && !s->board[59] &&
            !Chess_IsAttacked(s, 59, SIDE_WHITE) && !Chess_IsAttacked(s, 58, SIDE_WHITE)) {
            push(o, n, cap, 60, 58, 0);
        }
    }
}

static void raw_apply(ChessState *s, ChessMove m) {
    int from = m.from, to = m.to;
    int p = s->board[from], captured = s->board[to];
    s->board[to] = (int8_t)p;
    s->board[from] = 0;

    if (abs_piece(p) == PT_PAWN && (uint8_t)to == s->epSquare && captured == 0) {
        s->board[to + (p > 0 ? -8 : 8)] = 0;
    }
    if (m.promotion) {
        s->board[to] = (int8_t)((p > 0 ? 1 : -1) * m.promotion);
    }
    if (abs_piece(p) == PT_KING) {
        if (p > 0) s->castling &= ~3;
        else s->castling &= ~12;
        if (to - from == 2) {
            s->board[to - 1] = s->board[to + 1];
            s->board[to + 1] = 0;
        }
        if (from - to == 2) {
            s->board[to + 1] = s->board[to - 2];
            s->board[to - 2] = 0;
        }
    }
    if (from == 0 || to == 0) s->castling &= ~2;
    if (from == 7 || to == 7) s->castling &= ~1;
    if (from == 56 || to == 56) s->castling &= ~8;
    if (from == 63 || to == 63) s->castling &= ~4;

    s->epSquare = 255;
    if (abs_piece(p) == PT_PAWN && to - from == 16) s->epSquare = (uint8_t)(from + 8);
    if (abs_piece(p) == PT_PAWN && from - to == 16) s->epSquare = (uint8_t)(from - 8);

    s->halfmove = (abs_piece(p) == PT_PAWN || captured) ? 0 : (uint16_t)(s->halfmove + 1);
    if (s->sideToMove == SIDE_BLACK) s->fullmove++;
    s->sideToMove = (uint8_t)(1 - s->sideToMove);
}

int Chess_GenerateLegal(const ChessState *s, ChessMove *out, int cap) {
    ChessMove list[256];
    int n = 0, valid = 0;
    pseudo(s, list, &n, 256);
    if (n > 256) n = 256;
    for (int i = 0; i < n; i++) {
        ChessState c = *s;
        raw_apply(&c, list[i]);
        if (!Chess_InCheck(&c, s->sideToMove)) {
            if (valid < cap) out[valid] = list[i];
            valid++;
        }
    }
    return valid < cap ? valid : cap;
}

static void append_san(char *dst, size_t cap, const char *token) {
    size_t cur = strlen(dst);
    size_t need = strlen(token);
    if (cur + need + 1 < cap) {
        memcpy(dst + cur, token, need + 1);
    }
}

bool Chess_ApplyMove(ChessState *s, ChessMove *m) {
    if (!s || !m) return false;
    ChessMove legal[256];
    int n = Chess_GenerateLegal(s, legal, 256);
    bool found = false;
    for (int i = 0; i < n; i++) {
        if (legal[i].from == m->from && legal[i].to == m->to) {
            m->promotion = legal[i].promotion;
            found = true;
            break;
        }
    }
    if (!found) return false;

    int from = m->from, to = m->to;
    int p = s->board[from], capPiece = s->board[to];
    char san[32];

    if (abs_piece(p) == PT_KING && from == 4 && (to == 6 || to == 2)) {
        snprintf(san, sizeof(san), "%s", to == 6 ? "O-O" : "O-O-O");
    } else if (abs_piece(p) == PT_KING && from == 60 && (to == 62 || to == 58)) {
        snprintf(san, sizeof(san), "%s", to == 62 ? "O-O" : "O-O-O");
    } else {
        int k = 0;
        if (abs_piece(p) != PT_PAWN) san[k++] = Chess_PieceChar(p);
        if (capPiece || (abs_piece(p) == PT_PAWN && from % 8 != to % 8)) {
            if (abs_piece(p) == PT_PAWN) san[k++] = (char)('a' + from % 8);
            san[k++] = 'x';
        }
        san[k++] = (char)('a' + to % 8);
        san[k++] = (char)('1' + to / 8);
        if (m->promotion) {
            san[k++] = '=';
            san[k++] = Chess_PieceChar(m->promotion);
        }
        san[k] = '\0';
    }

    raw_apply(s, *m);
    ChessMove next[256];
    int legalN = Chess_GenerateLegal(s, next, 256);
    if (Chess_InCheck(s, s->sideToMove)) {
        size_t l = strlen(san);
        if (l + 2 < sizeof(san)) {
            san[l] = (legalN == 0) ? '#' : '+';
            san[l + 1] = '\0';
        }
    }

    if (s->ply < 120) {
        if (s->san[0] != '\0') append_san(s->san, sizeof(s->san), " ");
        if (s->sideToMove == SIDE_BLACK) {
            char b[48];
            snprintf(b, sizeof(b), "%lu. %s", (unsigned long)s->fullmove, san);
            append_san(s->san, sizeof(s->san), b);
        } else {
            append_san(s->san, sizeof(s->san), san);
        }
    }

    s->ply++;
    if (legalN == 0) s->gameOver = true;
    return true;
}

int Chess_Evaluate(const ChessState *s) {
    static const int val[7] = {0, 100, 320, 330, 500, 900, 20000};
    int score = 0;
    for (int i = 0; i < 64; i++) {
        int p = s->board[i];
        if (!p) continue;
        int sign = p > 0 ? 1 : -1;
        int t = abs_piece(p), f = i % 8, r = i / 8;
        int center = 6 - (abs(3 - f) + abs(3 - r));
        int bonus = (t == PT_PAWN) ? r * 3 : (t == PT_KNIGHT) ? center * 7 : (t == PT_BISHOP) ? center * 3 : 0;
        score += sign * (val[t] + bonus);
    }
    return s->sideToMove == SIDE_WHITE ? score : -score;
}
