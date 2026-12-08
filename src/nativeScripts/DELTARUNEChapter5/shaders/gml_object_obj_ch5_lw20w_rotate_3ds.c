#include "../chapter5_native_common.h"

#ifdef PLATFORM_3DS
// untested and most likely jank, take a look at the renderer if this isnt working. sorry i couldnt polish it off in time
// i know i dont leave comments too much but if this shader isnt working just remember to remove the two methods 
// theyre obsolete otherwise (?)
void C3D_clearSurfacePixelSnapshotRooms(void);
void C3D_addSurfacePixelSnapshotRoom(int32_t roomIndex);

static const char* const kRotateCaptureRooms[] = {
    "room_town_noellehouse",
    "room_town_school",
    "room_lw_noellehouse_dess",
};

// i mean itll do right
void NativeChapter5RotateCapture_register(VMContext* ctx) {
    C3D_clearSurfacePixelSnapshotRooms();
    if (!Chapter5_isGame(ctx)) return;
    const DataWin* dataWin = ctx->dataWin;
    for (size_t n = 0; n < sizeof(kRotateCaptureRooms) / sizeof(kRotateCaptureRooms[0]); ++n) {
        for (uint32_t i = 0; i < dataWin->room.count; ++i) {
            const char* name = dataWin->room.rooms[i].name;
            if (name != NULL && strcmp(name, kRotateCaptureRooms[n]) == 0) {
                C3D_addSurfacePixelSnapshotRoom((int32_t)i);
                break;
            }
        }
    }
}
#else
void NativeChapter5RotateCapture_register(MAYBE_UNUSED VMContext* ctx) {}
#endif
