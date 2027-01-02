// please please PLEASE if you edit this file do NOT put natives directly in the if/else chain, put them in their own static register function. 
#include "native_scripts.h"
#include "generated/generated_native_scripts.h"
#include "vm.h"

#include <string.h>

// DELTARUNE Chapter 1 native script registration
void NativePurplegrassDraw_register(VMContext* ctx);
void NativeBattlecontrollerDraw_register(VMContext* ctx);
void NativeWriterDraw_register(VMContext* ctx);
void NativeCharbox_register(VMContext* ctx);
void NativeBattlebackDraw_register(VMContext* ctx);
void NativeSelectionMatrix_register(VMContext* ctx);
void NativeMaincharaEndStep_register(VMContext* ctx);
void NativeTimeBeginStep_register(VMContext* ctx);
void NativeRegularBulletStep_register(VMContext* ctx);
void NativeHeartStep_register(VMContext* ctx);
void NativeDarkcontrollerDraw_register(VMContext* ctx);
void NativeCaterpillarEndStep_register(VMContext* ctx);
void NativeDeviceChoiceDraw_register(VMContext* ctx);
void NativeDarkPonmanDraw_register(VMContext* ctx);
void NativeDarkPonmanStep_register(VMContext* ctx);
void NativeLightfairyDraw_register(VMContext* ctx);
void NativeLightfairyStep_register(VMContext* ctx);
void NativeScissordancerStep_register(VMContext* ctx);



static void registerDeltaruneChapter1(VMContext* ctx) {
    NativePurplegrassDraw_register(ctx);
    NativeBattlecontrollerDraw_register(ctx);
    NativeWriterDraw_register(ctx);
    NativeBattlebackDraw_register(ctx);
    NativeHeartStep_register(ctx);
    NativeDarkcontrollerDraw_register(ctx);
    NativeDeviceChoiceDraw_register(ctx);
    NativeCharbox_register(ctx);
    NativeSelectionMatrix_register(ctx);
    NativeMaincharaEndStep_register(ctx);
    NativeTimeBeginStep_register(ctx);
    NativeRegularBulletStep_register(ctx);
    NativeCaterpillarEndStep_register(ctx);
    NativeDarkPonmanDraw_register(ctx);
    NativeDarkPonmanStep_register(ctx);
    NativeLightfairyDraw_register(ctx);
    NativeLightfairyStep_register(ctx);
    NativeScissordancerStep_register(ctx);
}

// We dont want the scripts running on a different completely unrelated game, so we'll check to see if the name here matches the running games name in the GEN8 chunk. If not, dont run the scripts
// This also: Doesnt fucking matter since this is for DELTARUNE Chapter 1 only
void NativeScripts_registerAll(VMContext* ctx) {
    const char* title = ctx->dataWin->gen8.displayName;
    if (title == NULL) return;
    if (strcmp(title, "UNDERTALE") == 0) {
        GeneratedNativeScripts_registerAll(ctx);
    } else if (strcmp(title, "DELTARUNE Chapter 1") == 0) {
        registerDeltaruneChapter1(ctx);
    }
}
