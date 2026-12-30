#include <3ds.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "chess.h"
#include "engine.h"
#include "storage.h"
#include "ui.h"

int main(void) {
    Result rc = gfxInitDefault();
    if (R_FAILED(rc)) return 1;

    UI_Init();

    rc = sdmcInit();
    bool sdReady = R_SUCCEEDED(rc);
    if (sdReady && !Storage_Init()) {
        sdReady = false;
    }

    ChessState game;
    Chess_Init(&game);
    Engine_Init();

    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown();
        u32 held = hidKeysHeld();
        if (down & KEY_START) break;

        UI_Update(&game, down, held);
        UI_Draw(&game, sdReady);

        if (game.sideToMove == SIDE_BLACK && UI_GetMode() == MODE_PLAY && !game.gameOver) {
            ChessMove reply = {0};
            if (Engine_ChooseMove(&game, &reply)) {
                Chess_ApplyMove(&game, &reply);
                if (sdReady) Storage_AppendMove(&game, reply);
            }
        }

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    if (sdReady) {
        if (Storage_SaveProfile(UI_GetProfile()) && game.ply > 0) {
            Storage_ExportPGN(&game);
        }
        sdmcExit();
    }

    gfxExit();
    return 0;
}
