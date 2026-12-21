#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "nativeScripts/DELTARUNEChapter5/chapter5_native_common.h"

#include "renderer.h"

#define EQ(a, b) (Chapter3_compare(ctx, (a), (b)) == 0)
#define GT(a, b) (Chapter3_compare(ctx, (a), (b)) > 0)
#define GE(a, b) (Chapter3_compare(ctx, (a), (b)) >= 0)
#define LT(a, b) (Chapter3_compare(ctx, (a), (b)) < 0)
#define LE(a, b) (Chapter3_compare(ctx, (a), (b)) <= 0)

static struct {
    int32_t interact, objTower, objKris;
    int32_t init, enabled, dodraw, mode, bullet, bulletSpeed, startx, starty, startXscale;
    int32_t anglePosition, towerX, darkenAlpha, active;
    int32_t towerAngle, towerRadius, towerCircumference, colBlend, appearance, fallingcon, graboncon;
} cache;

static bool flagSet(Instance* inst, int32_t varId) {
    return RValue_toBool(Instance_getSelfVar(inst, varId));
}

static bool touchesKris(VMContext* ctx, Instance* self, int32_t mode, GMLReal angle, GMLReal y) {
    GMLReal range = mode == 0 ? 4 : 2;
    if (LE(angle, 90 - range) || GE(angle, 90 + range) || !flagSet(self, cache.bullet)) return false;
    if (!EQ(Chapter3_getReal(ctx->globalScopeInstance, cache.interact), 0)) return false;
    Instance* kris = Chapter5_firstInstance(ctx, cache.objKris);
    if (kris == nullptr) return false;
    if (mode == 0 && (!EQ(Chapter3_getReal(kris, cache.fallingcon), 0) || !EQ(Chapter3_getReal(kris, cache.graboncon), 0)))
        return false;
    return LT(GMLReal_fabs(y - kris->y), 20);
}

static GMLReal perspectiveScale(VMContext* ctx, GMLReal angle, GMLReal scale, GMLReal fallback) {
    if ((GT(angle, 350) && LE(angle, 360)) || GE(angle, 180)) return scale - R(0.2);
    if (GE(angle, 30) && LT(angle, 90)) return Chapter5_lerp(scale, scale + R(0.4), (angle - 30) / 60);
    if (GE(angle, 90) && LT(angle, 150)) return Chapter5_lerp(scale + R(0.4), scale, (angle - 90) / 60);
    if (GE(angle, 0) && LT(angle, 30)) return Chapter5_lerp(scale - R(0.2), scale, angle / 30);
    if (GE(angle, 150) && LT(angle, 180)) return Chapter5_lerp(scale, scale - R(0.2), (angle - 150) / 30);
    return fallback;
}

static bool bulletStep(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    if (self == nullptr) return false;
    if (!flagSet(self, cache.enabled)) {
        *outResult = RValue_makeUndefined();
        return true;
    }
    Instance* tower = Chapter5_firstInstance(ctx, cache.objTower);
    if (tower == nullptr || !flagSet(self, cache.init)) return false;

    GMLReal towerAngle = Chapter3_getReal(tower, cache.towerAngle);
    GMLReal circumference = Chapter3_getReal(tower, cache.towerCircumference);
    GMLReal colBlend = Chapter3_getReal(tower, cache.colBlend);
    GMLReal speed = Chapter3_getReal(self, cache.bulletSpeed);
    GMLReal modeValue = Chapter3_getReal(self, cache.mode);
    int32_t mode = (int32_t)modeValue;
    if ((GMLReal)mode != modeValue) return false;
    GMLReal viewAngle = Chapter3_getReal(self, cache.anglePosition) + towerAngle;
    while (GT(viewAngle, 360)) viewAngle -= 360;
    while (LT(viewAngle, 0)) viewAngle += 360;

    GMLReal x = self->x, y = self->y, ystart = self->ystart;
    if (mode == 0) {
        x += speed * colBlend;
    } else if (mode == 1 || mode == 2) {
        y += speed;
        ystart += speed;
        if (GT(y, Chapter3_cameraY(ctx->runner) + Chapter3_cameraHeight(ctx->runner))) return false;
    } else if (mode >= 4 && mode <= 6) {
        GMLReal time = Chapter3_getBuiltin(ctx, self, BUILTIN_VAR_CURRENT_TIME, "current_time") * R(0.0005) * speed;
        if (mode == 4) x = Chapter3_getReal(self, cache.startx) + (GMLReal_sin(time) * 64);
        if (mode == 6) x = Chapter3_getReal(self, cache.startx) + (GMLReal_sin(time + R(3.14)) * -80);
        if (mode != 4) ystart = y = Chapter3_getReal(self, cache.starty) + (GMLReal_cos(time) * 80);
    }
    if ((mode == 0 || (mode >= 4 && mode <= 6)) && touchesKris(ctx, self, mode, viewAngle, y)) return false;
    *outResult = RValue_makeUndefined();

    bool dodraw = flagSet(self, cache.dodraw);
    if (!dodraw && GT(x, circumference)) x -= circumference;
    self->ystart = (float)ystart;
    Chapter3_setBuiltin(ctx, self, BUILTIN_VAR_X, "x", x);
    Chapter3_setBuiltin(ctx, self, BUILTIN_VAR_Y, "y", self->ystart);

    GMLReal anglePosition = (360 * (GMLReal)self->x) / circumference;
    Chapter5_setReal(self, cache.anglePosition, anglePosition);
    GMLReal angle = anglePosition + towerAngle;
    if (GT(angle, 360)) angle -= 360;
    else if (LT(angle, 0)) angle += 360;
    GMLReal distance = EQ(Chapter3_getReal(tower, cache.appearance), 2) ? 45 : 15;
    GMLReal direction = angle * (M_PI / 180.0);
    GMLReal offset = (Chapter3_getReal(tower, cache.towerRadius) + distance) * GMLReal_cos(direction);
    if ((GMLReal)1e-4 > GMLReal_fabs(offset)) offset = 0;
    Chapter5_setReal(self, cache.towerX, Chapter3_getReal(tower, cache.towerX) + offset);
    GMLReal factor = GMLReal_sin(Chapter5_degtorad(angle));
    bool front = GT(angle, 350) || LE(angle, 170);
    GMLReal depth = front ? tower->depth - (factor * 10) : (GMLReal)(tower->depth + 50);
    if (dodraw) depth = tower->depth - 1;
    Chapter5_setReal(self, cache.active, front ? 1 : 0);
    Chapter3_setBuiltin(ctx, self, BUILTIN_VAR_DEPTH, "depth", depth);
    Chapter5_setReal(self, cache.darkenAlpha, 1 - factor);

    GMLReal startXscale = Chapter3_getReal(self, cache.startXscale);
    GMLReal scale = perspectiveScale(ctx, viewAngle, startXscale, self->imageXscale);
    scale = Chapter5_lerp(startXscale, scale, colBlend);
    Chapter3_setBuiltin(ctx, self, BUILTIN_VAR_IMAGE_XSCALE, "image_xscale", scale);
    Chapter3_setBuiltin(ctx, self, BUILTIN_VAR_IMAGE_YSCALE, "image_yscale", scale);
    return true;
}

static bool rotatingObjectDraw(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    Runner* runner = ctx->runner;
    if (self == nullptr || runner->renderer == nullptr) return false;
    if (flagSet(self, cache.dodraw)) return false;
    *outResult = RValue_makeUndefined();

    GMLReal top = Chapter3_cameraY(runner);
    if (GT(self->y, top + Chapter3_cameraHeight(runner))) return true;
    GMLReal height = 0;
    if (self->spriteIndex >= 0 && ctx->dataWin->sprt.count > (uint32_t)self->spriteIndex)
        height = (GMLReal)ctx->dataWin->sprt.sprites[self->spriteIndex].height * self->imageYscale;
    if (LT((GMLReal)self->y + height, top)) return true;
    GMLReal darken = Chapter3_getReal(self, cache.darkenAlpha);
    if (GE(darken, 1)) return true;
    uint32_t color = (uint32_t)Color_lerp((int32_t)self->imageBlend, 0, (float)darken);
    Renderer_drawSpriteExt(runner->renderer, self->spriteIndex, (int32_t)self->imageIndex,
        (float)Chapter3_getReal(self, cache.towerX), self->y, self->imageXscale, self->imageYscale,
        (float)self->imageAngle, color, self->imageAlpha);
    return true;
}

void NativeChapter4RotatingBullet_register(VMContext* ctx) {
    cache.objTower = Chapter3_findObject(ctx, "obj_rotating_tower_controller_new");
    cache.objKris = Chapter3_findObject(ctx, "obj_climb_kris");
    if (cache.objTower < 0 || cache.objKris < 0) return;
    cache.interact = NativeScript_getGlobalVarID(ctx, "interact");

#define SELF_VAR(field, name) cache.field = NativeScript_getSelfVarID(ctx, name);
    SELF_VAR(init, "init") SELF_VAR(enabled, "enabled") SELF_VAR(dodraw, "dodraw") SELF_VAR(mode, "mode")
    SELF_VAR(bullet, "bullet") SELF_VAR(bulletSpeed, "bullet_speed") SELF_VAR(startx, "startx")
    SELF_VAR(starty, "starty") SELF_VAR(startXscale, "start_xscale") SELF_VAR(anglePosition, "angle_position")
    SELF_VAR(towerX, "tower_x") SELF_VAR(darkenAlpha, "darken_alpha") SELF_VAR(active, "active")
    SELF_VAR(towerAngle, "tower_angle") SELF_VAR(towerRadius, "tower_radius")
    SELF_VAR(towerCircumference, "tower_circumference") SELF_VAR(colBlend, "col_blend")
    SELF_VAR(appearance, "appearance") SELF_VAR(fallingcon, "fallingcon") SELF_VAR(graboncon, "graboncon")
#undef SELF_VAR

    VM_registerNativeScript(ctx, "gml_Object_obj_rotating_bullet_new_Step_0", bulletStep);
    VM_registerNativeScript(ctx, "gml_Object_obj_rotating_object_parent_new_Draw_0", rotatingObjectDraw);
}
