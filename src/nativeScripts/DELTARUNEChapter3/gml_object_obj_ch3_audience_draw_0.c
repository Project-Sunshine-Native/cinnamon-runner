#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "chapter3_native_common.h"

static struct {
    int32_t sprCrowd;
    int32_t audienceActive, audiencePause, siner, sinerSpeed, baseYPos, baseXScale, baseYScale, blendMode;
    Chapter3Builtin drawSpriteExt;
} cache;

static GMLReal audienceEven(GMLReal value) {
    return GMLReal_bankersRound(value / 2) * 2;
}

static void audienceSprite(VMContext* ctx, GMLReal sprite, GMLReal subimg, GMLReal x, GMLReal y,
    RValue xscale, RValue yscale, RValue blend) {
    RValue args[] = { RValue_makeReal(sprite), RValue_makeReal(subimg), RValue_makeReal(audienceEven(x)), RValue_makeReal(audienceEven(y)),
        xscale, yscale, RValue_makeReal(0), blend, RValue_makeReal(1) };
    Chapter3_callVoid(ctx, &cache.drawSpriteExt, args, 9);
}

static bool audienceDraw(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    if (self == nullptr) return false;
    if (!RValue_toBool(Instance_getSelfVar(self, cache.audienceActive))) {
        *outResult = RValue_makeUndefined();
        return true;
    }
    RValue sinerValue = Instance_getSelfVar(self, cache.siner);
    RValue speedValue = Instance_getSelfVar(self, cache.sinerSpeed);
    if (sinerValue.type != RVALUE_REAL || (speedValue.type != RVALUE_REAL && speedValue.type != RVALUE_INT32)) return false;
    if (!RValue_toBool(Instance_getSelfVar(self, cache.audiencePause)))
        Instance_setSelfVar(self, cache.siner, RValue_makeReal(sinerValue.real + RValue_toReal(speedValue)));

    GMLReal siner = Chapter3_getReal(self, cache.siner);
    GMLReal baseY = Chapter3_getReal(self, cache.baseYPos);
    RValue xscale = Instance_getSelfVar(self, cache.baseXScale);
    RValue yscale = Instance_getSelfVar(self, cache.baseYScale);
    RValue blend = Instance_getSelfVar(self, cache.blendMode);
    Runner* runner = ctx->runner;
    GMLReal tenth = (GMLReal)0.1;

    for (int32_t i = 0; i < 4; i++) {
        GMLReal x = Chapter3_cameraX(runner) + (i * 200) + (GMLReal_sin(siner) * 2);
        GMLReal y = baseY + ((GMLReal_sin(siner * 4) * 8) + (i * 2));
        audienceSprite(ctx, cache.sprCrowd, siner + (i + tenth), x, y, xscale, yscale, blend);
    }
    for (int32_t i = 0; i < 3; i++) {
        GMLReal x = Chapter3_cameraX(runner) + 120 + (i * 200) + (GMLReal_sin(siner) * 4);
        GMLReal y = baseY + 20 + ((GMLReal_sin(siner * 2) * 6) + (i * 2));
        audienceSprite(ctx, cache.sprCrowd, siner + (i + tenth), x, y, xscale, yscale, blend);
    }
    for (int32_t i = 0; i < 4; i++) {
        GMLReal sprite = (i % 2) == 1 ? 4281 : 4715;
        GMLReal x = Chapter3_cameraX(runner) + 50 + (i * 180) + (GMLReal_sin(siner) * 1);
        audienceSprite(ctx, sprite, siner + (i + tenth), x, baseY - 12, xscale, yscale, blend);
    }
    for (int32_t i = 0; i < 5; i++) {
        GMLReal sprite = (i % 2) == 1 ? 4715 : 4281;
        GMLReal x = Chapter3_cameraX(runner) + (i * 160) + (GMLReal_sin(siner) * 1);
        GMLReal y = baseY + ((GMLReal_sin(siner * 2) * 4) + (i * 2));
        audienceSprite(ctx, sprite, siner + (i + (GMLReal)0.4), x, y, xscale, yscale, blend);
    }
    *outResult = RValue_makeUndefined();
    return true;
}

void NativeChapter3AudienceDraw_register(VMContext* ctx) {
    cache.sprCrowd = Chapter3_findSprite(ctx, "spr_gameshow_crowd_a");
    if (cache.sprCrowd < 0) return;
    if (!Chapter3_bindBuiltin(ctx, &cache.drawSpriteExt, "draw_sprite_ext")) return;
    if (!VM_registerNativeScript(ctx, "gml_Object_obj_ch3_audience_Draw_0", audienceDraw)) return;
    cache.audienceActive = NativeScript_getSelfVarID(ctx, "audience_active");
    cache.audiencePause = NativeScript_getSelfVarID(ctx, "audience_pause");
    cache.siner = NativeScript_getSelfVarID(ctx, "siner");
    cache.sinerSpeed = NativeScript_getSelfVarID(ctx, "siner_speed");
    cache.baseYPos = NativeScript_getSelfVarID(ctx, "base_y_pos");
    cache.baseXScale = NativeScript_getSelfVarID(ctx, "base_x_scale");
    cache.baseYScale = NativeScript_getSelfVarID(ctx, "base_y_scale");
    cache.blendMode = NativeScript_getSelfVarID(ctx, "blend_mode");
}
