#ifndef CHESS_H
#define CHESS_H

#include <stdbool.h>

#define SIDE_WHITE  1
#define SIDE_BLACK -1

typedef enum {
    RESULT_ONGOING = 0,
    RESULT_CHECKMATE_WHITE,
    RESULT_CHECKMATE_BLACK,
    RESULT_STALEMATE,
    RESULT_DRAW_50MOVE,
    RESULT_DRAW_INSUFFICIENT
} ChessResult;

typedef struct {
    int from;
    int to;
    int promo;
} ChessMove;

typedef struct {
    int board[64];
    int sideToMove;
    int moveCount;
    int halfmoveClock;
    int evalCp;
    bool gameOver;
    bool inCheck;
    ChessResult result;
    int epSquare;
    int castlingRights; /* bit0=WK, bit1=WQ, bit2=BK, bit3=BQ */
    char san[16];
    char pgnMoves[1024];
} ChessState;

void Chess_Init(ChessState *s);
bool Chess_LoadFEN(ChessState *s, const char *fen);
bool Chess_IsSquareAttacked(const ChessState *s, int sq, int bySide);
bool Chess_InCheck(const ChessState *s, int side);
bool Chess_IsInsufficientMaterial(const ChessState *s);
int Chess_GenerateLegal(const ChessState *s, ChessMove *out, int maxMoves);
bool Chess_ApplyMove(ChessState *s, const ChessMove *m);
bool Chess_ApplyMoveEx(ChessState *s, const ChessMove *m, int promoPiece);
int Chess_Evaluate(const ChessState *s);

#endif
