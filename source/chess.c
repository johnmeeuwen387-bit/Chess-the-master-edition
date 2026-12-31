#include "chess.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int piece_val(int p) {
    static const int v[7] = {0, 100, 320, 330, 500, 900, 0};
    int a = (p < 0) ? -p : p;
    return (a >= 0 && a <= 6) ? v[a] : 0;
}

static char promo_char(int promoType) {
    switch (promoType) {
        case 2: return 'N';
        case 3: return 'B';
        case 4: return 'R';
        case 5: return 'Q';
        default: return 'Q';
    }
}

static int char_to_piece(char c) {
    switch (c) {
        case 'P': return 1;  case 'p': return -1;
        case 'N': return 2;  case 'n': return -2;
        case 'B': return 3;  case 'b': return -3;
        case 'R': return 4;  case 'r': return -4;
        case 'Q': return 5;  case 'q': return -5;
        case 'K': return 6;  case 'k': return -6;
        default:  return 0;
    }
}

static void sq_to_coord(int sq, char out[3]) {
    out[0] = (char)('a' + (sq % 8));
    out[1] = (char)('1' + (sq / 8));
    out[2] = '\0';
}

void Chess_Init(ChessState *s) {
    static const int startRow[8] = {4, 2, 3, 5, 6, 3, 2, 4};
    memset(s, 0, sizeof(*s));
    for (int f = 0; f < 8; f++) {
        s->board[f] = startRow[f];
        s->board[8 + f] = 1;
        s->board[48 + f] = -1;
        s->board[56 + f] = -startRow[f];
    }
    s->sideToMove = SIDE_WHITE;
    s->epSquare = -1;
    s->castlingRights = 0x0F;
    s->moveCount = 0;
    s->halfmoveClock = 0;
    s->evalCp = 0;
    s->gameOver = false;
    s->inCheck = false;
    s->result = RESULT_ONGOING;
    strcpy(s->san, "-");
    s->pgnMoves[0] = '\0';
}

bool Chess_LoadFEN(ChessState *s, const char *fen) {
    if (!s || !fen || !fen[0]) return false;
    memset(s, 0, sizeof(*s));
    s->epSquare = -1;
    s->result = RESULT_ONGOING;

    int rank = 7, file = 0;
    const char *p = fen;
    while (*p && *p != ' ') {
        if (*p == '/') {
            rank--;
            file = 0;
        } else if (isdigit((unsigned char)*p)) {
            file += (*p - '0');
        } else {
            int piece = char_to_piece(*p);
            if (piece != 0 && rank >= 0 && rank < 8 && file >= 0 && file < 8) {
                s->board[rank * 8 + file] = piece;
            }
            file++;
        }
        p++;
    }

    while (*p == ' ') p++;
    s->sideToMove = (*p == 'b') ? SIDE_BLACK : SIDE_WHITE;
    while (*p && *p != ' ') p++;

    while (*p == ' ') p++;
    while (*p && *p != ' ') {
        if (*p == 'K') s->castlingRights |= 1;
        if (*p == 'Q') s->castlingRights |= 2;
        if (*p == 'k') s->castlingRights |= 4;
        if (*p == 'q') s->castlingRights |= 8;
        p++;
    }

    while (*p == ' ') p++;
    if (*p >= 'a' && *p <= 'h' && *(p + 1) >= '1' && *(p + 1) <= '8') {
        s->epSquare = (*(p + 1) - '1') * 8 + (*p - 'a');
    }
    while (*p && *p != ' ') p++;

    while (*p == ' ') p++;
    if (isdigit((unsigned char)*p)) {
        s->halfmoveClock = atoi(p);
    }

    s->inCheck = Chess_InCheck(s, s->sideToMove);
    strcpy(s->san, "-");
    s->evalCp = Chess_Evaluate(s);
    return true;
}

int Chess_Evaluate(const ChessState *s) {
    int score = 0;
    for (int i = 0; i < 64; i++) {
        int p = s->board[i];
        if (p > 0) score += piece_val(p);
        else if (p < 0) score -= piece_val(p);
    }
    return score;
}

bool Chess_IsInsufficientMaterial(const ChessState *s) {
    int wMinor = 0, bMinor = 0;
    for (int i = 0; i < 64; i++) {
        int p = s->board[i];
        int type = (p < 0) ? -p : p;
        if (type == 1 || type == 4 || type == 5) return false;
        if (type == 2 || type == 3) {
            if (p > 0) wMinor++;
            else bMinor++;
        }
    }
    return (wMinor <= 1 && bMinor <= 1);
}

bool Chess_IsSquareAttacked(const ChessState *s, int sq, int bySide) {
    int r = sq / 8, f = sq % 8;

    int pDir = (bySide > 0) ? -1 : 1;
    for (int df = -1; df <= 1; df += 2) {
        int nr = r + pDir, nf = f + df;
        if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
            int p = s->board[nr * 8 + nf];
            if ((bySide > 0 && p == 1) || (bySide < 0 && p == -1)) return true;
        }
    }

    static const int kr[8] = {2,2,1,1,-1,-1,-2,-2};
    static const int kf[8] = {1,-1,2,-2,2,-2,1,-1};
    for (int i = 0; i < 8; i++) {
        int nr = r + kr[i], nf = f + kf[i];
        if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
            int p = s->board[nr * 8 + nf];
            if ((bySide > 0 && p == 2) || (bySide < 0 && p == -2)) return true;
        }
    }

    for (int dr = -1; dr <= 1; dr++) {
        for (int df = -1; df <= 1; df++) {
            if (dr == 0 && df == 0) continue;
            int nr = r + dr, nf = f + df;
            if (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
                int p = s->board[nr * 8 + nf];
                if ((bySide > 0 && p == 6) || (bySide < 0 && p == -6)) return true;
            }
        }
    }

    static const int orDr[4] = {1,-1,0,0};
    static const int orDf[4] = {0,0,1,-1};
    for (int d = 0; d < 4; d++) {
        int nr = r + orDr[d], nf = f + orDf[d];
        while (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
            int p = s->board[nr * 8 + nf];
            if (p != 0) {
                if ((bySide > 0 && (p == 4 || p == 5)) || (bySide < 0 && (p == -4 || p == -5))) return true;
                break;
            }
            nr += orDr[d];
            nf += orDf[d];
        }
    }

    static const int dgDr[4] = {1,1,-1,-1};
    static const int dgDf[4] = {1,-1,1,-1};
    for (int d = 0; d < 4; d++) {
        int nr = r + dgDr[d], nf = f + dgDf[d];
        while (nr >= 0 && nr < 8 && nf >= 0 && nf < 8) {
            int p = s->board[nr * 8 + nf];
            if (p != 0) {
                if ((bySide > 0 && (p == 3 || p == 5)) || (bySide < 0 && (p == -3 || p == -5))) return true;
                break;
            }
            nr += dgDr[d];
            nf += dgDf[d];
        }
    }

    return false;
}

bool Chess_InCheck(const ChessState *s, int side) {
    int targetKing = (side > 0) ? 6 : -6;
    int kSq = -1;
    for (int i = 0; i < 64; i++) {
        if (s->board[i] == targetKing) { kSq = i; break; }
    }
    if (kSq < 0) return false;
    return Chess_IsSquareAttacked(s, kSq, -side);
}

static void apply_raw_move(ChessState *s, const ChessMove *m) {
    int p = s->board[m->from];
    int type = (p < 0) ? -p : p;

    if (type == 1 && m->to == s->epSquare) {
        int capSq = (p > 0) ? (m->to - 8) : (m->to + 8);
        if (capSq >= 0 && capSq < 64) s->board[capSq] = 0;
    }

    if (type == 6 && (m->to - m->from == 2)) {
        int base = (p > 0) ? 0 : 56;
        s->board[base + 5] = s->board[base + 7];
        s->board[base + 7] = 0;
    } else if (type == 6 && (m->from - m->to == 2)) {
        int base = (p > 0) ? 0 : 56;
        s->board[base + 3] = s->board[base + 0];
        s->board[base + 0] = 0;
    }

    int promoType = (m->promo >= 2 && m->promo <= 5) ? m->promo : 5;
    bool isPromoRank = (type == 1 && (m->to / 8 == 0 || m->to / 8 == 7));
    s->board[m->to] = isPromoRank ? (p > 0 ? promoType : -promoType) : p;
    s->board[m->from] = 0;
    s->sideToMove = -s->sideToMove;
}

int Chess_GenerateLegal(const ChessState *s, ChessMove *out, int maxMoves) {
    ChessMove pseudo[256];
    int pCount = 0;
    int side = s->sideToMove;

    for (int from = 0; from < 64; from++) {
        int p = s->board[from];
        if (p == 0 || (side > 0 && p < 0) || (side < 0 && p > 0)) continue;
        int r = from / 8, f = from % 8;
        int type = (p < 0) ? -p : p;

        if (type == 1) {
            int dir = (side > 0) ? 1 : -1;
            int nr = r + dir;
            if (nr >= 0 && nr < 8) {
                int to = nr * 8 + f;
                if (s->board[to] == 0 && pCount < 256) {
                    pseudo[pCount++] = (ChessMove){from, to, (nr == 0 || nr == 7) ? 5 : 0};
                    int startRank = (side > 0) ? 1 : 6;
                    int r2 = r + dir * 2;
                    if (r == startRank && s->board[r2 * 8 + f] == 0 && pCount < 256) {
                        pseudo[pCount++] = (ChessMove){from, r2 * 8 + f, 0};
                    }
                }
                for (int df = -1; df <= 1; df += 2) {
                    int nf = f + df;
                    if (nf >= 0 && nf < 8) {
                        int capTo = nr * 8 + nf;
                        int t = s->board[capTo];
                        bool isEp = (capTo == s->epSquare);
                        if (((t != 0 && ((side > 0 && t < 0) || (side < 0 && t > 0))) || isEp) && pCount < 256) {
                            pseudo[pCount++] = (ChessMove){from, capTo, (nr == 0 || nr == 7) ? 5 : 0};
                        }
                    }
                }
            }
        } else if (type == 2) {
            static const int kr[8] = {2,2,1,1,-1,-1,-2,-2};
            static const int kf[8] = {1,-1,2,-2,2,-2,1,-1};
            for (int i = 0; i < 8 && pCount < 256; i++) {
                int nr = r + kr[i], nf = f + kf[i];
                if (nr < 0 || nr >= 8 || nf < 0 || nf >= 8) continue;
                int to = nr * 8 + nf, t = s->board[to];
                if (t == 0 || (side > 0 && t < 0) || (side < 0 && t > 0)) {
                    pseudo[pCount++] = (ChessMove){from, to, 0};
                }
            }
        } else {
            static const int dr[8] = {1,-1,0,0,1,1,-1,-1};
            static const int df[8] = {0,0,1,-1,1,-1,1,-1};
            int start = (type == 3) ? 4 : 0;
            int end   = (type == 4) ? 4 : 8;
            bool sliding = (type == 3 || type == 4 || type == 5);
            for (int d = start; d < end; d++) {
                int nr = r + dr[d], nf = f + df[d];
                while (nr >= 0 && nr < 8 && nf >= 0 && nf < 8 && pCount < 256) {
                    int to = nr * 8 + nf, t = s->board[to];
                    if (t == 0) {
                        pseudo[pCount++] = (ChessMove){from, to, 0};
                    } else {
                        if ((side > 0 && t < 0) || (side < 0 && t > 0)) {
                            pseudo[pCount++] = (ChessMove){from, to, 0};
                        }
                        break;
                    }
                    if (!sliding || type == 6) break;
                    nr += dr[d];
                    nf += df[d];
                }
            }

            if (type == 6 && !Chess_InCheck(s, side)) {
                if (side > 0 && from == 4) {
                    if ((s->castlingRights & 1) && s->board[5] == 0 && s->board[6] == 0 &&
                        !Chess_IsSquareAttacked(s, 5, SIDE_BLACK) && !Chess_IsSquareAttacked(s, 6, SIDE_BLACK) && pCount < 256) {
                        pseudo[pCount++] = (ChessMove){4, 6, 0};
                    }
                    if ((s->castlingRights & 2) && s->board[3] == 0 && s->board[2] == 0 && s->board[1] == 0 &&
                        !Chess_IsSquareAttacked(s, 3, SIDE_BLACK) && !Chess_IsSquareAttacked(s, 2, SIDE_BLACK) && pCount < 256) {
                        pseudo[pCount++] = (ChessMove){4, 2, 0};
                    }
                } else if (side < 0 && from == 60) {
                    if ((s->castlingRights & 4) && s->board[61] == 0 && s->board[62] == 0 &&
                        !Chess_IsSquareAttacked(s, 61, SIDE_WHITE) && !Chess_IsSquareAttacked(s, 62, SIDE_WHITE) && pCount < 256) {
                        pseudo[pCount++] = (ChessMove){60, 62, 0};
                    }
                    if ((s->castlingRights & 8) && s->board[59] == 0 && s->board[58] == 0 && s->board[57] == 0 &&
                        !Chess_IsSquareAttacked(s, 59, SIDE_WHITE) && !Chess_IsSquareAttacked(s, 58, SIDE_WHITE) && pCount < 256) {
                        pseudo[pCount++] = (ChessMove){60, 58, 0};
                    }
                }
            }
        }
    }

    int legalCount = 0;
    for (int i = 0; i < pCount && legalCount < maxMoves; i++) {
        ChessState copy = *s;
        apply_raw_move(&copy, &pseudo[i]);
        if (!Chess_InCheck(&copy, side)) {
            out[legalCount++] = pseudo[i];
        }
    }
    return legalCount;
}

bool Chess_ApplyMoveEx(ChessState *s, const ChessMove *m, int promoPiece) {
    if (!s || !m || s->gameOver || m->from < 0 || m->from >= 64 || m->to < 0 || m->to >= 64) return false;

    ChessMove legal[256];
    int n = Chess_GenerateLegal(s, legal, 256);
    int matchedPromo = 0;
    bool isLegal = false;
    for (int i = 0; i < n; i++) {
        if (legal[i].from == m->from && legal[i].to == m->to) {
            isLegal = true;
            matchedPromo = legal[i].promo;
            break;
        }
    }
    if (!isLegal) return false;

    int moverSide = s->sideToMove;
    int p = s->board[m->from];
    int type = (p < 0) ? -p : p;
    int target = s->board[m->to];
    bool isCapture = (target != 0) || (type == 1 && m->to == s->epSquare);
    bool isCastleKing = (type == 6 && (m->to - m->from == 2));
    bool isCastleQueen = (type == 6 && (m->from - m->to == 2));
    bool isPromo = (type == 1 && (m->to / 8 == 0 || m->to / 8 == 7));

    char fStr[3], tStr[3];
    sq_to_coord(m->from, fStr);
    sq_to_coord(m->to, tStr);

    s->epSquare = -1;
    if (type == 1 && ((m->to - m->from == 16) || (m->from - m->to == 16))) {
        s->epSquare = (m->from + m->to) / 2;
    }

    if (type == 1 || isCapture) s->halfmoveClock = 0;
    else s->halfmoveClock++;

    if (type == 6) {
        s->castlingRights &= (moverSide > 0) ? ~3 : ~12;
    }
    if (m->from == 0 || m->to == 0) s->castlingRights &= ~2;
    if (m->from == 7 || m->to == 7) s->castlingRights &= ~1;
    if (m->from == 56 || m->to == 56) s->castlingRights &= ~8;
    if (m->from == 63 || m->to == 63) s->castlingRights &= ~4;

    int chosenPromo = (promoPiece >= 2 && promoPiece <= 5) ? promoPiece :
                      ((m->promo >= 2 && m->promo <= 5) ? m->promo : matchedPromo);
    ChessMove eff = { m->from, m->to, chosenPromo };
    apply_raw_move(s, &eff);

    s->moveCount++;
    s->inCheck = Chess_InCheck(s, s->sideToMove);

    ChessMove replies[256];
    int replyCount = Chess_GenerateLegal(s, replies, 256);

    s->result = RESULT_ONGOING;
    s->gameOver = false;
    if (replyCount == 0) {
        s->gameOver = true;
        if (s->inCheck) {
            s->result = (moverSide > 0) ? RESULT_CHECKMATE_WHITE : RESULT_CHECKMATE_BLACK;
        } else {
            s->result = RESULT_STALEMATE;
        }
    } else if (s->halfmoveClock >= 100) {
        s->gameOver = true;
        s->result = RESULT_DRAW_50MOVE;
    } else if (Chess_IsInsufficientMaterial(s)) {
        s->gameOver = true;
        s->result = RESULT_DRAW_INSUFFICIENT;
    }

    const char *suffix = "";
    if (s->result == RESULT_CHECKMATE_WHITE || s->result == RESULT_CHECKMATE_BLACK) suffix = "#";
    else if (s->inCheck) suffix = "+";

    if (isCastleKing) {
        snprintf(s->san, sizeof(s->san), "O-O%s", suffix);
    } else if (isCastleQueen) {
        snprintf(s->san, sizeof(s->san), "O-O-O%s", suffix);
    } else if (isPromo) {
        snprintf(s->san, sizeof(s->san), "%s%c%s=%c%s", fStr, isCapture ? 'x' : '-', tStr, promo_char(chosenPromo), suffix);
    } else {
        snprintf(s->san, sizeof(s->san), "%s%c%s%s", fStr, isCapture ? 'x' : '-', tStr, suffix);
    }

    size_t used = strlen(s->pgnMoves);
    if (used + 16 < sizeof(s->pgnMoves)) {
        if (moverSide == SIDE_WHITE) {
            snprintf(s->pgnMoves + used, sizeof(s->pgnMoves) - used, "%d.%s ", (s->moveCount + 1) / 2, s->san);
        } else {
            snprintf(s->pgnMoves + used, sizeof(s->pgnMoves) - used, "%s ", s->san);
        }
    }

    s->evalCp = Chess_Evaluate(s);
    return true;
}

bool Chess_ApplyMove(ChessState *s, const ChessMove *m) {
    return Chess_ApplyMoveEx(s, m, m ? m->promo : 0);
}
