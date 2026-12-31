#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "audio_ndsp.h"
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
    Storage_SetAvailable(sdReady);

    bool audioReady = Audio_Init();
    (void)audioReady;

    UI_Init();

    ChessState game;
    Chess_Init(&game);

    ReviewLog *rev = UI_GetReview();
    if (rev) Review_SetStart(rev, &game);

    u64 prevTick = svcGetSystemTick();

    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        u32 held = hidKeysHeld();
        if (down & KEY_START) break;

        u64 nowTick = svcGetSystemTick();
        int elapsedMs = (int)((nowTick - prevTick) * 1000ULL / SYSCLOCK_ARM11);
        prevTick = nowTick;
        if (elapsedMs < 0 || elapsedMs > 500) elapsedMs = 16;

        ClockState *clk = UI_GetClock();
        if (clk) Clock_Tick(clk, game.sideToMove, elapsedMs);
        UI_TickModes(elapsedMs);

        UI_Update(&game, down, held);

        if (UI_GetMode() == MODE_PLAY && !game.gameOver && game.sideToMove == SIDE_BLACK) {
            ChessMove aiMove;
            bool gotBook = Modes_PickBotOpeningMove(Engine_GetBot(), &game, &aiMove);
            if (gotBook || Engine_ChooseMove(&game, &aiMove)) {
                ChessState before = game;
                if (Chess_ApplyMove(&game, &aiMove)) {
                    if (clk) Clock_OnMove(clk, before.sideToMove);
                    UI_RecordMoveReview(&before, &game, game.san);
                    Storage_AppendMove(&game, aiMove);
                }
            }
        }

        UI_Draw(&game, sdReady);

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    if (sdReady) {
        Storage_ExportPGN(&game);
    }

    UI_Exit();
    Audio_Exit();
    gfxExit();
    return 0;
}
