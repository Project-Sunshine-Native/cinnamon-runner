#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "chapter3_native_common.h"
#include "chapter3_ossafe.h"

static struct {
    int32_t rhythmgame, sprOverlay;
    int32_t lightColor, redGlow, con, floorY, siner, range, pointA, pointB;
    Chapter3Builtin lengthdirX, lengthdirY, gpuSetBlendmode, gpuSetBlendenable, gpuSetColorwriteenable, gpuSetBlendmodeExt;
    Chapter3Builtin gpuSetAlphatestenable, gpuSetAlphatestref, drawSetAlpha, drawSetColor, drawSprite, drawEllipse;
} cache;

static GMLReal spotLengthdir(VMContext* ctx, const Chapter3Builtin* builtin, GMLReal length, GMLReal dir) {
    RValue args[] = { RValue_makeReal(length), RValue_makeReal(dir) };
    return Chapter3_callReal(ctx, builtin, args, 2);
}

static GMLReal spotSign(GMLReal value) {
    return value > 0 ? 1 : (value < 0 ? -1 : 0);
}

static GMLReal spotIntercept(VMContext* ctx, GMLReal x, GMLReal y, GMLReal length, GMLReal dir, GMLReal floorY) {
    GMLReal ylength = spotLengthdir(ctx, &cache.lengthdirY, length, dir);
    GMLReal xlength = spotLengthdir(ctx, &cache.lengthdirX, length, dir);
    GMLReal dist = floorY - y;
    if (Chapter3_compare(ctx, spotSign(ylength), spotSign(dist)) != 0 || Chapter3_compare(ctx, GMLReal_fabs(ylength), GMLReal_fabs(dist)) < 0)
        return x + xlength;
    return x + (xlength * (dist / ylength));
}

static void spotReal1(VMContext* ctx, const Chapter3Builtin* builtin, GMLReal value) {
    RValue args[] = { RValue_makeReal(value) };
    Chapter3_callVoid(ctx, builtin, args, 1);
}

static void spotBool1(VMContext* ctx, const Chapter3Builtin* builtin, bool value) {
    RValue args[] = { RValue_makeBool(value) };
    Chapter3_callVoid(ctx, builtin, args, 1);
}

static void spotColorWrite(VMContext* ctx, bool rgb) {
    RValue args[] = { RValue_makeBool(rgb), RValue_makeBool(rgb), RValue_makeBool(rgb), RValue_makeBool(true) };
    Chapter3_callVoid(ctx, &cache.gpuSetColorwriteenable, args, 4);
}

static bool spotlightSoloDraw(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    if (self == nullptr) return false;
    Runner* runner = ctx->runner;
    Instance* rg = Chapter3_resolveInstance(runner, RValue_makeReal(cache.rhythmgame));
    if (rg == nullptr) return false;
    Instance_setSelfVar(self, cache.lightColor, RValue_makeReal(15245445));
    GMLReal redGlow = Chapter3_getReal(rg, cache.redGlow);
    if (Chapter3_compare(ctx, redGlow, 0) > 0) {
        int32_t from = (int32_t)RValue_toColour(RValue_makeReal(15245445));
        int32_t to = (int32_t)RValue_toColour(RValue_makeReal(8815103));
        Instance_setSelfVar(self, cache.lightColor, RValue_makeReal((GMLReal)Color_lerp(from, to, (float)redGlow)));
    }
    if (Chapter3_compare(ctx, Chapter3_getReal(self, cache.con), 0) > 0) {
        spotReal1(ctx, &cache.gpuSetBlendmode, 1);
        GMLReal x = Chapter3_getBuiltin(ctx, self, BUILTIN_VAR_X, "x");
        GMLReal y = Chapter3_getBuiltin(ctx, self, BUILTIN_VAR_Y, "y");
        GMLReal direction = Chapter3_getBuiltin(ctx, self, BUILTIN_VAR_DIRECTION, "direction");
        GMLReal pointX = x + spotLengthdir(ctx, &cache.lengthdirX, 20, direction - 180);
        GMLReal pointY = y + spotLengthdir(ctx, &cache.lengthdirY, 20, direction - 180);
        GMLReal floorY = Chapter3_getBuiltin(ctx, rg, BUILTIN_VAR_Y, "y") + 370 +
            (GMLReal_cos(Chapter3_getReal(self, cache.siner) / 20) * (Chapter3_getReal(self, cache.range) / 2));
        Instance_setSelfVar(self, cache.floorY, RValue_makeReal(floorY));
        Instance_setSelfVar(self, cache.pointA, RValue_makeReal(spotIntercept(ctx, pointX, pointY, 900, direction - 17, floorY)));
        Instance_setSelfVar(self, cache.pointB, RValue_makeReal(spotIntercept(ctx, pointX, pointY, 900, direction + 17, floorY)));
        spotReal1(ctx, &cache.gpuSetBlendmode, 0);
        spotBool1(ctx, &cache.gpuSetBlendenable, false);
        spotColorWrite(ctx, false);
        spotReal1(ctx, &cache.drawSetAlpha, 0);
        GMLReal cx = Chapter3_cameraX(runner);
        GMLReal cy = Chapter3_cameraY(runner);
        Chapter3_ossafeFillRectangle(ctx, cx, cy, Chapter3_cameraX(runner) + 640, Chapter3_cameraY(runner) + 480, RValue_makeBool(false));
        spotReal1(ctx, &cache.drawSetAlpha, 1);
        RValue overlay[] = { RValue_makeReal(cache.sprOverlay), RValue_makeReal(1),
            RValue_makeReal(Chapter3_getBuiltin(ctx, rg, BUILTIN_VAR_X, "x")), RValue_makeReal(Chapter3_getBuiltin(ctx, rg, BUILTIN_VAR_Y, "y") + 100) };
        Chapter3_callVoid(ctx, &cache.drawSprite, overlay, 4);
        spotReal1(ctx, &cache.drawSetAlpha, 1);
        spotBool1(ctx, &cache.gpuSetBlendenable, true);
        spotColorWrite(ctx, true);
        RValue ext[] = { RValue_makeReal(7), RValue_makeReal(8) };
        Chapter3_callVoid(ctx, &cache.gpuSetBlendmodeExt, ext, 2);
        spotBool1(ctx, &cache.gpuSetAlphatestenable, true);
        spotReal1(ctx, &cache.gpuSetAlphatestref, 1);
        RValue color = Instance_getSelfVar(self, cache.lightColor);
        Chapter3_callVoid(ctx, &cache.drawSetColor, &color, 1);
        RValue ellipse[] = { RValue_makeReal(x), RValue_makeReal(floorY - 20), RValue_makeReal(x + 180), RValue_makeReal(floorY + 10), RValue_makeBool(false) };
        Chapter3_callVoid(ctx, &cache.drawEllipse, ellipse, 5);
    }
    spotBool1(ctx, &cache.gpuSetAlphatestenable, false);
    spotReal1(ctx, &cache.gpuSetBlendmode, 0);
    *outResult = RValue_makeUndefined();
    return true;
}

void NativeChapter3SpotlightSoloDraw_register(VMContext* ctx) {
    cache.rhythmgame = Chapter3_findObject(ctx, "obj_rhythmgame");
    cache.sprOverlay = Chapter3_findSprite(ctx, "spr_rhythmgame_bg_overlay");
    if (cache.rhythmgame < 0 || cache.sprOverlay < 0) return;
    if (!NativeChapter3Ossafe_bind(ctx) ||
        !Chapter3_bindBuiltin(ctx, &cache.lengthdirX, "lengthdir_x") ||
        !Chapter3_bindBuiltin(ctx, &cache.lengthdirY, "lengthdir_y") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetBlendmode, "gpu_set_blendmode") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetBlendenable, "gpu_set_blendenable") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetColorwriteenable, "gpu_set_colorwriteenable") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetBlendmodeExt, "gpu_set_blendmode_ext") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetAlphatestenable, "gpu_set_alphatestenable") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetAlphatestref, "gpu_set_alphatestref") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawSetAlpha, "draw_set_alpha") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawSetColor, "draw_set_color") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawSprite, "draw_sprite") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawEllipse, "draw_ellipse")) return;
    if (!VM_registerNativeScript(ctx, "gml_Object_obj_rhythmgame_spotlight_solo_Draw_0", spotlightSoloDraw)) return;
    cache.lightColor = NativeScript_getSelfVarID(ctx, "light_color");
    cache.redGlow = NativeScript_getSelfVarID(ctx, "red_glow");
    cache.con = NativeScript_getSelfVarID(ctx, "con");
    cache.floorY = NativeScript_getSelfVarID(ctx, "floorY");
    cache.siner = NativeScript_getSelfVarID(ctx, "siner");
    cache.range = NativeScript_getSelfVarID(ctx, "range");
    cache.pointA = NativeScript_getSelfVarID(ctx, "pointA");
    cache.pointB = NativeScript_getSelfVarID(ctx, "pointB");
}
