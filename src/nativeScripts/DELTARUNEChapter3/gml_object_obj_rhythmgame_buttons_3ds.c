#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "chapter3_native_common.h"

#ifdef PLATFORM_3DS
#include "3ds/3ds_platform_config.h"
#include "gml_array.h"

extern bool (*NativeChapter5Time_inputOverride)(VMContext* ctx, bool* down, uint32_t* mask);

enum {
    RHYTHM_INPUT_RIGHT = 1,
    RHYTHM_INPUT_LEFT = 3,
    RHYTHM_INPUT_BUTTON1 = 4,
    RHYTHM_INPUT_BUTTON2 = 5,
    RHYTHM_INPUT_BUTTON1_ALT = 7,
    RHYTHM_INPUT_BUTTON2_ALT = 8,
    RHYTHM_GP_FACE1 = 32769,
    RHYTHM_GP_SHOULDERL = 32773,
    RHYTHM_GP_SHOULDERR = 32774,
    RHYTHM_GP_SHOULDERLB = 32775,
    RHYTHM_GP_SHOULDERRB = 32776,
    RHYTHM_GP_PADU = 32781,
};

static struct {
    int32_t rhythmgame;
    int32_t songInitialized, songDone, loseCon, buttonSwap, noteHitTimer, chartEase, bottomy;
    Chapter3Builtin drawSpriteExt;
    NativeCallBinding getButtonSprite;
} cache;

static bool rhythmInputOverride(VMContext* ctx, bool* down, uint32_t* mask) {
    Instance* rg = Chapter3_resolveInstance(ctx->runner, RValue_makeReal(cache.rhythmgame));
    if (rg == nullptr) return false;
    if (!RValue_toBool(Instance_getSelfVar(rg, cache.songInitialized)) || RValue_toBool(Instance_getSelfVar(rg, cache.songDone)) ||
        Chapter3_compare(ctx, RValue_toReal(Instance_getSelfVar(rg, cache.loseCon)), 0) != 0) return false;
    u32 held = hidKeysHeld();
    bool isNew = n3ds_isNew3DSMode();
    bool swap = RValue_toBool(Instance_getSelfVar(rg, cache.buttonSwap));
    int32_t leftButton = swap ? RHYTHM_INPUT_BUTTON2 : RHYTHM_INPUT_BUTTON1;
    int32_t rightButton = swap ? RHYTHM_INPUT_BUTTON1 : RHYTHM_INPUT_BUTTON2;
    down[RHYTHM_INPUT_LEFT] = (held & KEY_L) != 0;
    down[leftButton] = (held & (isNew ? KEY_ZL : KEY_DUP)) != 0;
    down[rightButton] = (held & (isNew ? KEY_ZR : KEY_A)) != 0;
    down[RHYTHM_INPUT_RIGHT] = (held & KEY_R) != 0;
    down[RHYTHM_INPUT_BUTTON1_ALT] = false;
    down[RHYTHM_INPUT_BUTTON2_ALT] = false;
    *mask = (1u << RHYTHM_INPUT_LEFT) | (1u << RHYTHM_INPUT_RIGHT) | (1u << RHYTHM_INPUT_BUTTON1) | (1u << RHYTHM_INPUT_BUTTON2) |
        (1u << RHYTHM_INPUT_BUTTON1_ALT) | (1u << RHYTHM_INPUT_BUTTON2_ALT);
    return true;
}

static void rhythmButton(VMContext* ctx, GMLReal button, GMLReal x, GMLReal y, RValue color, RValue alpha) {
    RValue args[] = { RValue_makeReal(button), RValue_makeBool(false) };
    RValue sprite = NativeScript_call(ctx, &cache.getButtonSprite, "gml_Script_scr_getbuttonsprite", args, 2);
    RValue draw[] = { sprite, RValue_makeReal(0), RValue_makeReal(x), RValue_makeReal(y), RValue_makeReal(2), RValue_makeReal(2),
        RValue_makeReal(0), color, alpha };
    Chapter3_callVoid(ctx, &cache.drawSpriteExt, draw, 9);
    RValue_free(&sprite);
}

static bool drawRhythmButtons(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    if (self == nullptr) return false;
    RValue timers = Instance_getSelfVar(self, cache.noteHitTimer);
    if (timers.type != RVALUE_ARRAY || timers.array == nullptr || GMLArray_length1D(timers.array) < 2) return false;
    GMLReal center = RValue_toReal(NativeScript_getArgument(ctx, 0));
    RValue color = NativeScript_getArgument(ctx, 1);
    RValue alpha = NativeScript_getArgument(ctx, 2);
    GMLReal ease = Chapter3_getReal(self, cache.chartEase);
    GMLReal bottomy = Chapter3_getReal(self, cache.bottomy);
    bool isNew = n3ds_isNew3DSMode();
    GMLReal leftPlayed = Chapter3_compare(ctx, RValue_toReal(GMLArray_get(timers.array, 0)), 0) > 0 ? 1 : 0;
    GMLReal rightPlayed = Chapter3_compare(ctx, RValue_toReal(GMLArray_get(timers.array, 1)), 0) > 0 ? 1 : 0;
    GMLReal leftX = (center - 104) + (ease * 34);
    GMLReal rightX = (center + 81) - (ease * 34);
    GMLReal leftY = (bottomy - 8) + (leftPlayed * 2);
    GMLReal rightY = (bottomy - 8) + (rightPlayed * 2);
    rhythmButton(ctx, RHYTHM_GP_SHOULDERL, leftX - 34, leftY, color, alpha);
    rhythmButton(ctx, isNew ? RHYTHM_GP_SHOULDERLB : RHYTHM_GP_PADU, leftX, leftY, color, alpha);
    rhythmButton(ctx, isNew ? RHYTHM_GP_SHOULDERRB : RHYTHM_GP_FACE1, rightX, rightY, color, alpha);
    rhythmButton(ctx, RHYTHM_GP_SHOULDERR, rightX + 34, rightY, color, alpha);
    *outResult = RValue_makeUndefined();
    return true;
}
#endif

void NativeChapter3RhythmButtons_register(VMContext* ctx) {
#ifdef PLATFORM_3DS
    cache.rhythmgame = Chapter3_findObject(ctx, "obj_rhythmgame");
    if (cache.rhythmgame < 0) return;
    if (!Chapter3_bindBuiltin(ctx, &cache.drawSpriteExt, "draw_sprite_ext")) return;
    cache.songInitialized = NativeScript_getSelfVarID(ctx, "song_initialized");
    cache.songDone = NativeScript_getSelfVarID(ctx, "song_done");
    cache.loseCon = NativeScript_getSelfVarID(ctx, "lose_con");
    cache.buttonSwap = NativeScript_getSelfVarID(ctx, "button_swap");
    cache.noteHitTimer = NativeScript_getSelfVarID(ctx, "note_hit_timer");
    cache.chartEase = NativeScript_getSelfVarID(ctx, "chart_ease");
    cache.bottomy = NativeScript_getSelfVarID(ctx, "bottomy");
    NativeChapter5Time_inputOverride = rhythmInputOverride;
    VM_registerNativeScript(ctx, "gml_Script_anon_gml_Object_obj_rhythmgame_Create_0_12431_gml_Object_obj_rhythmgame_Create_0",
        drawRhythmButtons);
#else
    (void)ctx;
#endif
}
