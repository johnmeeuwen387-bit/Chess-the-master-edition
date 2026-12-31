#include "ui.h"
#include "audio_ndsp.h"
#include <stdio.h>
#include <string.h>

#define BOOK_PAGE_COUNT 16
#define BLIND_LINE_CHARS 54
#define BLIND_LINES_PER_PAGE 2
#define BLIND_PAGE_CHARS (BLIND_LINE_CHARS * BLIND_LINES_PER_PAGE)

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
static int sPromoChoice = 5;
static bool sBookOpen = false;
static int sBookPage = 0;
static int sBookBookmark = 0;
static int sBlindPage = 0;
static int sPeekFrames = 0;
static char sStatusMsg[64] = "Ready";

typedef struct {
    const char *chapter;
    const char *title;
    const char *line1;
    const char *line2;
    const char *drill;
} StoryCourse;

static const StoryCourse kCourseBook[BOOK_PAGE_COUNT] = {
    { "CH.1 PAWN COMET",       "GOTHAM CENTER LAW",     "HOLD E4 AND D4 LIKE STARLIGHT",     "DON'T DROP TEMPO ON EARLY PAWNS",     "DRILL: E2-E4 E7-E5 NF3 NC6" },
    { "CH.2 KNIGHT WARP",      "TAL FORK OBSERVATORY",  "OUTPOSTS ON F5/D5 BEND THE BOARD",    "WATCH FOR DOUBLE ATTACKS ON K+R",     "DRILL: NF3-G5 F7-F6? QH5+" },
    { "CH.3 BISHOP STARLIGHT", "LONG DIAGONAL RAYS",    "PAIR BISHOPS WITH X-RAY PINS",      "TRADE ONLY WHEN OPENING FILES",       "DRILL: BC4 THEN NG5 PRESSURE" },
    { "CH.4 ROOK DOME",        "7TH RANK INVASION",     "DOUBLING ROOKS CRUSHES BACK RANKS",   "CASTLE EARLY TO KEEP KING SAFE",       "DRILL: O-O THEN RAD1 / RFE1" },
    { "CH.5 QUEEN SUPERNOVA",  "DEFLECTION & TACTICS",  "CALCULATE CHECKS BEFORE CAPTURES",    "WHEN IN DOUBT, OPEN THE KING",        "DRILL: QXH7+ KXH7 NG5+" },
    { "CH.6 KING ENDGAME",     "KARPOV PROPHYLAXIS",    "ACTIVATE YOUR KING IN THE FINALE",    "OPPOSITION + PAWN BREAKS WIN",         "DRILL: KE2 THEN D5 / C5" },
    { "CH.7 SICILIAN NEBULA",  "ASYMMETRIC COUNTER",    "FIGHT FOR D4 ON BLACK'S TERMS",       "OPEN C-FILE FOR ROOK PRESSURE",       "DRILL: E4 C5 NF3 D6 D4 CXD4" },
    { "CH.8 CARO-KANN SHIELD", "IRON LIGHT SQUARES",    "HOLD E5 WITH SOLID PAWN CHAINS",     "SWAP BAD BISHOPS AT THE RIGHT TIME",   "DRILL: E4 C6 D4 D5 NC3 DXE4" },
    { "CH.9 LONDON ORBIT",     "QUIET GRAVITY",         "BUILD THE D4/BF4/E3 TRIANGLE",      "STAY FLEXIBLE AGAINST FLANK BREAKS",   "DRILL: D4 NF6 BF4 E6 E3 C5" },
    { "CH.10 PIN PRISM",       "X-RAY ALIGNMENT",       "STACK QUEENS/ROOKS BEHIND PINS",     "WIN MATERIAL BY OVER-ATTACKING",      "DRILL: BG5 H6 BH4 G5 BG3" },
    { "CH.11 DISCOVERY WARP",  "BLINDSIDE STRIKE",      "STEP ASIDE TO UNLEASH RAYS",          "CHECK WITH THE MOVING PIECE FIRST",   "DRILL: NE5+ OR BB5+ FORKS" },
    { "CH.12 SACRIFICE COMET", "TAL INITIATIVE",        "TRADE MATERIAL FOR KING EXPOSURE",    "COUNT ATTACKERS VS DEFENDERS",         "DRILL: BXF7+ KXF7 NG5+" },
    { "CH.13 PROPHYLAXIS",     "KARPOV RADAR",          "STOP THEIR COUNTERPLAY EARLY",       "IMPROVE WORST PIECE BEFORE ATTACK",   "DRILL: H3 OR A3 TO KILL JUMPS" },
    { "CH.14 PAWN STORM",      "SHELTER BREACH",        "PUSH G4/H4 WHEN CENTER IS LOCKED",   "OPEN H-FILE FOR MATING NETS",         "DRILL: G4 H4 KG2 RG1" },
    { "CH.15 ROOK LAB",        "BRIDGE & CUTOFF",       "DRIVE ENEMY KING OFF THE FILE",      "KEEP ROOK ACTIVE BEHIND PASSED PAWN", "DRILL: RA8+ KB7 RB8+" },
    { "CH.16 FINAL CLOCK",     "BLINDFOLD CALM",        "VISUALIZE 2 PLIES BEFORE TOUCH",    "PREMOVE SAFE RECAPTURES ONLY",        "DRILL: BREATHE + 1.E4 E5" }
};

static const char *kPieceNames[PIECE_COUNT] = {
    "CLASSIC", "NEO", "WOOD", "BASES", "ICY SEA", "GLASS", "3D STAUNTON"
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

static int blind_total_pages(const ChessState *game) {
    if (!game || !game->pgnMoves[0]) return 1;
    int len = (int)strlen(game->pgnMoves);
    int pages = (len + BLIND_PAGE_CHARS - 1) / BLIND_PAGE_CHARS;
    return (pages < 1) ? 1 : pages;
}

static void play_piece_cue(int pieceType, bool isCapture, bool isCastle, bool inCheck, ChessResult res) {
    if (res == RESULT_CHECKMATE_WHITE || res == RESULT_CHECKMATE_BLACK) {
        if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/mate.wav", 0.95f)) {
            Audio_PlayCue(AUDIO_CUE_MATE, 0.95f);
        }
        return;
    }
    if (res == RESULT_STALEMATE || res == RESULT_DRAW_50MOVE || res == RESULT_DRAW_INSUFFICIENT) {
        if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/draw.wav", 0.85f)) {
            Audio_PlayCue(AUDIO_CUE_DRAW, 0.85f);
        }
        return;
    }
    if (inCheck) {
        if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/check.wav", 0.92f)) {
            Audio_PlayCue(AUDIO_CUE_CHECK, 0.92f);
        }
        return;
    }
    if (isCastle) {
        if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/castle.wav", 0.90f)) {
            Audio_PlayCue(AUDIO_CUE_CASTLE, 0.90f);
        }
        return;
    }
    if (isCapture) {
        if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/capture.wav", 0.90f)) {
            Audio_PlayCue(AUDIO_CUE_CAPTURE, 0.90f);
        }
        return;
    }

    switch (pieceType) {
        case 2:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/knight.wav", 0.85f))
                Audio_PlayCue(AUDIO_CUE_KNIGHT, 0.85f);
            break;
        case 3:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/bishop.wav", 0.85f))
                Audio_PlayCue(AUDIO_CUE_BISHOP, 0.85f);
            break;
        case 4:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/rook.wav", 0.85f))
                Audio_PlayCue(AUDIO_CUE_ROOK, 0.85f);
            break;
        case 5:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/queen.wav", 0.88f))
                Audio_PlayCue(AUDIO_CUE_QUEEN, 0.88f);
            break;
        case 6:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/king.wav", 0.88f))
                Audio_PlayCue(AUDIO_CUE_KING, 0.88f);
            break;
        default:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/pawn.wav", 0.82f) &&
                !Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/move.wav", 0.82f)) {
                Audio_PlayCue(AUDIO_CUE_PAWN, 0.82f);
            }
            break;
    }
}

static void commit_player_move(ChessState *game, ChessMove move) {
    if (sMode == MODE_PUZZLES) {
        bool ok = Modes_CheckPuzzleMove(&sModes, move, game);
        Audio_PlayCue(ok ? AUDIO_CUE_PUZZLE_OK : AUDIO_CUE_PUZZLE_BAD, 0.90f);
        snprintf(sStatusMsg, sizeof(sStatusMsg), ok ? "Rush +%d" : "Miss! -10s", sModes.rushScore);
        sHasSelection = false;
        sHasPendingMove = false;
        return;
    }

    int piece = game->board[move.from];
    int pType = (piece < 0) ? -piece : piece;
    int promo = (pType == 1 && (move.to / 8 == 7 || move.to / 8 == 0)) ? sPromoChoice : 0;

    ChessState before = *game;
    if (!Chess_ApplyMoveEx(game, &move, promo)) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Illegal move");
        return;
    }

    Clock_OnMove(&sClock, before.sideToMove);
    UI_RecordMoveReview(&before, game, game->san);
    Storage_AppendMove(game, move);

    bool isCapture = (before.board[move.to] != 0) ||
                     (pType == 1 && move.to == before.epSquare);
    bool isCastle = (pType == 6 && ((move.to - move.from == 2) || (move.from - move.to == 2)));

    play_piece_cue(pType, isCapture, isCastle, game->inCheck, game->result);

    if (sMode == MODE_BLIND) {
        sModes.blindPoints += isCapture ? 2 : 1;
        snprintf(sModes.lastBlindSan, sizeof(sModes.lastBlindSan), "%s", game->san);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "BLIND #%d: %s", game->moveCount, game->san);
        sBlindPage = blind_total_pages(game) - 1;
    } else if (game->gameOver) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "END: %s", game->san);
    } else if (game->inCheck) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "CHECK %s", game->san);
    } else {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Move %s", game->san);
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
    const int boardX = 40, boardY = 8, sqSize = 28;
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

static void draw_piece_sprite(u8 *fb, int w, int h, int x, int y, int piece) {
    static const char *kPawn[16] = {
        "................","................","......####......",".....######.....",
        ".....######.....","......####......",".....######.....","......####......",
        "......####......",".....######.....","....########....","....########....",
        "...##########...","..############..","..############..","................"
    };
    static const char *kKnight[16] = {
        "................",".....###..#.....","....########....","...##########...",
        "..###########...","..####.######...","..###..######...","..##..#######...",
        "......######....",".....#######....","....########....","....########....",
        "...##########...","..############..","..############..","................"
    };
    static const char *kBishop[16] = {
        "................",".......##.......","......####......",".....##..##.....",
        "....###..###....","....########....",".....######.....","......####......",
        ".....######.....",".....######.....","....########....","....########....",
        "...##########...","..############..","..############..","................"
    };
    static const char *kRook[16] = {
        "................","..###.###.###...","..###.###.###...","..###########...",
        "..###########...","...#########....","....#######.....","....#######.....",
        "....#######.....","....#######.....","...#########....","...#########....",
        "..###########...","..############..","..############..","................"
    };
    static const char *kQueen[16] = {
        "................",".#...#.##.#...#.",".#####.#####.##.",".##.##.##.##.##.",
        "..############..","..############..","...##########...","....########....",
        "....########....","....########....","...##########...","...##########...",
        "..############..","..############..","..############..","................"
    };
    static const char *kKing[16] = {
        "................",".......##.......",".....######.....",".......##.......",
        "....########....","...###.##.###...","..####.##.####..","..############..",
        "...##########...","....########....","....########....","...##########...",
        "..############..","..############..","..############..","................"
    };
    int type = (piece < 0) ? -piece : piece;
    const char **mask = kPawn;
    if (type == 2) mask = kKnight;
    else if (type == 3) mask = kBishop;
    else if (type == 4) mask = kRook;
    else if (type == 5) mask = kQueen;
    else if (type == 6) mask = kKing;
    if (type < 1 || type > 6) return;

    bool isWhite = (piece > 0);
    u8 fr = isWhite ? 248 : 32, fg = isWhite ? 248 : 36, fbC = isWhite ? 244 : 46;
    u8 or_ = isWhite ? 28 : 225, og = isWhite ? 28 : 228, ob = isWhite ? 32 : 235;

    for (int ry = 0; ry < 16; ry++) {
        for (int rx = 0; rx < 16; rx++) {
            if (mask[ry][rx] == '#') {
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
        case '?': { static const u8 g[7]={0x0E,0x11,0x02,0x04,0x04,0x00,0x04}; return g[row]; }
        case '/': { static const u8 g[7]={0x01,0x02,0x04,0x08,0x10,0x00,0x00}; return g[row]; }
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
    sProfile.frame = FRAME_NEON;
    sProfile.pieceSet = PIECE_NEO;
    sBookBookmark = 0;
    sBookPage = 0;
    sBlindPage = 0;
}

void UI_Exit(void) {
    Storage_SaveProfile(&sProfile);
}

void UI_TickModes(int elapsedMs) {
    Modes_Tick(&sModes, elapsedMs);
    if (sPeekFrames > 0) sPeekFrames--;
}

void UI_RecordMoveReview(const ChessState *before, const ChessState *after, const char *san) {
    Review_Record(&sReview, before, after, san);
}

void UI_Update(ChessState *game, u32 down, u32 held) {
    (void)held;
    if (!game) return;

    if (down & KEY_START) {
        sBookOpen = !sBookOpen;
        if (sBookOpen) sBookPage = sBookBookmark;
        Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.85f);
        snprintf(sStatusMsg, sizeof(sStatusMsg),
                 sBookOpen ? "Book CH.%d" : "Book closed", sBookPage + 1);
        return;
    }

    if (sBookOpen) {
        if (down & KEY_DRIGHT) {
            sBookPage = (sBookPage + 1) % BOOK_PAGE_COUNT;
            Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.85f);
        }
        if (down & KEY_DLEFT) {
            sBookPage = (sBookPage + BOOK_PAGE_COUNT - 1) % BOOK_PAGE_COUNT;
            Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.85f);
        }
        if (down & KEY_B) {
            sBookBookmark = sBookPage;
            Audio_PlayCue(AUDIO_CUE_PUZZLE_OK, 0.8f);
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Bookmarked CH.%d", sBookBookmark + 1);
        }
        return;
    }

    if (sMode == MODE_BLIND) {
        int totalPages = blind_total_pages(game);
        if (sBlindPage >= totalPages) sBlindPage = totalPages - 1;
        if (down & KEY_DRIGHT) {
            sBlindPage = (sBlindPage + 1) % totalPages;
            Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.75f);
        }
        if (down & KEY_DLEFT) {
            sBlindPage = (sBlindPage + totalPages - 1) % totalPages;
            Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.75f);
        }
    }

    if (down & KEY_DUP) {
        sPromoChoice = (sPromoChoice >= 5) ? 2 : sPromoChoice + 1;
        Audio_PlayCue(AUDIO_CUE_STYLE, 0.8f);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Promo:%s", promo_name(sPromoChoice));
    }
    if (down & KEY_DDOWN) {
        sPromoChoice = (sPromoChoice <= 2) ? 5 : sPromoChoice - 1;
        Audio_PlayCue(AUDIO_CUE_STYLE, 0.8f);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Promo:%s", promo_name(sPromoChoice));
    }

    if (down & KEY_Y) {
        sFlipBoard = !sFlipBoard;
        Audio_PlayCue(AUDIO_CUE_STYLE, 0.8f);
    }

    if (down & KEY_SELECT) {
        sProfile.pieceSet = (sProfile.pieceSet + 1) % PIECE_COUNT;
        sProfile.frame = (sProfile.frame + 1) % FRAME_COUNT;
        sFlairIdx = (sFlairIdx + 1) % 4;
        sThemeIdx = (sThemeIdx + 1) % 4;
        sGameSlot = (sGameSlot % 20) + 1;
        Audio_PlayCue(AUDIO_CUE_STYLE, 0.85f);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Pack:%s", kPieceNames[sProfile.pieceSet]);
    }

    if (down & KEY_R) {
        if (sMode == MODE_REVIEW) {
            Review_Step(&sReview, 1);
        } else {
            sMode = (UIMode)((sMode + 1) % 5);
            Modes_Enter(&sModes, sMode, game);
            if (sMode == MODE_BLIND) {
                sModes.boardHidden = true;
                sBlindPage = blind_total_pages(game) - 1;
            }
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
            sPeekFrames = 120;
            Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.7f);
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Peek 2S");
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
                    Audio_PlayCue(AUDIO_CUE_PREMOVE, 0.85f);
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

    draw_bgr8_rect(topFb, 400, 240, 0, 0, 400, 240, 14, 18, 34);
    draw_bgr8_rect(botFb, 320, 240, 0, 0, 320, 240, 12, 14, 24);

    if (sBookOpen) {
        const StoryCourse *c = &kCourseBook[sBookPage];
        draw_bgr8_rect(topFb, 400, 240, 16, 16, 368, 208, 26, 36, 66);
        draw_bgr8_rect(topFb, 400, 240, 20, 20, 360, 200, 16, 22, 42);
        draw_text_bgr8(topFb, 400, 240, 32, 34, c->chapter, 120, 245, 255);
        if (sBookPage == sBookBookmark) {
            draw_text_bgr8(topFb, 400, 240, 310, 34, "BMK", 255, 225, 90);
        }
        draw_text_bgr8(topFb, 400, 240, 32, 56, c->title, 255, 220, 120);
        draw_text_bgr8(topFb, 400, 240, 32, 92, c->line1, 235, 242, 255);
        draw_text_bgr8(topFb, 400, 240, 32, 112, c->line2, 210, 222, 245);
        draw_text_bgr8(topFb, 400, 240, 32, 152, c->drill, 130, 240, 185);
        draw_text_bgr8(topFb, 400, 240, 32, 194, "L/R:PAGE  B:BOOKMARK  START:EXIT", 170, 185, 220);

        draw_bgr8_rect(botFb, 320, 240, 24, 48, 272, 144, 22, 28, 52);
        char pg[32];
        snprintf(pg, sizeof(pg), "PAGE %d OF %d", sBookPage + 1, BOOK_PAGE_COUNT);
        draw_text_bgr8(botFb, 320, 240, 108, 74, pg, 255, 225, 130);
        draw_text_bgr8(botFb, 320, 240, 44, 112, "GOTHAM COMET COURSE BOOK", 210, 235, 255);
        char bmk[32];
        snprintf(bmk, sizeof(bmk), "BOOKMARK: CH.%d", sBookBookmark + 1);
        draw_text_bgr8(botFb, 320, 240, 88, 138, bmk, 130, 220, 255);
        return;
    }

    const ChessState *viewBoard = game;
    if (sMode == MODE_REVIEW) {
        const ChessState *snap = Review_GetBoardAtCursor(&sReview);
        if (snap) viewBoard = snap;
    }

    int cp = viewBoard ? viewBoard->evalCp : 0;
    int whitePct = 50 + (cp / 12);
    if (whitePct < 5) whitePct = 5;
    if (whitePct > 95) whitePct = 95;
    draw_bgr8_rect(topFb, 400, 240, 72, 16, 320, 12, 40, 40, 48);
    draw_bgr8_rect(topFb, 400, 240, 72, 16, (320 * whitePct) / 100, 12, 235, 235, 240);

    char hud[96];
    snprintf(hud, sizeof(hud), "MODE:%s W:%dS B:%dS",
             kModeNames[sMode], sClock.whiteMs / 1000, sClock.blackMs / 1000);
    draw_text_bgr8(topFb, 400, 240, 72, 42, hud, 230, 238, 250);

    snprintf(hud, sizeof(hud), "PACK:%s P:%s BMK:CH.%d",
             kPieceNames[sProfile.pieceSet], promo_name(sPromoChoice), sBookBookmark + 1);
    draw_text_bgr8(topFb, 400, 240, 72, 60, hud, 140, 225, 190);
    draw_text_bgr8(topFb, 400, 240, 72, 80, sStatusMsg, 255, 220, 120);

    if (sMode == MODE_BLIND) {
        int totalPages = blind_total_pages(game);
        int page = (sBlindPage < totalPages) ? sBlindPage : (totalPages - 1);
        char hdr[48];
        snprintf(hdr, sizeof(hdr), "MOVES %d/%d:", page + 1, totalPages);
        draw_text_bgr8(topFb, 400, 240, 72, 104, hdr, 120, 240, 255);

        const char *log = (game && game->pgnMoves[0]) ? game->pgnMoves : "(no moves yet)";
        int len = (int)strlen(log);
        int start = page * BLIND_PAGE_CHARS;
        char lineA[BLIND_LINE_CHARS + 2] = {0};
        char lineB[BLIND_LINE_CHARS + 2] = {0};
        if (start < len) {
            int nA = len - start;
            if (nA > BLIND_LINE_CHARS) nA = BLIND_LINE_CHARS;
            memcpy(lineA, log + start, (size_t)nA);
            if (start + nA < len) {
                int nB = len - (start + nA);
                if (nB > BLIND_LINE_CHARS) nB = BLIND_LINE_CHARS;
                memcpy(lineB, log + start + nA, (size_t)nB);
            }
        }
        draw_text_bgr8(topFb, 400, 240, 72, 122, lineA, 240, 245, 255);
        if (lineB[0]) draw_text_bgr8(topFb, 400, 240, 72, 138, lineB, 200, 215, 240);
        draw_text_bgr8(topFb, 400, 240, 72, 164, "L/R:PAGE  X:PEEK  TOUCH:MOVE", 255, 180, 120);
    }

    const int boardX = 40, boardY = 8, sqSize = 28;
    bool blindClosed = (sMode == MODE_BLIND && sPeekFrames <= 0);

    if (blindClosed) {
        draw_bgr8_rect(botFb, 320, 240, boardX, boardY, sqSize * 8, sqSize * 8, 22, 26, 44);
        draw_text_bgr8(botFb, 320, 240, 82, 100, "BLINDFOLD BOARD CLOSED", 130, 235, 255);
        draw_text_bgr8(botFb, 320, 240, 74, 122, "LISTEN TO MOVES + TOUCH", 220, 225, 240);
    } else {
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
                if (viewBoard && viewBoard->board[sqIdx] != 0) {
                    draw_piece_sprite(botFb, 320, 240, px + 6, py + 6, viewBoard->board[sqIdx]);
                }
            }
        }
    }

    if (sdReady) {
        draw_bgr8_rect(topFb, 400, 240, 376, 220, 12, 12, 60, 220, 120);
    }
}

UIMode UI_GetMode(void) { return sMode; }
ClockState *UI_GetClock(void) { return &sClock; }
ReviewLog *UI_GetReview(void) { return &sReview; }
const StorageProfile *UI_GetProfile(void) { return &sProfile; }
#include "ui.h"
#include "audio_ndsp.h"
#include <stdio.h>
#include <string.h>

#define BOOK_PAGE_COUNT 16
#define BLIND_LINE_CHARS 54
#define BLIND_LINES_PER_PAGE 2
#define BLIND_PAGE_CHARS (BLIND_LINE_CHARS * BLIND_LINES_PER_PAGE)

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
static int sPromoChoice = 5;
static bool sBookOpen = false;
static int sBookPage = 0;
static int sBookBookmark = 0;
static int sBlindPage = 0;
static int sPeekFrames = 0;
static char sStatusMsg[64] = "Ready";

typedef struct {
    const char *chapter;
    const char *title;
    const char *line1;
    const char *line2;
    const char *drill;
} StoryCourse;

static const StoryCourse kCourseBook[BOOK_PAGE_COUNT] = {
    { "CH.1 PAWN COMET",       "GOTHAM CENTER LAW",     "HOLD E4 AND D4 LIKE STARLIGHT",     "DON'T DROP TEMPO ON EARLY PAWNS",     "DRILL: E2-E4 E7-E5 NF3 NC6" },
    { "CH.2 KNIGHT WARP",      "TAL FORK OBSERVATORY",  "OUTPOSTS ON F5/D5 BEND THE BOARD",    "WATCH FOR DOUBLE ATTACKS ON K+R",     "DRILL: NF3-G5 F7-F6? QH5+" },
    { "CH.3 BISHOP STARLIGHT", "LONG DIAGONAL RAYS",    "PAIR BISHOPS WITH X-RAY PINS",      "TRADE ONLY WHEN OPENING FILES",       "DRILL: BC4 THEN NG5 PRESSURE" },
    { "CH.4 ROOK DOME",        "7TH RANK INVASION",     "DOUBLING ROOKS CRUSHES BACK RANKS",   "CASTLE EARLY TO KEEP KING SAFE",       "DRILL: O-O THEN RAD1 / RFE1" },
    { "CH.5 QUEEN SUPERNOVA",  "DEFLECTION & TACTICS",  "CALCULATE CHECKS BEFORE CAPTURES",    "WHEN IN DOUBT, OPEN THE KING",        "DRILL: QXH7+ KXH7 NG5+" },
    { "CH.6 KING ENDGAME",     "KARPOV PROPHYLAXIS",    "ACTIVATE YOUR KING IN THE FINALE",    "OPPOSITION + PAWN BREAKS WIN",         "DRILL: KE2 THEN D5 / C5" },
    { "CH.7 SICILIAN NEBULA",  "ASYMMETRIC COUNTER",    "FIGHT FOR D4 ON BLACK'S TERMS",       "OPEN C-FILE FOR ROOK PRESSURE",       "DRILL: E4 C5 NF3 D6 D4 CXD4" },
    { "CH.8 CARO-KANN SHIELD", "IRON LIGHT SQUARES",    "HOLD E5 WITH SOLID PAWN CHAINS",     "SWAP BAD BISHOPS AT THE RIGHT TIME",   "DRILL: E4 C6 D4 D5 NC3 DXE4" },
    { "CH.9 LONDON ORBIT",     "QUIET GRAVITY",         "BUILD THE D4/BF4/E3 TRIANGLE",      "STAY FLEXIBLE AGAINST FLANK BREAKS",   "DRILL: D4 NF6 BF4 E6 E3 C5" },
    { "CH.10 PIN PRISM",       "X-RAY ALIGNMENT",       "STACK QUEENS/ROOKS BEHIND PINS",     "WIN MATERIAL BY OVER-ATTACKING",      "DRILL: BG5 H6 BH4 G5 BG3" },
    { "CH.11 DISCOVERY WARP",  "BLINDSIDE STRIKE",      "STEP ASIDE TO UNLEASH RAYS",          "CHECK WITH THE MOVING PIECE FIRST",   "DRILL: NE5+ OR BB5+ FORKS" },
    { "CH.12 SACRIFICE COMET", "TAL INITIATIVE",        "TRADE MATERIAL FOR KING EXPOSURE",    "COUNT ATTACKERS VS DEFENDERS",         "DRILL: BXF7+ KXF7 NG5+" },
    { "CH.13 PROPHYLAXIS",     "KARPOV RADAR",          "STOP THEIR COUNTERPLAY EARLY",       "IMPROVE WORST PIECE BEFORE ATTACK",   "DRILL: H3 OR A3 TO KILL JUMPS" },
    { "CH.14 PAWN STORM",      "SHELTER BREACH",        "PUSH G4/H4 WHEN CENTER IS LOCKED",   "OPEN H-FILE FOR MATING NETS",         "DRILL: G4 H4 KG2 RG1" },
    { "CH.15 ROOK LAB",        "BRIDGE & CUTOFF",       "DRIVE ENEMY KING OFF THE FILE",      "KEEP ROOK ACTIVE BEHIND PASSED PAWN", "DRILL: RA8+ KB7 RB8+" },
    { "CH.16 FINAL CLOCK",     "BLINDFOLD CALM",        "VISUALIZE 2 PLIES BEFORE TOUCH",    "PREMOVE SAFE RECAPTURES ONLY",        "DRILL: BREATHE + 1.E4 E5" }
};

static const char *kPieceNames[PIECE_COUNT] = {
    "CLASSIC", "NEO", "WOOD", "BASES", "ICY SEA", "GLASS", "3D STAUNTON"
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

static int blind_total_pages(const ChessState *game) {
    if (!game || !game->pgnMoves[0]) return 1;
    int len = (int)strlen(game->pgnMoves);
    int pages = (len + BLIND_PAGE_CHARS - 1) / BLIND_PAGE_CHARS;
    return (pages < 1) ? 1 : pages;
}

static void play_piece_cue(int pieceType, bool isCapture, bool isCastle, bool inCheck, ChessResult res) {
    if (res == RESULT_CHECKMATE_WHITE || res == RESULT_CHECKMATE_BLACK) {
        if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/mate.wav", 0.95f)) {
            Audio_PlayCue(AUDIO_CUE_MATE, 0.95f);
        }
        return;
    }
    if (res == RESULT_STALEMATE || res == RESULT_DRAW_50MOVE || res == RESULT_DRAW_INSUFFICIENT) {
        if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/draw.wav", 0.85f)) {
            Audio_PlayCue(AUDIO_CUE_DRAW, 0.85f);
        }
        return;
    }
    if (inCheck) {
        if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/check.wav", 0.92f)) {
            Audio_PlayCue(AUDIO_CUE_CHECK, 0.92f);
        }
        return;
    }
    if (isCastle) {
        if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/castle.wav", 0.90f)) {
            Audio_PlayCue(AUDIO_CUE_CASTLE, 0.90f);
        }
        return;
    }
    if (isCapture) {
        if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/capture.wav", 0.90f)) {
            Audio_PlayCue(AUDIO_CUE_CAPTURE, 0.90f);
        }
        return;
    }

    switch (pieceType) {
        case 2:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/knight.wav", 0.85f))
                Audio_PlayCue(AUDIO_CUE_KNIGHT, 0.85f);
            break;
        case 3:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/bishop.wav", 0.85f))
                Audio_PlayCue(AUDIO_CUE_BISHOP, 0.85f);
            break;
        case 4:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/rook.wav", 0.85f))
                Audio_PlayCue(AUDIO_CUE_ROOK, 0.85f);
            break;
        case 5:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/queen.wav", 0.88f))
                Audio_PlayCue(AUDIO_CUE_QUEEN, 0.88f);
            break;
        case 6:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/king.wav", 0.88f))
                Audio_PlayCue(AUDIO_CUE_KING, 0.88f);
            break;
        default:
            if (!Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/pawn.wav", 0.82f) &&
                !Audio_TryPlayWav("sdmc:/3ds/magician_boa/sfx/move.wav", 0.82f)) {
                Audio_PlayCue(AUDIO_CUE_PAWN, 0.82f);
            }
            break;
    }
}

static void commit_player_move(ChessState *game, ChessMove move) {
    if (sMode == MODE_PUZZLES) {
        bool ok = Modes_CheckPuzzleMove(&sModes, move, game);
        Audio_PlayCue(ok ? AUDIO_CUE_PUZZLE_OK : AUDIO_CUE_PUZZLE_BAD, 0.90f);
        snprintf(sStatusMsg, sizeof(sStatusMsg), ok ? "Rush +%d" : "Miss! -10s", sModes.rushScore);
        sHasSelection = false;
        sHasPendingMove = false;
        return;
    }

    int piece = game->board[move.from];
    int pType = (piece < 0) ? -piece : piece;
    int promo = (pType == 1 && (move.to / 8 == 7 || move.to / 8 == 0)) ? sPromoChoice : 0;

    ChessState before = *game;
    if (!Chess_ApplyMoveEx(game, &move, promo)) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Illegal move");
        return;
    }

    Clock_OnMove(&sClock, before.sideToMove);
    UI_RecordMoveReview(&before, game, game->san);
    Storage_AppendMove(game, move);

    bool isCapture = (before.board[move.to] != 0) ||
                     (pType == 1 && move.to == before.epSquare);
    bool isCastle = (pType == 6 && ((move.to - move.from == 2) || (move.from - move.to == 2)));

    play_piece_cue(pType, isCapture, isCastle, game->inCheck, game->result);

    if (sMode == MODE_BLIND) {
        sModes.blindPoints += isCapture ? 2 : 1;
        snprintf(sModes.lastBlindSan, sizeof(sModes.lastBlindSan), "%s", game->san);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "BLIND #%d: %s", game->moveCount, game->san);
        sBlindPage = blind_total_pages(game) - 1;
    } else if (game->gameOver) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "END: %s", game->san);
    } else if (game->inCheck) {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "CHECK %s", game->san);
    } else {
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Move %s", game->san);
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
    const int boardX = 40, boardY = 8, sqSize = 28;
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

static void draw_piece_sprite(u8 *fb, int w, int h, int x, int y, int piece) {
    static const char *kPawn[16] = {
        "................","................","......####......",".....######.....",
        ".....######.....","......####......",".....######.....","......####......",
        "......####......",".....######.....","....########....","....########....",
        "...##########...","..############..","..############..","................"
    };
    static const char *kKnight[16] = {
        "................",".....###..#.....","....########....","...##########...",
        "..###########...","..####.######...","..###..######...","..##..#######...",
        "......######....",".....#######....","....########....","....########....",
        "...##########...","..############..","..############..","................"
    };
    static const char *kBishop[16] = {
        "................",".......##.......","......####......",".....##..##.....",
        "....###..###....","....########....",".....######.....","......####......",
        ".....######.....",".....######.....","....########....","....########....",
        "...##########...","..############..","..############..","................"
    };
    static const char *kRook[16] = {
        "................","..###.###.###...","..###.###.###...","..###########...",
        "..###########...","...#########....","....#######.....","....#######.....",
        "....#######.....","....#######.....","...#########....","...#########....",
        "..###########...","..############..","..############..","................"
    };
    static const char *kQueen[16] = {
        "................",".#...#.##.#...#.",".#####.#####.##.",".##.##.##.##.##.",
        "..############..","..############..","...##########...","....########....",
        "....########....","....########....","...##########...","...##########...",
        "..############..","..############..","..############..","................"
    };
    static const char *kKing[16] = {
        "................",".......##.......",".....######.....",".......##.......",
        "....########....","...###.##.###...","..####.##.####..","..############..",
        "...##########...","....########....","....########....","...##########...",
        "..############..","..############..","..############..","................"
    };
    int type = (piece < 0) ? -piece : piece;
    const char **mask = kPawn;
    if (type == 2) mask = kKnight;
    else if (type == 3) mask = kBishop;
    else if (type == 4) mask = kRook;
    else if (type == 5) mask = kQueen;
    else if (type == 6) mask = kKing;
    if (type < 1 || type > 6) return;

    bool isWhite = (piece > 0);
    u8 fr = isWhite ? 248 : 32, fg = isWhite ? 248 : 36, fbC = isWhite ? 244 : 46;
    u8 or_ = isWhite ? 28 : 225, og = isWhite ? 28 : 228, ob = isWhite ? 32 : 235;

    for (int ry = 0; ry < 16; ry++) {
        for (int rx = 0; rx < 16; rx++) {
            if (mask[ry][rx] == '#') {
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
        case '?': { static const u8 g[7]={0x0E,0x11,0x02,0x04,0x04,0x00,0x04}; return g[row]; }
        case '/': { static const u8 g[7]={0x01,0x02,0x04,0x08,0x10,0x00,0x00}; return g[row]; }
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
    sProfile.frame = FRAME_NEON;
    sProfile.pieceSet = PIECE_NEO;
    sBookBookmark = 0;
    sBookPage = 0;
    sBlindPage = 0;
}

void UI_Exit(void) {
    Storage_SaveProfile(&sProfile);
}

void UI_TickModes(int elapsedMs) {
    Modes_Tick(&sModes, elapsedMs);
    if (sPeekFrames > 0) sPeekFrames--;
}

void UI_RecordMoveReview(const ChessState *before, const ChessState *after, const char *san) {
    Review_Record(&sReview, before, after, san);
}

void UI_Update(ChessState *game, u32 down, u32 held) {
    (void)held;
    if (!game) return;

    if (down & KEY_START) {
        sBookOpen = !sBookOpen;
        if (sBookOpen) sBookPage = sBookBookmark;
        Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.85f);
        snprintf(sStatusMsg, sizeof(sStatusMsg),
                 sBookOpen ? "Book CH.%d" : "Book closed", sBookPage + 1);
        return;
    }

    if (sBookOpen) {
        if (down & KEY_DRIGHT) {
            sBookPage = (sBookPage + 1) % BOOK_PAGE_COUNT;
            Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.85f);
        }
        if (down & KEY_DLEFT) {
            sBookPage = (sBookPage + BOOK_PAGE_COUNT - 1) % BOOK_PAGE_COUNT;
            Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.85f);
        }
        if (down & KEY_B) {
            sBookBookmark = sBookPage;
            Audio_PlayCue(AUDIO_CUE_PUZZLE_OK, 0.8f);
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Bookmarked CH.%d", sBookBookmark + 1);
        }
        return;
    }

    if (sMode == MODE_BLIND) {
        int totalPages = blind_total_pages(game);
        if (sBlindPage >= totalPages) sBlindPage = totalPages - 1;
        if (down & KEY_DRIGHT) {
            sBlindPage = (sBlindPage + 1) % totalPages;
            Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.75f);
        }
        if (down & KEY_DLEFT) {
            sBlindPage = (sBlindPage + totalPages - 1) % totalPages;
            Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.75f);
        }
    }

    if (down & KEY_DUP) {
        sPromoChoice = (sPromoChoice >= 5) ? 2 : sPromoChoice + 1;
        Audio_PlayCue(AUDIO_CUE_STYLE, 0.8f);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Promo:%s", promo_name(sPromoChoice));
    }
    if (down & KEY_DDOWN) {
        sPromoChoice = (sPromoChoice <= 2) ? 5 : sPromoChoice - 1;
        Audio_PlayCue(AUDIO_CUE_STYLE, 0.8f);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Promo:%s", promo_name(sPromoChoice));
    }

    if (down & KEY_Y) {
        sFlipBoard = !sFlipBoard;
        Audio_PlayCue(AUDIO_CUE_STYLE, 0.8f);
    }

    if (down & KEY_SELECT) {
        sProfile.pieceSet = (sProfile.pieceSet + 1) % PIECE_COUNT;
        sProfile.frame = (sProfile.frame + 1) % FRAME_COUNT;
        sFlairIdx = (sFlairIdx + 1) % 4;
        sThemeIdx = (sThemeIdx + 1) % 4;
        sGameSlot = (sGameSlot % 20) + 1;
        Audio_PlayCue(AUDIO_CUE_STYLE, 0.85f);
        snprintf(sStatusMsg, sizeof(sStatusMsg), "Pack:%s", kPieceNames[sProfile.pieceSet]);
    }

    if (down & KEY_R) {
        if (sMode == MODE_REVIEW) {
            Review_Step(&sReview, 1);
        } else {
            sMode = (UIMode)((sMode + 1) % 5);
            Modes_Enter(&sModes, sMode, game);
            if (sMode == MODE_BLIND) {
                sModes.boardHidden = true;
                sBlindPage = blind_total_pages(game) - 1;
            }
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
            sPeekFrames = 120;
            Audio_PlayCue(AUDIO_CUE_BOOK_PAGE, 0.7f);
            snprintf(sStatusMsg, sizeof(sStatusMsg), "Peek 2S");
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
                    Audio_PlayCue(AUDIO_CUE_PREMOVE, 0.85f);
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

    draw_bgr8_rect(topFb, 400, 240, 0, 0, 400, 240, 14, 18, 34);
    draw_bgr8_rect(botFb, 320, 240, 0, 0, 320, 240, 12, 14, 24);

    if (sBookOpen) {
        const StoryCourse *c = &kCourseBook[sBookPage];
        draw_bgr8_rect(topFb, 400, 240, 16, 16, 368, 208, 26, 36, 66);
        draw_bgr8_rect(topFb, 400, 240, 20, 20, 360, 200, 16, 22, 42);
        draw_text_bgr8(topFb, 400, 240, 32, 34, c->chapter, 120, 245, 255);
        if (sBookPage == sBookBookmark) {
            draw_text_bgr8(topFb, 400, 240, 310, 34, "BMK", 255, 225, 90);
        }
        draw_text_bgr8(topFb, 400, 240, 32, 56, c->title, 255, 220, 120);
        draw_text_bgr8(topFb, 400, 240, 32, 92, c->line1, 235, 242, 255);
        draw_text_bgr8(topFb, 400, 240, 32, 112, c->line2, 210, 222, 245);
        draw_text_bgr8(topFb, 400, 240, 32, 152, c->drill, 130, 240, 185);
        draw_text_bgr8(topFb, 400, 240, 32, 194, "L/R:PAGE  B:BOOKMARK  START:EXIT", 170, 185, 220);

        draw_bgr8_rect(botFb, 320, 240, 24, 48, 272, 144, 22, 28, 52);
        char pg[32];
        snprintf(pg, sizeof(pg), "PAGE %d OF %d", sBookPage + 1, BOOK_PAGE_COUNT);
        draw_text_bgr8(botFb, 320, 240, 108, 74, pg, 255, 225, 130);
        draw_text_bgr8(botFb, 320, 240, 44, 112, "GOTHAM COMET COURSE BOOK", 210, 235, 255);
        char bmk[32];
        snprintf(bmk, sizeof(bmk), "BOOKMARK: CH.%d", sBookBookmark + 1);
        draw_text_bgr8(botFb, 320, 240, 88, 138, bmk, 130, 220, 255);
        return;
    }

    const ChessState *viewBoard = game;
    if (sMode == MODE_REVIEW) {
        const ChessState *snap = Review_GetBoardAtCursor(&sReview);
        if (snap) viewBoard = snap;
    }

    int cp = viewBoard ? viewBoard->evalCp : 0;
    int whitePct = 50 + (cp / 12);
    if (whitePct < 5) whitePct = 5;
    if (whitePct > 95) whitePct = 95;
    draw_bgr8_rect(topFb, 400, 240, 72, 16, 320, 12, 40, 40, 48);
    draw_bgr8_rect(topFb, 400, 240, 72, 16, (320 * whitePct) / 100, 12, 235, 235, 240);

    char hud[96];
    snprintf(hud, sizeof(hud), "MODE:%s W:%dS B:%dS",
             kModeNames[sMode], sClock.whiteMs / 1000, sClock.blackMs / 1000);
    draw_text_bgr8(topFb, 400, 240, 72, 42, hud, 230, 238, 250);

    snprintf(hud, sizeof(hud), "PACK:%s P:%s BMK:CH.%d",
             kPieceNames[sProfile.pieceSet], promo_name(sPromoChoice), sBookBookmark + 1);
    draw_text_bgr8(topFb, 400, 240, 72, 60, hud, 140, 225, 190);
    draw_text_bgr8(topFb, 400, 240, 72, 80, sStatusMsg, 255, 220, 120);

    if (sMode == MODE_BLIND) {
        int totalPages = blind_total_pages(game);
        int page = (sBlindPage < totalPages) ? sBlindPage : (totalPages - 1);
        char hdr[48];
        snprintf(hdr, sizeof(hdr), "MOVES %d/%d:", page + 1, totalPages);
        draw_text_bgr8(topFb, 400, 240, 72, 104, hdr, 120, 240, 255);

        const char *log = (game && game->pgnMoves[0]) ? game->pgnMoves : "(no moves yet)";
        int len = (int)strlen(log);
        int start = page * BLIND_PAGE_CHARS;
        char lineA[BLIND_LINE_CHARS + 2] = {0};
        char lineB[BLIND_LINE_CHARS + 2] = {0};
        if (start < len) {
            int nA = len - start;
            if (nA > BLIND_LINE_CHARS) nA = BLIND_LINE_CHARS;
            memcpy(lineA, log + start, (size_t)nA);
            if (start + nA < len) {
                int nB = len - (start + nA);
                if (nB > BLIND_LINE_CHARS) nB = BLIND_LINE_CHARS;
                memcpy(lineB, log + start + nA, (size_t)nB);
            }
        }
        draw_text_bgr8(topFb, 400, 240, 72, 122, lineA, 240, 245, 255);
        if (lineB[0]) draw_text_bgr8(topFb, 400, 240, 72, 138, lineB, 200, 215, 240);
        draw_text_bgr8(topFb, 400, 240, 72, 164, "L/R:PAGE  X:PEEK  TOUCH:MOVE", 255, 180, 120);
    }

    const int boardX = 40, boardY = 8, sqSize = 28;
    bool blindClosed = (sMode == MODE_BLIND && sPeekFrames <= 0);

    if (blindClosed) {
        draw_bgr8_rect(botFb, 320, 240, boardX, boardY, sqSize * 8, sqSize * 8, 22, 26, 44);
        draw_text_bgr8(botFb, 320, 240, 82, 100, "BLINDFOLD BOARD CLOSED", 130, 235, 255);
        draw_text_bgr8(botFb, 320, 240, 74, 122, "LISTEN TO MOVES + TOUCH", 220, 225, 240);
    } else {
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
                if (viewBoard && viewBoard->board[sqIdx] != 0) {
                    draw_piece_sprite(botFb, 320, 240, px + 6, py + 6, viewBoard->board[sqIdx]);
                }
            }
        }
    }

    if (sdReady) {
        draw_bgr8_rect(topFb, 400, 240, 376, 220, 12, 12, 60, 220, 120);
    }
}

UIMode UI_GetMode(void) { return sMode; }
ClockState *UI_GetClock(void) { return &sClock; }
ReviewLog *UI_GetReview(void) { return &sReview; }
const StorageProfile *UI_GetProfile(void) { return &sProfile; }
