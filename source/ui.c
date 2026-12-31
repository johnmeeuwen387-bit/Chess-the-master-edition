#include "ui.h"
#include "audio_ndsp.h"
#include <stdio.h>
#include <string.h>

static UIMode sMode = MODE_PLAY;
static ClockState sClock;
static ModeState sModes;
static ReviewLog sReview;
static StorageProfile sProfile;

static bool sFlipBoard = false;
static bool sConfirmMoves = true;
static bool sHasSelection = false;
static int sSelectedSq = -1;
static bool sHasPendingMove = false;
static ChessMove sPendingMove;

static bool sHasPremove = false;
static ChessMove sPremove;
static int sGameSlot = 1;
static int sThemeIdx = 0;
static int sFlairIdx = 0;
static int sPromoChoice = 5; /* 5=Q, 4=R, 3=B, 2=N */
static char sStatusMsg[64] = "Ready";

static const char *kPieceNames[PIECE_COUNT] = {
    "CLASSIC", "NEO", "WOOD", "BASES", "ICY SEA", "GLASS", "3D STAUNTON"
};

static const char *kFrameNames[FRAME_COUNT] = {
    "NONE", "BRONZE", "GOLD", "DIAMOND", "NEON", "MII-CREST"
};

static const char *kFlairNames[4] = {
    "LINKHUB", "TAL-FIRE", "BOA-ICE", "GOTHAM-APEX"
};

static const char *kModeNames[5] = {
    "PLAY", "RUSH", "STUDY", "BLIND", "REVIEW"
};

static const char *promo_name(int p) {
    switch (p) {
        case 2: return "N";
        case 3: return "B";
        case 4: return "R";
        default: return "Q";
    }
}

static void play_cue(SfxCue cue) {
    const char *path = NULL;
    switch (cue) {
        case SFX_MOVE:       path = "sdmc:/3ds/magician_boa/sfx/move.wav"; break;
        case SFX_CAPTURE:    path = "sdmc:/3ds/magician_boa/sfx/capture.wav"; break;
        case SFX_CHECK:      path = "sdmc:/3ds/magician_boa/sfx/check.wav"; break;
        case SFX_PUZZLE_OK:  path = "sdmc:/3ds/magician_boa/sfx/puzzle_ok.wav"; break;
        case SFX_PUZZLE_BAD: path = "sdmc:/3ds/magician_boa/sfx/puzzle_bad.wav"; break;
        case SFX_STYLE:      path = "sdmc:/3ds/magician_boa/sfx/style.wav"; break;
    }
    if (path) Audio_PlayWav(path, 0.85f);
}

static bool try_custom_piece_pack(PieceSetId set, int pieceCode) {
    char path[160];
    snprintf(path, sizeof(path), "sdmc:/3ds/magician_boa/pieces/%s/p_%d.bin",
             kPieceNames[set % PIECE_COUNT], pieceCode);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}

static void commit_player_move(ChessState *game, ChessMove move) {
    if (sMode == MODE_PUZZLES) {
        bool ok = Modes_CheckPuzzleMove(&sModes, move, game);
        play_cue(ok ? SFX_PUZZLE_OK : SFX_PUZZLE_BAD);
        if (ok) {
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Rush +%d (streak %d)",
                     sModes.rushScore, sModes.puzzleStreak);
        } else {
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Miss! -10s");
        }
        sHasSelection = false;
        sHasPendingMove = false;
        return;
    }

    int piece = game->board[move.from];
    int promo = (piece == 1 && move.to / 8 == 7) ? sPromoChoice :
                ((piece == -1 && move.to / 8 == 0) ? sPromoChoice : 0);

    ChessState before = *game;
    if (!Chess_ApplyMoveEx(game, &move, promo)) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Illegal move");
        return;
    }

    Clock_OnMove(&sClock, before.sideToMove);
    UI_RecordMoveReview(&before, game, game->san);
    Storage_AppendMove(game, move);

    bool isCapture = (before.board[move.to] != 0) ||
                     ((piece == 1 || piece == -1) && move.to == before.epSquare);

    if (game->result == RESULT_CHECKMATE_WHITE || game->result == RESULT_CHECKMATE_BLACK) {
        play_cue(SFX_CHECK);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Checkmate! %s", game->san);
    } else if (game->result == RESULT_STALEMATE) {
        play_cue(SFX_STYLE);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Stalemate");
    } else if (game->result == RESULT_DRAW_50MOVE) {
        play_cue(SFX_STYLE);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Draw: 50-move");
    } else if (game->result == RESULT_DRAW_INSUFFICIENT) {
        play_cue(SFX_STYLE);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Draw: material");
    } else if (game->inCheck) {
        play_cue(SFX_CHECK);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Check %s", game->san);
    } else {
        play_cue(isCapture ? SFX_CAPTURE : SFX_MOVE);
        if (sMode == MODE_STUDY) {
            bool ok = Modes_CheckStudyMove(&sModes, move, game);
            play_cue(ok ? SFX_PUZZLE_OK : SFX_PUZZLE_BAD);
            snprintf(sStatusMsg, sizeof(sStatusMsg),
                     sModes.studyCompleted ? "Line complete!" : (ok ? "Theory hit" : "Off theory"));
        } else if (sMode == MODE_BLIND) {
            sModes.blindPoints += isCapture ? 2 : 1;
            snprintf(sModes.lastBlindSan, sizeof(sModes.lastBlindSan), "%s", game->san);
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Blind +%d (%s)",
                     isCapture ? 2 : 1, Modes_BlindRank(sModes.blindPoints));
        } else {
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Move %s", game->san);
        }
    }

    sHasSelection = false;
    sHasPendingMove = false;
}

static void try_execute_premove(ChessState *game) {
    if (!sHasPremove || game->gameOver || game->sideToMove != SIDE_WHITE) return;
    ChessMove pm = sPremove;
    sHasPremove = false;
    ChessMove legal[256];
    int n = Chess_GenerateLegal(game, legal, 256);
    for (int i = 0; i < n; i++) {
        if (legal[i].from == pm.from && legal[i].to == pm.to) {
            commit_player_move(game, pm);
            return;
        }
    }
    snprintf(sStatusMsg, sizeof(sStatusMsg), "Premove cancelled");
}

static int touch_to_square(touchPosition touch, bool flip) {
    const int boardX = 40;
    const int boardY = 8;
    const int sqSize = 28;
    if (touch.px < boardX || touch.px >= boardX + sqSize * 8) return -1;
    if (touch.py < boardY || touch.py >= boardY + sqSize * 8) return -1;

    int col = (touch.px - boardX) / sqSize;
    int row = (touch.py - boardY) / sqSize;
    int file = flip ? (7 - col) : col;
    int rank = flip ? row : (7 - row);
    return rank * 8 + file;
}

static void draw_bgr8_rect(u8 *fb, int w, int h, int x, int y, int rw, int rh, u8 r, u8 g, u8 b) {
    for (int py = y; py < y + rh; py++) {
        if (py < 0 || py >= h) continue;
        for (int px = x; px < x + rw; px++) {
            if (px < 0 || px >= w) continue;
            int idx = (px * h + (h - 1 - py)) * 3;
            fb[idx + 0] = b;
            fb[idx + 1] = g;
            fb[idx + 2] = r;
        }
    }
}

/* 16x16 pixel-art chess silhouettes: '.' empty, '#' fill */
static void draw_piece_sprite(u8 *fb, int w, int h, int x, int y, int piece) {
    static const char *kPawn[16] = {
        "................",
        "................",
        "......####......",
        ".....######.....",
        ".....######.....",
        "......####......",
        ".....######.....",
        "......####......",
        "......####......",
        ".....######.....",
        "....########....",
        "....########....",
        "...##########...",
        "..############..",
        "..############..",
        "................"
    };
    static const char *kKnight[16] = {
        "................",
        ".....###..#.....",
        "....########....",
        "...##########...",
        "..###########...",
        "..####.######...",
        "..###..######...",
        "..##..#######...",
        "......######....",
        ".....#######....",
        "....########....",
        "....########....",
        "...##########...",
        "..############..",
        "..############..",
        "................"
    };
    static const char *kBishop[16] = {
        "................",
        ".......##.......",
        "......####......",
        ".....##..##.....",
        "....###..###....",
        "....########....",
        ".....######.....",
        "......####......",
        ".....######.....",
        ".....######.....",
        "....########....",
        "....########....",
        "...##########...",
        "..############..",
        "..############..",
        "................"
    };
    static const char *kRook[16] = {
        "................",
        "..###.###.###...",
        "..###.###.###...",
        "..###########...",
        "..###########...",
        "...#########....",
        "....#######.....",
        "....#######.....",
        "....#######.....",
        "....#######.....",
        "...#########....",
        "...#########....",
        "..###########...",
        "..############..",
        "..############..",
        "................"
    };
    static const char *kQueen[16] = {
        "................",
        ".#...#.##.#...#.",
        ".##.##.##.##.##.",
        ".##.##.##.##.##.",
        "..############..",
        "..############..",
        "...##########...",
        "....########....",
        "....########....",
        "....########....",
        "...##########...",
        "...##########...",
        "..############..",
        "..############..",
        "..############..",
        "................"
    };
    static const char *kKing[16] = {
        "................",
        ".......##.......",
        ".....######.....",
        ".......##.......",
        "....########....",
        "...###.##.###...",
        "..####.##.####..",
        "..############..",
        "...##########...",
        "....########....",
        "....########....",
        "...##########...",
        "..############..",
        "..############..",
        "..############..",
        "................"
    };

    int type = (piece < 0) ? -piece : piece;
    const char **mask = kPawn;
    switch (type) {
        case 1: mask = kPawn; break;
        case 2: mask = kKnight; break;
        case 3: mask = kBishop; break;
        case 4: mask = kRook; break;
        case 5: mask = kQueen; break;
        case 6: mask = kKing; break;
        default: return;
    }

    bool isWhite = (piece > 0);
    u8 fr = isWhite ? 248 : 32;
    u8 fg = isWhite ? 248 : 36;
    u8 fbC = isWhite ? 244 : 46;
    u8 or_ = isWhite ? 28 : 225;
    u8 og = isWhite ? 28 : 228;
    u8 ob = isWhite ? 32 : 235;

    for (int ry = 0; ry < 16; ry++) {
        for (int rx = 0; rx < 16; rx++) {
            if (mask[ry][rx] == '#') {
                /* Outline pass */
                draw_bgr8_rect(fb, w, h, x + rx - 1, y + ry, 1, 1, or_, og, ob);
                draw_bgr8_rect(fb, w, h, x + rx + 1, y + ry, 1, 1, or_, og, ob);
                draw_bgr8_rect(fb, w, h, x + rx, y + ry - 1, 1, 1, or_, og, ob);
                draw_bgr8_rect(fb, w, h, x + rx, y + ry + 1, 1, 1, or_, og, ob);
            }
        }
    }
    for (int ry = 0; ry < 16; ry++) {
        for (int rx = 0; rx < 16; rx++) {
            if (mask[ry][rx] == '#') {
                draw_bgr8_rect(fb, w, h, x + rx, y + ry, 1, 1, fr, fg, fbC);
            }
        }
    }
}

static u8 glyph_row(char c, int row) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    switch (c) {
        case 'A': { static const u8 g[7]={0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
        case 'B': { static const u8 g[7]={0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}; return g[row]; }
        case 'C': { static const u8 g[7]={0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}; return g[row]; }
        case 'D': { static const u8 g[7]={0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}; return g[row]; }
        case 'E': { static const u8 g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}; return g[row]; }
        case 'F': { static const u8 g[7]={0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}; return g[row]; }
        case 'G': { static const u8 g[7]={0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}; return g[row]; }
        case 'H': { static const u8 g[7]={0x11,0x11,0x11,0x1F,0x11,0x11,0x11}; return g[row]; }
        case 'I': { static const u8 g[7]={0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}; return g[row]; }
        case 'K': { static const u8 g[7]={0x11,0x12,0x14,0x18,0x14,0x12,0x11}; return g[row]; }
        case 'L': { static const u8 g[7]={0x10,0x10,0x10,0x10,0x10,0x10,0x1F}; return g[row]; }
        case 'M': { static const u8 g[7]={0x11,0x1B,0x15,0x15,0x11,0x11,0x11}; return g[row]; }
        case 'N': { static const u8 g[7]={0x11,0x19,0x15,0x13,0x11,0x11,0x11}; return g[row]; }
        case 'O': { static const u8 g[7]={0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
        case 'P': { static const u8 g[7]={0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}; return g[row]; }
        case 'Q': { static const u8 g[7]={0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}; return g[row]; }
        case 'R': { static const u8 g[7]={0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}; return g[row]; }
        case 'S': { static const u8 g[7]={0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}; return g[row]; }
        case 'T': { static const u8 g[7]={0x1F,0x04,0x04,0x04,0x04,0x04,0x04}; return g[row]; }
        case 'U': { static const u8 g[7]={0x11,0x11,0x11,0x11,0x11,0x11,0x0E}; return g[row]; }
        case 'V': { static const u8 g[7]={0x11,0x11,0x11,0x11,0x11,0x0A,0x04}; return g[row]; }
        case 'W': { static const u8 g[7]={0x11,0x11,0x11,0x15,0x15,0x1B,0x11}; return g[row]; }
        case 'X': { static const u8 g[7]={0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}; return g[row]; }
        case 'Y': { static const u8 g[7]={0x11,0x11,0x0A,0x04,0x04,0x04,0x04}; return g[row]; }
        case '0': { static const u8 g[7]={0x0E,0x13,0x15,0x15,0x19,0x11,0x0E}; return g[row]; }
        case '1': { static const u8 g[7]={0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}; return g[row]; }
        case '2': { static const u8 g[7]={0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}; return g[row]; }
        case '3': { static const u8 g[7]={0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}; return g[row]; }
        case '4': { static const u8 g[7]={0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}; return g[row]; }
        case '5': { static const u8 g[7]={0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}; return g[row]; }
        case '6': { static const u8 g[7]={0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}; return g[row]; }
        case '7': { static const u8 g[7]={0x1F,0x01,0x02,0x04,0x08,0x08,0x08}; return g[row]; }
        case '8': { static const u8 g[7]={0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}; return g[row]; }
        case '9': { static const u8 g[7]={0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}; return g[row]; }
        case ':': { static const u8 g[7]={0x00,0x04,0x04,0x00,0x04,0x04,0x00}; return g[row]; }
        case '-': { static const u8 g[7]={0x00,0x00,0x00,0x1F,0x00,0x00,0x00}; return g[row]; }
        case '+': { static const u8 g[7]={0x00,0x04,0x04,0x1F,0x04,0x04,0x00}; return g[row]; }
        case '=': { static const u8 g[7]={0x00,0x1F,0x00,0x1F,0x00,0x00,0x00}; return g[row]; }
        case '!': { static const u8 g[7]={0x04,0x04,0x04,0x04,0x04,0x00,0x04}; return g[row]; }
        case '#': { static const u8 g[7]={0x0A,0x1F,0x0A,0x0A,0x1F,0x0A,0x00}; return g[row]; }
        case '%': { static const u8 g[7]={0x18,0x19,0x02,0x04,0x08,0x13,0x03}; return g[row]; }
        default:  { static const u8 g[7]={0x00,0x00,0x00,0x00,0x00,0x00,0x00}; return g[row]; }
    }
}

static void draw_text_bgr8(u8 *fb, int w, int h, int x, int y, const char *s, u8 r, u8 g, u8 b) {
    int cx = x;
    for (int i = 0; s[i] != '\0'; i++) {
        for (int ry = 0; ry < 7; ry++) {
            u8 bits = glyph_row(s[i], ry);
            for (int rx = 0; rx < 5; rx++) {
                if (bits & (1 << (4 - rx))) {
                    draw_bgr8_rect(fb, w, h, cx + rx, y + ry, 1, 1, r, g, b);
                }
            }
        }
        cx += 6;
    }
}

void UI_Init(void) {
    sMode = MODE_PLAY;
    Clock_Init(&sClock, 300, 3);
    Modes_Init(&sModes);
    Review_Init(&sReview);

    memset(&sProfile, 0, sizeof(sProfile));
    snprintf(sProfile.username, sizeof(sProfile.username), "LinkHub");
    sProfile.elo = 824;
    sProfile.flair = 0;
    sProfile.pfp = 0;
    sProfile.frame = FRAME_NEON;
    sProfile.theme = 0;
    sProfile.pieceSet = PIECE_NEO;
}

void UI_Exit(void) {
    Storage_SaveProfile(&sProfile);
}

void UI_TickModes(int elapsedMs) {
    Modes_Tick(&sModes, elapsedMs);
}

void UI_RecordMoveReview(const ChessState *before, const ChessState *after, const char *san) {
    Review_Record(&sReview, before, after, san);
}

void UI_Update(ChessState *game, u32 down, u32 held) {
    (void)held;
    if (!game) return;

    if (down & KEY_DUP) {
        sPromoChoice = (sPromoChoice >= 5) ? 2 : sPromoChoice + 1;
        play_cue(SFX_STYLE);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Promo:%s", promo_name(sPromoChoice));
    }
    if (down & KEY_DDOWN) {
        sPromoChoice = (sPromoChoice <= 2) ? 5 : sPromoChoice - 1;
        play_cue(SFX_STYLE);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Promo:%s", promo_name(sPromoChoice));
    }

    if (down & KEY_Y) {
        sFlipBoard = !sFlipBoard;
        play_cue(SFX_STYLE);
    }

    if (down & KEY_SELECT) {
        sProfile.pieceSet = (sProfile.pieceSet + 1) % PIECE_COUNT;
        sProfile.frame = (sProfile.frame + 1) % FRAME_COUNT;
        sFlairIdx = (sFlairIdx + 1) % 4;
        sProfile.flair = sFlairIdx;
        sThemeIdx = (sThemeIdx + 1) % 4;
        sProfile.theme = sThemeIdx;
        sGameSlot = (sGameSlot % 20) + 1;
        play_cue(SFX_STYLE);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Pack:%s Frame:%s",
                 kPieceNames[sProfile.pieceSet], kFrameNames[sProfile.frame]);
    }

    if (down & KEY_R) {
        if (sMode == MODE_REVIEW) {
            Review_Step(&sReview, 1);
        } else {
            sMode = (UIMode)((sMode + 1) % 5);
            Modes_Enter(&sModes, sMode, game);
            sHasSelection = false;
            sHasPendingMove = false;
        }
    }

    if (down & KEY_L) {
        if (sMode == MODE_REVIEW) {
            Review_Step(&sReview, -1);
        } else {
            sConfirmMoves = !sConfirmMoves;
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Confirm:%s", sConfirmMoves ? "ON" : "OFF");
        }
    }

    if (down & KEY_X) {
        if (sMode == MODE_REVIEW) {
            Review_JumpNextBlunder(&sReview);
        } else if (sMode == MODE_BLIND) {
            Modes_RevealBlind(&sModes);
        } else {
            Storage_ExportSlotPGN(game, sGameSlot);
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Saved game_%02d.pgn", sGameSlot);
        }
    }

    if (down & KEY_TOUCH) {
        touchPosition touch;
        hidTouchRead(&touch);
        int sq = touch_to_square(touch, sFlipBoard);
        if (sq >= 0) {
            if (!sHasSelection) {
                sSelectedSq = sq;
                sHasSelection = true;
                sHasPendingMove = false;
            } else {
                ChessMove candidate = { .from = sSelectedSq, .to = sq, .promo = sPromoChoice };
                if (game->sideToMove != SIDE_WHITE && sMode == MODE_PLAY) {
                    sPremove = candidate;
                    sHasPremove = true;
                    sHasSelection = false;
                    snprintf(sStatusMsg, sizeof(sStatusMsg), "Premove armed");
                } else if (sConfirmMoves && (!sHasPendingMove || sPendingMove.to != sq)) {
                    sPendingMove = candidate;
                    sHasPendingMove = true;
                    snprintf(sStatusMsg, sizeof(sStatusMsg), "Tap again to confirm");
                } else {
                    commit_player_move(game, candidate);
                }
            }
        }
    }

    if (sMode == MODE_PLAY && !game->gameOver && game->sideToMove == SIDE_WHITE && sHasPremove) {
        try_execute_premove(game);
    }
}

void UI_Draw(const ChessState *game, bool sdReady) {
    u8 *topFb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
    u8 *botFb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);

    draw_bgr8_rect(topFb, 400, 240, 0, 0, 400, 240, 18, 22, 32);
    draw_bgr8_rect(botFb, 320, 240, 0, 0, 320, 240, 14, 16, 22);

    u8 fr = 120, fg = 120, fb = 120;
    if (sProfile.frame == FRAME_GOLD)    { fr = 240; fg = 195; fb = 55; }
    if (sProfile.frame == FRAME_DIAMOND) { fr = 90;  fg = 225; fb = 255; }
    if (sProfile.frame == FRAME_NEON)    { fr = 60;  fg = 255; fb = 170; }
    draw_bgr8_rect(topFb, 400, 240, 12, 12, 48, 48, fr, fg, fb);
    draw_bgr8_rect(topFb, 400, 240, 16, 16, 40, 40, 36, 44, 60);

    const ChessState *viewBoard = game;
    if (sMode == MODE_REVIEW) {
        const ChessState *snap = Review_GetBoardAtCursor(&sReview);
        if (snap) viewBoard = snap;
    }
    int cp = viewBoard ? viewBoard->evalCp : 0;
    int whitePct = 50 + (cp / 12);
    if (whitePct < 5) whitePct = 5;
    if (whitePct > 95) whitePct = 95;
    int barW = (320 * whitePct) / 100;
    draw_bgr8_rect(topFb, 400, 240, 72, 16, 320, 12, 40, 40, 48);
    draw_bgr8_rect(topFb, 400, 240, 72, 16, barW, 12, 235, 235, 240);

    char hud[96];
    snprintf(hud, sizeof(hud), "MODE:%s W:%dS B:%dS",
             kModeNames[sMode], sClock.whiteMs / 1000, sClock.blackMs / 1000);
    draw_text_bgr8(topFb, 400, 240, 72, 66, hud, 230, 238, 250);

    snprintf(hud, sizeof(hud), "PACK:%s FLAIR:%s P:%s",
             kPieceNames[sProfile.pieceSet], kFlairNames[sFlairIdx], promo_name(sPromoChoice));
    draw_text_bgr8(topFb, 400, 240, 72, 82, hud, 140, 225, 190);

    draw_text_bgr8(topFb, 400, 240, 72, 102, sStatusMsg, 255, 220, 120);

    if (sMode == MODE_PUZZLES) {
        const ChessPuzzle *p = Modes_GetPuzzle(&sModes);
        snprintf(hud, sizeof(hud), "RUSH %dS SCORE:%d BEST:%d",
                 sModes.rushTimerSec, sModes.rushScore, sModes.rushBest);
        draw_text_bgr8(topFb, 400, 240, 72, 122, hud, 255, 160, 110);
        if (p) {
            draw_text_bgr8(topFb, 400, 240, 72, 136, p->hint, 210, 220, 240);
        }
    }

    const int boardX = 40;
    const int boardY = 8;
    const int sqSize = 28;
    bool hideBoard = (sMode == MODE_BLIND && sModes.boardHidden);

    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            bool light = ((row + col) % 2 == 0);
            int px = boardX + col * sqSize;
            int py = boardY + row * sqSize;
            int file = sFlipBoard ? (7 - col) : col;
            int rank = sFlipBoard ? row : (7 - row);
            int sqIdx = rank * 8 + file;

            if (sHasSelection && sSelectedSq == sqIdx) {
                draw_bgr8_rect(botFb, 320, 240, px, py, sqSize, sqSize, 240, 215, 95);
            } else if (light) {
                draw_bgr8_rect(botFb, 320, 240, px, py, sqSize, sqSize, 224, 212, 190);
            } else {
                draw_bgr8_rect(botFb, 320, 240, px, py, sqSize, sqSize, 88, 122, 92);
            }

            if (!hideBoard && viewBoard) {
                int piece = viewBoard->board[sqIdx];
                if (piece != 0) {
                    (void)try_custom_piece_pack((PieceSetId)sProfile.pieceSet, piece);
                    draw_piece_sprite(botFb, 320, 240, px + 6, py + 6, piece);
                }
            }
        }
    }

    if (sMode == MODE_REVIEW) {
        float wAcc = Review_ComputeAccuracy(&sReview, SIDE_WHITE);
        float bAcc = Review_ComputeAccuracy(&sReview, SIDE_BLACK);
        int wBar = (int)(wAcc * 1.4f);
        int bBar = (int)(bAcc * 1.4f);
        draw_bgr8_rect(topFb, 400, 240, 72, 42, wBar, 8, 90, 210, 140);
        draw_bgr8_rect(topFb, 400, 240, 232, 42, bBar, 8, 120, 165, 240);
        snprintf(hud, sizeof(hud), "W:%d%% B:%d%%", (int)wAcc, (int)bAcc);
        draw_text_bgr8(topFb, 400, 240, 72, 53, hud, 235, 240, 255);
    }

    if (sdReady) {
        draw_bgr8_rect(topFb, 400, 240, 376, 220, 12, 12, 60, 220, 120);
    }
}

UIMode UI_GetMode(void) { return sMode; }
ClockState *UI_GetClock(void) { return &sClock; }
ReviewLog *UI_GetReview(void) { return &sReview; }
const StorageProfile *UI_GetProfile(void) { return &sProfile; }
