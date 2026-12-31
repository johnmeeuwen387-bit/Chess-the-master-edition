#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "chess.h"
#include "engine.h"
#include "modes.h"
#include "review.h"
#include "storage.h"
#include "ui.h"

int main(void) {
    gfxInitDefault();
    srand((unsigned int)time(NULL));

    bool sdReady = Storage_Init();
    UI_Init();

    ChessState game;
    Chess_Init(&game);

    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        u32 held = hidKeysHeld();

        if (down & KEY_START) break;

        UI_Update(&game, down, held);

        if (UI_GetMode() == MODE_PLAY && !game.gameOver && game.sideToMove == SIDE_BLACK) {
            ChessMove aiMove;
            if (Engine_ChooseMove(&game, &aiMove)) {
                ChessState before = game;
                if (Chess_ApplyMove(&game, &aiMove)) {
                    ClockState *clk = (ClockState *)UI_GetClock();
                    Clock_OnMove(clk, before.sideToMove);
                    UI_RecordMoveReview(&before, &game, game.san);
                }
            }
        }

        UI_Draw(&game, sdReady);

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    if (sdReady) {
        Storage_SaveProfile(UI_GetProfile());
        Storage_ExportPGN(&game);
    }

    gfxExit();
    return 0;
}
