#include <3ds.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "audio_ndsp.h"
#include "chess.h"
#include "engine.h"
#include "modes.h"
#include "review.h"
#include "storage.h"
#include "ui.h"

int main(void) {
    gfxInitDefault();
    gfxSet3D(false);

    bool sdReady = Storage_Init();
    bool audioReady = Audio_Init();
    (void)audioReady;

    ChessState game;
    Chess_Init(&game);
    UI_Init();

    u64 lastTick = svcGetSystemTick();
    int aiThinkMs = 0;

    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        u32 held = hidKeysHeld();

        if (down & KEY_SELECT && (held & KEY_START)) {
            break;
        }

        u64 now = svcGetSystemTick();
        double deltaMs = (double)(now - lastTick) * 1000.0 / (double)SYSCLOCK_ARM11;
        lastTick = now;
        int elapsedMs = (deltaMs > 0.0 && deltaMs < 1000.0) ? (int)deltaMs : 16;

        UI_Update(&game, down, held);
        UI_TickModes(elapsedMs);

        ClockState *clk = UI_GetClock();
        if (clk && !game.gameOver && UI_GetMode() == MODE_PLAY) {
            Clock_Tick(clk, game.sideToMove, elapsedMs);
        }

        if (UI_GetMode() == MODE_PLAY && !game.gameOver && game.sideToMove == SIDE_BLACK) {
            aiThinkMs += elapsedMs;
            if (aiThinkMs >= 350) {
                aiThinkMs = 0;
                ChessMove aiMove;
                bool gotMove = Modes_PickBotOpeningMove(Engine_GetBot(), &game, &aiMove);
                if (!gotMove) {
                    gotMove = Engine_ChooseMove(&game, &aiMove);
                }
                if (gotMove) {
                    ChessState before = game;
                    if (Chess_ApplyMove(&game, &aiMove)) {
                        if (clk) Clock_OnMove(clk, before.sideToMove);
                        UI_RecordMoveReview(&before, &game, game.san);
                        Storage_AppendMove(&game, aiMove);
                    }
                }
            }
        } else {
            aiThinkMs = 0;
        }

        UI_Draw(&game, sdReady);

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    UI_Exit();
    Audio_Exit();
    gfxExit();
    return 0;
}
