#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "nativeScripts/DELTARUNEChapter5/chapter5_native_common.h"

#include "renderer.h"

#define SCROLLER_WIDTH 640
#define SCROLLER_HEIGHT 480
#define SCROLLER_PADDING 4.0f
#define SCROLLER_MASK_CAPACITY 128

static struct {
    int32_t surface, tileObject, baseTexture, scrollTexture;
    int32_t fadeTime, fadeFrom, fadeTo;
    int32_t scrollSpeed, tick, introMode;
    int32_t depthSprite, noiseSprite;
} cache;

typedef struct {
    float left, top, right, bottom;
} ScrollerRegion;

typedef struct {
    Instance* masks[SCROLLER_MASK_CAPACITY];
    int32_t count;
    ScrollerRegion region;
} ScrollerMasks;

static bool collectMasks(VMContext* ctx, Instance* self, ScrollerMasks* out) {
    RValue target = Instance_getSelfVar(self, cache.tileObject);
    if (target.type == RVALUE_UNDEFINED || target.type == RVALUE_STRING || target.type == RVALUE_ARRAY) return false;
    int32_t id = RValue_toInt32(target);
    if (id < 0) return false;
    if ((uint32_t)id < ctx->dataWin->objt.count) {
        out->count = Chapter5_withCollect(ctx, id, out->masks, SCROLLER_MASK_CAPACITY);
        return out->count >= 0;
    }
    Instance* inst = hmget(ctx->runner->instancesById, id);
    out->count = 0;
    if (inst != nullptr && inst->active) out->masks[out->count++] = inst;
    return true;
}

static bool cullMasks(VMContext* ctx, ScrollerMasks* masks, GMLReal cx, GMLReal cy, float spread) {
    DataWin* dataWin = ctx->dataWin;
    ScrollerRegion region = { SCROLLER_WIDTH, SCROLLER_HEIGHT, 0, 0 };
    float margin = spread + SCROLLER_PADDING;
    int32_t kept = 0;
    for (int32_t i = 0; masks->count > i; i++) {
        Instance* inst = masks->masks[i];
        if (0 > inst->spriteIndex || dataWin->sprt.count <= (uint32_t)inst->spriteIndex) continue;
        ScrollerRegion bounds = { 0, 0, SCROLLER_WIDTH, SCROLLER_HEIGHT };
        if (inst->imageAngle == 0) {
            const Sprite* sprite = &dataWin->sprt.sprites[inst->spriteIndex];
            float x = (float)((GMLReal)inst->x - cx);
            float y = (float)((GMLReal)inst->y - cy);
            float x1 = x - (float)sprite->originX * inst->imageXscale;
            float y1 = y - (float)sprite->originY * inst->imageYscale;
            float x2 = x1 + (float)sprite->width * inst->imageXscale;
            float y2 = y1 + (float)sprite->height * inst->imageYscale;
            bounds.left = fmaxf(fminf(x1, x2) - margin, 0);
            bounds.top = fmaxf(fminf(y1, y2) - margin, 0);
            bounds.right = fminf(fmaxf(x1, x2) + margin, SCROLLER_WIDTH);
            bounds.bottom = fminf(fmaxf(y1, y2) + margin, SCROLLER_HEIGHT);
            if (bounds.left >= bounds.right || bounds.top >= bounds.bottom) continue;
        }
        region.left = fminf(region.left, bounds.left);
        region.top = fminf(region.top, bounds.top);
        region.right = fmaxf(region.right, bounds.right);
        region.bottom = fmaxf(region.bottom, bounds.bottom);
        masks->masks[kept++] = inst;
    }
    masks->count = kept;
    masks->region = region;
    return kept > 0;
}

static void drawTiled(Runner* runner, const ScrollerRegion* region, int32_t spriteIndex, int32_t subimg,
    float x, float y, float scale, uint32_t color, float alpha) {
    Renderer* renderer = runner->renderer;
    DataWin* dataWin = renderer->dataWin;
    int32_t tpagIndex = Renderer_resolveTPAGIndex(dataWin, spriteIndex, subimg);
    if (0 > tpagIndex) return;
    const TexturePageItem* tpag = &dataWin->tpag.items[tpagIndex];
    const Sprite* sprite = &dataWin->sprt.sprites[spriteIndex];
    float originX = (float)sprite->originX;
    float originY = (float)sprite->originY;
    float stepX = (float)tpag->boundingWidth * scale;
    float stepY = (float)tpag->boundingHeight * scale;
    if (stepX <= 0 || stepY <= 0) return;
    float startX = fmodf(x - originX * scale, stepX);
    float startY = fmodf(y - originY * scale, stepY);
    if (startX > 0) startX -= stepX;
    if (startY > 0) startY -= stepY;
    float endX = fminf(region->right, (float)runner->currentRoom->width);
    float endY = fminf(region->bottom, (float)runner->currentRoom->height);
    int32_t firstX = (int32_t)((region->left - startX) / stepX);
    int32_t firstY = (int32_t)((region->top - startY) / stepY);
    for (int32_t iy = firstY;; iy++) {
        float py = startY + (float)iy * stepY;
        if (py >= endY) break;
        for (int32_t ix = firstX;; ix++) {
            float px = startX + (float)ix * stepX;
            if (px >= endX) break;
            renderer->vtable->drawSprite(renderer, tpagIndex, px + originX * scale, py + originY * scale,
                originX, originY, scale, scale, 0, color, alpha);
        }
    }
}

static GMLReal currentTime(VMContext* ctx, Instance* self) {
    return Chapter3_getBuiltin(ctx, self, BUILTIN_VAR_CURRENT_TIME, "current_time");
}

static GMLReal wave(GMLReal from, GMLReal to, GMLReal duration, GMLReal time) {
    GMLReal half = (to - from) * R(0.5);
    return from + half + (GMLReal_sin(((time * R(0.001)) / duration) * (R(2) * R(M_PI))) * half);
}

static int32_t beginSurface(Runner* runner, Instance* self, uint32_t clearColor) {
    Renderer* renderer = runner->renderer;
    int32_t surface = (int32_t)Chapter3_getReal(self, cache.surface);
    if (!Renderer_surfaceExists(renderer, surface)) {
        surface = Renderer_createSurface(renderer, SCROLLER_WIDTH, SCROLLER_HEIGHT);
        Chapter3_setReal(self, cache.surface, surface);
    }
    Runner_surfaceSetTarget(runner, surface);
    renderer->vtable->clearScreen(renderer, clearColor, 0);
    renderer->vtable->gpuSetColorWriteEnable(renderer, true, true, true, false);
    return surface;
}

static void drawMask(Renderer* renderer, const Instance* inst, GMLReal x, GMLReal y, GMLReal alpha) {
    Renderer_drawSpriteExt(renderer, inst->spriteIndex, (int32_t)inst->imageIndex, (float)x, (float)y,
        inst->imageXscale, inst->imageYscale, (float)inst->imageAngle, inst->imageBlend, (float)alpha);
}

static void resetState(Renderer* renderer) {
    renderer->vtable->gpuSetBlendMode(renderer, bm_normal);
    renderer->vtable->gpuSetColorWriteEnable(renderer, true, true, true, true);
    renderer->drawAlpha = 1;
}

static void endSurface(Runner* runner, int32_t surface, GMLReal cx, GMLReal cy, float alpha) {
    Renderer* renderer = runner->renderer;
    renderer->vtable->gpuSetColorWriteEnable(renderer, true, true, true, true);
    Runner_surfaceResetTarget(runner);
    renderer->vtable->drawSurface(renderer, surface, 0, 0, -1, -1, (float)cx, (float)cy, 1, 1, 0, 0xFFFFFFFF, alpha);
    renderer->drawAlpha = 1;
}

static bool drawScroller(VMContext* ctx, RValue* outResult, bool scrollHorizontally) {
    Instance* self = ctx->currentCallFrame->self;
    Runner* runner = ctx->runner;
    Renderer* renderer = runner->renderer;
    if (self == nullptr || renderer == nullptr) return false;
    ScrollerMasks masks;
    if (!collectMasks(ctx, self, &masks)) return false;
    *outResult = RValue_makeUndefined();

    GMLReal cx = Chapter3_cameraX(runner);
    GMLReal cy = Chapter3_cameraY(runner);
    if (!cullMasks(ctx, &masks, cx, cy, 0)) {
        resetState(renderer);
        return true;
    }

    int32_t baseTexture = RValue_toInt32(Instance_getSelfVar(self, cache.baseTexture));
    int32_t scrollTexture = RValue_toInt32(Instance_getSelfVar(self, cache.scrollTexture));
    GMLReal time = currentTime(ctx, self);
    float fade = (float)wave(Chapter3_getReal(self, cache.fadeFrom), Chapter3_getReal(self, cache.fadeTo),
        Chapter3_getReal(self, cache.fadeTime), time);
    GMLReal offset = time * R(0.05);
    GMLReal scrollX = scrollHorizontally ? -cx - offset : -cx;
    GMLReal scrollY = -cy - offset;

    int32_t surface = beginSurface(runner, self, 0);
    drawTiled(runner, &masks.region, baseTexture, 0, 0, 0, 1, 0xFFFFFF, renderer->drawAlpha);
    drawTiled(runner, &masks.region, baseTexture, 1, 0, 0, 1, 0xFFFFFF, fade);
    drawTiled(runner, &masks.region, scrollTexture, 0, (float)scrollX, (float)scrollY, 1, 0xFFFFFF, fade);
    renderer->vtable->gpuSetBlendMode(renderer, bm_normal);
    renderer->vtable->gpuSetColorWriteEnable(renderer, false, false, false, true);
    for (int32_t i = 0; masks.count > i; i++) {
        const Instance* inst = masks.masks[i];
        drawMask(renderer, inst, (GMLReal)inst->x - cx, (GMLReal)inst->y - cy, inst->imageAlpha);
    }
    endSurface(runner, surface, cx, cy, 1);
    return true;
}

static bool texturescrollerDraw(VMContext* ctx, RValue* outResult) {
    return drawScroller(ctx, outResult, true);
}

static bool texturescrollerDarkDraw(VMContext* ctx, RValue* outResult) {
    return drawScroller(ctx, outResult, false);
}

static bool texturescrollerProphecyDraw(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    Runner* runner = ctx->runner;
    Renderer* renderer = runner->renderer;
    if (self == nullptr || renderer == nullptr) return false;
    ScrollerMasks masks;
    if (!collectMasks(ctx, self, &masks)) return false;
    *outResult = RValue_makeUndefined();

    GMLReal cx = Chapter3_cameraX(runner);
    GMLReal cy = Chapter3_cameraY(runner);
    GMLReal scrollSpeed = Chapter3_getReal(self, cache.scrollSpeed);
    GMLReal tick = Chapter3_getReal(self, cache.tick) + ((R(1) / R(15)) * scrollSpeed);
    Chapter3_setReal(self, cache.tick, tick);
    bool introMode = RValue_toBool(Instance_getSelfVar(self, cache.introMode));
    GMLReal ghost = introMode ? GMLReal_sin((tick / 15) * (R(2) * R(M_PI))) * scrollSpeed * 6 : 0;
    if (self->imageAlpha <= 0 || !cullMasks(ctx, &masks, cx, cy, fabsf((float)ghost))) {
        resetState(renderer);
        return true;
    }

    float scrollX = (float)(-((cx * 2) + (tick * 15)) * R(0.5));
    float scrollY = (float)(-((cy * 2) + (tick * 15)) * R(0.5));
    uint32_t color = 0xFFD042;
    int32_t surface = beginSurface(runner, self, 0xFFFFFF);
    drawTiled(runner, &masks.region, cache.depthSprite, 0, scrollX, scrollY, 2, color, 1);
    renderer->vtable->gpuSetBlendMode(renderer, bm_add);
    drawTiled(runner, &masks.region, cache.noiseSprite, 0, scrollX, scrollY, 2, color,
        (float)wave(0, R(0.4), 4, currentTime(ctx, self)));
    renderer->vtable->gpuSetBlendMode(renderer, bm_normal);
    renderer->vtable->gpuSetColorWriteEnable(renderer, false, false, false, true);
    for (int32_t i = 0; masks.count > i; i++) {
        const Instance* inst = masks.masks[i];
        GMLReal x = (GMLReal)inst->x - cx;
        GMLReal y = (GMLReal)inst->y - cy;
        if (introMode) {
            GMLReal alpha = (GMLReal)inst->imageAlpha * R(0.4);
            drawMask(renderer, inst, x - ghost, y - ghost, alpha);
            drawMask(renderer, inst, x + ghost, y + ghost, alpha);
        }
        drawMask(renderer, inst, x, y, inst->imageAlpha);
    }
    endSurface(runner, surface, cx, cy, self->imageAlpha);
    return true;
}

void NativeChapter4Texturescroller_register(VMContext* ctx) {
#define SELF_VAR(field, name) cache.field = NativeScript_getSelfVarID(ctx, name);
    SELF_VAR(surface, "surf_textured") SELF_VAR(tileObject, "tile_object")
    SELF_VAR(baseTexture, "base_texture") SELF_VAR(scrollTexture, "scroll_texture")
    SELF_VAR(fadeTime, "fade_time_seconds") SELF_VAR(fadeFrom, "fade_from") SELF_VAR(fadeTo, "fade_to")
    SELF_VAR(scrollSpeed, "scroll_speed") SELF_VAR(tick, "tick") SELF_VAR(introMode, "intro_mode")
#undef SELF_VAR

    VM_registerNativeScript(ctx, "gml_Object_obj_texturescroller_Draw_0", texturescrollerDraw);
    VM_registerNativeScript(ctx, "gml_Object_obj_texturescroller_library_Draw_0", texturescrollerDraw);
    VM_registerNativeScript(ctx, "gml_Object_obj_texturescroller_dark_Draw_0", texturescrollerDarkDraw);

    cache.depthSprite = Chapter3_findSprite(ctx, "IMAGE_DEPTH_EXTEND_MONO_SEAMLESS_BRIGHTER");
    cache.noiseSprite = Chapter3_findSprite(ctx, "spr_perlin_noise_looping");
    if (cache.depthSprite < 0 || cache.noiseSprite < 0) return;
    VM_registerNativeScript(ctx, "gml_Object_obj_texturescroller_prophecy_Draw_0", texturescrollerProphecyDraw);
}
