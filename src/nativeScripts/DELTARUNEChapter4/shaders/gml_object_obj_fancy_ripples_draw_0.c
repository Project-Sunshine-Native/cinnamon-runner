#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "nativeScripts/DELTARUNEChapter5/shaders/ripple_native_common.h"

#define RIPPLES_WIDTH 640
#define RIPPLES_HEIGHT 480

static struct {
    int32_t surface, ripples, curves;
    int32_t life, lifemax, x, y, hsp, vsp, fric, curve, rad, radstart, radmax, thickness, col;
    int32_t shader;
    Chapter3Builtin animcurveEvaluate, arrayDelete;
} cache;

typedef struct {
    GMLReal x, y, rad, inner, fade;
} Ripple;

static Instance* rippleAt(GMLArray* list, int32_t index) {
    RValue entry = GMLArray_get(list, index);
    return entry.type == RVALUE_STRUCT ? entry.structInst : nullptr;
}

static void slowDown(VMContext* ctx, Instance* ripple, int32_t varId) {
    GMLReal speed = Chapter3_getReal(ripple, varId);
    if (Chapter3_compare(ctx, speed, 0) <= 0) return;
    speed -= Chapter3_getReal(ripple, cache.fric);
    Chapter5_setReal(ripple, varId, Chapter3_compare(ctx, speed, 0) < 0 ? 0 : speed);
}

static void updateRipple(VMContext* ctx, Instance* ripple, GMLArray* curves) {
    GMLReal life = Chapter3_getReal(ripple, cache.life) - 1;
    if (life < 0) life = 0;
    Chapter5_setReal(ripple, cache.life, life);
    Chapter5_setReal(ripple, cache.x, Chapter3_getReal(ripple, cache.x) + Chapter3_getReal(ripple, cache.hsp));
    Chapter5_setReal(ripple, cache.y, Chapter3_getReal(ripple, cache.y) + Chapter3_getReal(ripple, cache.vsp));
    slowDown(ctx, ripple, cache.hsp);
    slowDown(ctx, ripple, cache.vsp);
    RValue args[] = {
        GMLArray_get(curves, RValue_toInt32(Instance_getSelfVar(ripple, cache.curve))),
        RValue_makeReal(1 - (life / Chapter3_getReal(ripple, cache.lifemax))),
    };
    GMLReal percent = Chapter3_callReal(ctx, &cache.animcurveEvaluate, args, 2);
    Chapter5_setReal(ripple, cache.rad,
        Chapter5_lerp(Chapter3_getReal(ripple, cache.radstart), Chapter3_getReal(ripple, cache.radmax), percent));
}

static bool visibleRipple(VMContext* ctx, Instance* ripple, GMLReal cx, GMLReal cy, Ripple* out) {
    out->rad = Chapter3_getReal(ripple, cache.rad);
    if (Chapter3_compare(ctx, out->rad, 0) <= 0) return false;
    GMLReal radmax = Chapter3_getReal(ripple, cache.radmax);
    GMLReal fadeStart = radmax / 3;
    out->fade = 1 - ((out->rad - fadeStart) / (radmax - fadeStart));
    if (!(out->fade > 0)) return false;
    if (out->fade > 1) out->fade = 1;
    out->x = Chapter3_getReal(ripple, cache.x) - cx;
    out->y = Chapter3_getReal(ripple, cache.y) - cy;
    out->inner = out->rad - Chapter3_getReal(ripple, cache.thickness);

    GMLReal nearX = out->x - Chapter5_clamp(out->x, 0, RIPPLES_WIDTH);
    GMLReal nearY = out->y - Chapter5_clamp(out->y, 0, RIPPLES_HEIGHT);
    if (nearX * nearX + nearY * nearY >= out->rad * out->rad) return false;
    GMLReal farX = out->x > RIPPLES_WIDTH / 2 ? out->x : RIPPLES_WIDTH - out->x;
    GMLReal farY = out->y > RIPPLES_HEIGHT / 2 ? out->y : RIPPLES_HEIGHT - out->y;
    return out->inner <= 0 || farX * farX + farY * farY > out->inner * out->inner;
}

static void drawRipple(Renderer* renderer, const Ripple* ripple, uint32_t color) {
    GMLReal rim = (ripple->rad - ripple->inner) / 3;
    int32_t segments = ripple->rad > 160 ? 96 : ripple->rad > 40 ? 48 : 24;
    const GMLReal alphas[3] = { R(0.6), R(0.8), 1 };
    for (int32_t i = 0; i < 3; i++) {
        GMLReal outer = i == 2 ? ripple->rad : ripple->inner + rim * (i + 1);
        NativeRipple_drawBand(renderer, ripple->x, ripple->y, ripple->inner + rim * i, outer, 1, color,
            (float)(alphas[i] * ripple->fade), segments);
    }
}

static bool fancyRipplesDraw(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    Runner* runner = ctx->runner;
    Renderer* renderer = runner->renderer;
    if (self == nullptr || renderer == nullptr || renderer->vtable->drawTriangle == nullptr) return false;
    if (renderer->vtable->shaderIsCompiled != nullptr &&
        renderer->vtable->shaderIsCompiled(renderer, cache.shader)) return false;
    RValue ripples = Instance_getSelfVar(self, cache.ripples);
    RValue curves = Instance_getSelfVar(self, cache.curves);
    if (ripples.type != RVALUE_ARRAY || curves.type != RVALUE_ARRAY) return false;
    *outResult = RValue_makeUndefined();
    if (!self->visible) return true;

    GMLReal cx = Chapter3_cameraX(runner);
    GMLReal cy = Chapter3_cameraY(runner);
    int32_t count = GMLArray_length1D(ripples.array);
    int32_t deleteCount = 0;
    bool anyVisible = false;
    Ripple state;
    for (int32_t i = 0; count > i; i++) {
        Instance* ripple = rippleAt(ripples.array, i);
        if (ripple == nullptr) continue;
        updateRipple(ctx, ripple, curves.array);
        if (Chapter3_compare(ctx, Chapter3_getReal(ripple, cache.rad), 0) <= 0) continue;
        renderer->drawColor = RValue_toColour(Instance_getSelfVar(ripple, cache.col));
        if (Chapter3_compare(ctx, Chapter3_getReal(ripple, cache.life), 0) == 0) deleteCount++;
        if (visibleRipple(ctx, ripple, cx, cy, &state)) anyVisible = true;
    }

    if (anyVisible) {
        int32_t surface = (int32_t)Chapter3_getReal(self, cache.surface);
        if (!Renderer_surfaceExists(renderer, surface)) {
            surface = Renderer_createSurface(renderer, RIPPLES_WIDTH, RIPPLES_HEIGHT);
            Chapter5_setReal(self, cache.surface, surface);
        }
        Runner_surfaceSetTarget(runner, surface);
        renderer->vtable->clearScreen(renderer, 0, 0);
        for (int32_t i = 0; count > i; i++) {
            Instance* ripple = rippleAt(ripples.array, i);
            if (ripple == nullptr || !visibleRipple(ctx, ripple, cx, cy, &state)) continue;
            drawRipple(renderer, &state, RValue_toColour(Instance_getSelfVar(ripple, cache.col)));
        }
        Runner_surfaceResetTarget(runner);
        renderer->vtable->drawSurface(renderer, surface, 0, 0, -1, -1, (float)cx, (float)cy,
            self->imageXscale, self->imageYscale, (float)self->imageAngle, self->imageBlend, self->imageAlpha);
    }

    for (int32_t i = 0; deleteCount > i; i++) {
        RValue args[] = { Instance_getSelfVar(self, cache.ripples), RValue_makeInt32(0), RValue_makeInt32(1) };
        Chapter3_callVoid(ctx, &cache.arrayDelete, args, 3);
    }
    return true;
}

void NativeChapter4FancyRipples_register(VMContext* ctx) {
    if (!Chapter3_bindBuiltin(ctx, &cache.animcurveEvaluate, "animcurve_channel_evaluate") ||
        !Chapter3_bindBuiltin(ctx, &cache.arrayDelete, "array_delete")) return;
    cache.shader = -1;
    for (uint32_t i = 0; i < ctx->dataWin->shdr.count; i++) {
        const Shader* shader = &ctx->dataWin->shdr.shaders[i];
        if (shader->present && shader->name != nullptr && strcmp(shader->name, "shd_ripple") == 0) {
            cache.shader = (int32_t)i;
            break;
        }
    }
    if (cache.shader < 0) return;

#define SELF_VAR(field, name) cache.field = NativeScript_getSelfVarID(ctx, name);
    SELF_VAR(surface, "surf_ripples") SELF_VAR(ripples, "ripples") SELF_VAR(curves, "curves")
    SELF_VAR(life, "life") SELF_VAR(lifemax, "lifemax") SELF_VAR(x, "x") SELF_VAR(y, "y") SELF_VAR(hsp, "hsp")
    SELF_VAR(vsp, "vsp") SELF_VAR(fric, "fric") SELF_VAR(curve, "curve") SELF_VAR(rad, "rad")
    SELF_VAR(radstart, "radstart") SELF_VAR(radmax, "radmax") SELF_VAR(thickness, "thickness") SELF_VAR(col, "col")
#undef SELF_VAR

    VM_registerNativeScript(ctx, "gml_Object_obj_fancy_ripples_Draw_0", fancyRipplesDraw);
    VM_registerNativeScript(ctx, "gml_Object_obj_fancy_ripples_alt_Draw_0", fancyRipplesDraw);
}
