#include "modes.h"
#include <stdio.h>
#include <string.h>

static const char *studyTitles[4] = {
    "Italian Game: Center Control",
    "Sicilian Defense: Counterplay",
    "London System: Solid Setup",
    "Rook Endgames: Lucena & Cut"
};

static const char *studyConcepts[4] = {
    "TAL: Open lines & initiative over material.",
    "KARPOV: Prophylaxis, restrict counterplay.",
    "GOTHAM: Develop pieces, castle early.",
    "ENDGAME: King activity decides pawns."
};

static const char *studyLines[4][4] = {
    {"e4", "e5", "Nf3", "Nc6"},
    {"e4", "c5", "Nf3", "d6"},
    {"d4", "d5", "Bf4", "Nf6"},
    {"Kf6", "Ke6", "Rd6+", "Kf5"}
};

static const char *puzzlePrompts[4] = {
    "PUZZLE #1: Claim center control (e4)",
    "PUZZLE #2: Develop knight to f3 (Nf3)",
    "PUZZLE #3: Queen-side push (d4)",
    "PUZZLE #4: Active king/rook drill"
};

void Modes_Init(ModeState *m) {
    memset(m, 0, sizeof(*m));
    m->puzzleRating = 820;
    m->rushTimerSec = 180;
    m->blindPoints = 10;
    m->blindBoardVisible = false;
    snprintf(m->lastMoveAnnounce, sizeof(m->lastMoveAnnounce), "START");
}

void Modes_Enter(ModeState *m, ChessState *g, int mode) {
    if (mode == 1) { /* PUZZLE */
        Chess_Init(g);
        m->rushScore = 0;
        m->rushTimerSec = 180;
        m->puzzleStreak = 0;
    } else if (mode == 2) { /* STUDY */
        Chess_Init(g);
        m->studyStep = 0;
    } else if (mode == 3) { /* BLIND */
        m->blindBoardVisible = false;
    }
}

void Modes_OnMove(ModeState *m, const ChessState *g, const char *san, int mode, bool solved) {
    (void)g;
    if (san && san[0]) {
        snprintf(m->lastMoveAnnounce, sizeof(m->lastMoveAnnounce), "%s", san);
    }

    if (mode == 3) {
        m->blindPoints += 2;
        m->blindBoardVisible = false;
    } else if (mode == 1) {
        if (solved) {
            m->puzzleStreak++;
            if (m->puzzleStreak > m->puzzleBestStreak) m->puzzleBestStreak = m->puzzleStreak;
            m->rushScore++;
            if (m->rushScore > m->rushBest) m->rushBest = m->rushScore;
            m->puzzleRating += 14;
            m->puzzleIndex = (m->puzzleIndex + 1) % 4;
        } else {
            m->puzzleStreak = 0;
            m->puzzleRating -= 10;
            if (m->puzzleRating < 200) m->puzzleRating = 200;
        }
    }
}

bool Modes_RevealBlindBoard(ModeState *m) {
    if (m->blindPoints < 1) return false;
    m->blindPoints -= 1;
    m->blindReveals += 1;
    m->blindBoardVisible = true;
    return true;
}

BlindRank Modes_GetBlindRank(int points) {
    if (points >= 60) return BLIND_RANK_GM;
    if (points >= 40) return BLIND_RANK_MASTER;
    if (points >= 25) return BLIND_RANK_GOLD;
    if (points >= 12) return BLIND_RANK_SILVER;
    return BLIND_RANK_BRONZE;
}

const char *Modes_BlindRankName(BlindRank r) {
    switch (r) {
        case BLIND_RANK_GM:     return "GRANDMASTER";
        case BLIND_RANK_MASTER: return "MASTER";
        case BLIND_RANK_GOLD:   return "GOLD";
        case BLIND_RANK_SILVER: return "SILVER";
        default:                return "BRONZE";
    }
}

int Modes_StudyChapterCount(void) { return 4; }
const char *Modes_StudyTitle(int chapter) { return studyTitles[chapter % 4]; }
const char *Modes_StudyConcept(int chapter) { return studyConcepts[chapter % 4]; }
int Modes_StudyLineCount(int chapter) { (void)chapter; return 4; }
const char *Modes_StudyMove(int chapter, int step) { return studyLines[chapter % 4][step % 4]; }
const char *Modes_PuzzlePrompt(int index) { return puzzlePrompts[index % 4]; }
