#ifndef CHESS_H
#define CHESS_H
#include <stdbool.h>
#include <stdint.h>

enum { SIDE_WHITE = 0, SIDE_BLACK = 1 };
typedef enum { PT_NONE=0, PT_PAWN=1, PT_KNIGHT=2, PT_BISHOP=3, PT_ROOK=4, PT_QUEEN=5, PT_KING=6 } PieceType;
typedef struct { int8_t from, to, promotion; } ChessMove;
typedef struct {
    int8_t board[64];
    uint8_t sideToMove, castling, epSquare;
    uint16_t halfmove;
    uint32_t fullmove;
    int ply;
    bool gameOver;
    char san[512];
} ChessState;

void Chess_Init(ChessState *s);
bool Chess_IsAttacked(const ChessState *s, int square, int bySide);
bool Chess_InCheck(const ChessState *s, int side);
int Chess_GenerateLegal(const ChessState *s, ChessMove *out, int cap);
bool Chess_ApplyMove(ChessState *s, ChessMove *m);
int Chess_Evaluate(const ChessState *s);
char Chess_PieceChar(int piece);
#endif
