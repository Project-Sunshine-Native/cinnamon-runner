#include "nativeScripts/native_runtime.h"

#include "runner.h"

#include <string.h>

static int32_t boxingRoom;

static bool backgroundEffectDraw(VMContext* ctx, RValue* outResult) {
    if (ctx->runner->currentRoomIndex != boxingRoom) return false;
    *outResult = RValue_makeUndefined();
    return true;
}

void NativeChapter2BackgroundEffectDraw_register(VMContext* ctx) {
    boxingRoom = -1;
    for (uint32_t i = 0; i < ctx->dataWin->room.count; ++i) {
        if (strcmp(ctx->dataWin->room.rooms[i].name, "room_dw_cyber_queen_boxing") == 0) {
            boxingRoom = (int32_t)i;
            break;
        }
    }
    if (boxingRoom < 0) return;
    VM_registerNativeScript(ctx, "gml_Object_obj_3d_bg_effect_Draw_0", backgroundEffectDraw);
}
