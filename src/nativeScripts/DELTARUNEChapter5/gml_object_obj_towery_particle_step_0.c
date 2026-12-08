#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "chapter5_native_common.h"

static struct {
    int32_t towerObject;
    int32_t vector3Code;
    int32_t climbRoom;
    int32_t heightSpeed, rotation, radius, climb, simple, height, riser, secondaryColor, baseColor;
    int32_t init, spin, velocity, scale, lifetime;
    int32_t towerRotato, towerHeightmaxxing, towerCol, brightness, camy, camylast;
    Chapter3Builtin randoo, instanceDestroy;
} cache;

#define SELF(name) Chapter3_getReal(self, cache.name)
#define GET(name) Chapter3_getBuiltin(ctx, self, BUILTIN_VAR_##name, #name)
#define SET(name, value) Chapter3_setBuiltin(ctx, self, BUILTIN_VAR_##name, #name, (value))

static bool towerParticleStep(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    Runner* runner = ctx->runner;
    Instance* tower = Chapter3_resolveInstance(runner, RValue_makeReal(cache.towerObject));
    if (self == nullptr || tower == nullptr) return false;

    GMLReal towerLoop = GMLReal_fabs(SELF(heightSpeed)) * 72;
    GMLReal f_rotation = SELF(rotation) + Chapter3_getReal(tower, cache.towerRotato);
    GMLReal towerX = Chapter3_getBuiltin(ctx, tower, BUILTIN_VAR_X, "x");
    GMLReal xx = (GMLReal_sin(Chapter5_degtorad(f_rotation)) * SELF(radius)) + towerX;
    GMLReal yy = 0;

    if (!RValue_toBool(Instance_getSelfVar(self, cache.climb)) && runner->currentRoomIndex == cache.climbRoom) {
        SET(YSTART, Chapter3_cameraY(runner) - 20);
        Instance_setSelfVar(self, cache.climb, RValue_makeInt32(1));
    }

    if (RValue_toBool(Instance_getSelfVar(self, cache.climb))) {
        yy = GET(YSTART) + SELF(height);
    } else if (RValue_toBool(Instance_getSelfVar(self, cache.simple))) {
        yy = SELF(height) + Chapter3_getReal(tower, cache.towerHeightmaxxing);
    } else {
        yy = Chapter5_loopExt(ctx, SELF(height) + Chapter3_getReal(tower, cache.towerHeightmaxxing), -towerLoop, towerLoop) +
            (GMLReal_sin(SELF(riser) * R(0.1)) * 6) + Chapter3_cameraY(runner) + 240;
    }

    GMLReal zz = (GMLReal_cos(Chapter5_degtorad(f_rotation)) * 30) + 100;
    GMLReal secondary = Chapter5_mergeColor(SELF(secondaryColor), Chapter3_getReal(tower, cache.towerCol), R(0.75));
    GMLReal primary = Chapter5_mergeColor(SELF(baseColor), Chapter3_getReal(tower, cache.brightness), R(0.25));
    SET(IMAGE_BLEND, Chapter5_mergeColor(secondary, primary, (-GMLReal_cos(Chapter5_degtorad(f_rotation)) + 1) / 2));

    if (!RValue_toBool(Instance_getSelfVar(self, cache.init))) {
        SET(VISIBLE, 1);
        Chapter3_setReal(self, cache.spin, (SELF(velocity) * 360) / ((2 * R(3.14159265358979323846)) * SELF(radius)));
        Instance_setSelfVar(self, cache.init, RValue_makeInt32(1));
        RValue args[] = { RValue_makeReal(GET(IMAGE_NUMBER) - 1) };
        SET(IMAGE_INDEX, Chapter3_callReal(ctx, &cache.randoo, args, 1));
    }

    SET(DEPTH, Chapter3_getBuiltin(ctx, tower, BUILTIN_VAR_DEPTH, "depth") - 100);
    Chapter3_setReal(self, cache.rotation, SELF(rotation) - SELF(spin));
    Chapter3_setReal(self, cache.height, SELF(height) + SELF(heightSpeed));
    if (!RValue_toBool(Instance_getSelfVar(self, cache.simple))) SET(IMAGE_SPEED, SELF(spin) / 8);

    GMLReal centerY = Chapter3_getReal(tower, cache.camy) + 240;
    GMLReal focal = 100;
    GMLReal px = xx, py = yy, pz = 0;
    Chapter5_skipStruct(ctx, cache.vector3Code);
    if (Chapter3_compare(ctx, focal + zz, 0) == 0 || Chapter3_compare(ctx, focal, zz) == 0) {
        pz = Chapter3_compare(ctx, focal + zz, 0) == 0 ? 0 : focal / zz;
    } else {
        if (Chapter3_compare(ctx, zz, 0) == 0) zz = R(0.000001);
        px = ((xx - towerX) * (focal / zz)) + towerX;
        py = ((yy - centerY) * (focal / zz)) + centerY;
        pz = focal / zz;
    }

    GMLReal scale = Chapter5_roundToMultiple(ctx, pz * SELF(scale), R(0.05)) - R(0.5);
    SET(IMAGE_XSCALE, scale);
    SET(IMAGE_YSCALE, scale);
    SET(X, px);
    SET(Y, py);
    GMLReal towerDepth = Chapter3_getBuiltin(ctx, tower, BUILTIN_VAR_DEPTH, "depth");
    SET(DEPTH, towerDepth + ((1 - pz) * 50));
    bool climb = RValue_toBool(Instance_getSelfVar(self, cache.climb));
    if (climb && Chapter3_compare(ctx, GET(DEPTH), towerDepth) < 0) SET(DEPTH, 30000 + ((1 - pz) * 100));

    Chapter3_setReal(self, cache.riser, SELF(riser) + 1);
    Chapter3_setReal(self, cache.lifetime, SELF(lifetime) - 1);
    if (Chapter3_compare(ctx, SELF(lifetime), 0) <= 0) {
        SET(IMAGE_ALPHA, GET(IMAGE_ALPHA) - R(0.1));
        if (Chapter3_compare(ctx, GET(IMAGE_ALPHA), 0) <= 0) Chapter3_callVoid(ctx, &cache.instanceDestroy, nullptr, 0);
    } else if (Chapter3_compare(ctx, GET(IMAGE_ALPHA), 1) < 0) {
        SET(IMAGE_ALPHA, GET(IMAGE_ALPHA) + R(0.1));
    }

    if (climb && Chapter3_compare(ctx, GET(Y), Chapter3_getReal(tower, cache.camylast) + 520) > 0) {
        Chapter3_callVoid(ctx, &cache.instanceDestroy, nullptr, 0);
    }

    *outResult = RValue_makeUndefined();
    return true;
}

void NativeChapter5ToweryParticle_register(VMContext* ctx) {
    if (!Chapter5_isGame(ctx)) return;
    cache.towerObject = Chapter3_findObject(ctx, "obj_flowery_towery");
    cache.climbRoom = -1;
    for (uint32_t i = 0; i < ctx->dataWin->room.count; i++) {
        const char* name = ctx->dataWin->room.rooms[i].name;
        if (name != nullptr && strcmp(name, "room_dw_fcastle_flowerclimb") == 0) cache.climbRoom = (int32_t)i;
    }
    cache.vector3Code = Chapter5_findCode(ctx, "gml_Script_Vector3");
    if (cache.towerObject < 0 || cache.climbRoom < 0) return;
    if (!Chapter3_bindBuiltin(ctx, &cache.randoo, "randoo") ||
        !Chapter3_bindBuiltin(ctx, &cache.instanceDestroy, "instance_destroy")) return;

    cache.heightSpeed = NativeScript_getSelfVarID(ctx, "height_speed");
    cache.rotation = NativeScript_getSelfVarID(ctx, "rotation");
    cache.radius = NativeScript_getSelfVarID(ctx, "radius");
    cache.climb = NativeScript_getSelfVarID(ctx, "climb");
    cache.simple = NativeScript_getSelfVarID(ctx, "simple");
    cache.height = NativeScript_getSelfVarID(ctx, "height");
    cache.riser = NativeScript_getSelfVarID(ctx, "riser");
    cache.secondaryColor = NativeScript_getSelfVarID(ctx, "secondary_color");
    cache.baseColor = NativeScript_getSelfVarID(ctx, "base_color");
    cache.init = NativeScript_getSelfVarID(ctx, "init");
    cache.spin = NativeScript_getSelfVarID(ctx, "spin");
    cache.velocity = NativeScript_getSelfVarID(ctx, "velocity");
    cache.scale = NativeScript_getSelfVarID(ctx, "scale");
    cache.lifetime = NativeScript_getSelfVarID(ctx, "lifetime");
    cache.towerRotato = cache.rotation;
    cache.towerHeightmaxxing = cache.height;
    cache.towerCol = NativeScript_getSelfVarID(ctx, "towerCol");
    cache.brightness = NativeScript_getSelfVarID(ctx, "brightness");
    cache.camy = NativeScript_getSelfVarID(ctx, "camy");
    cache.camylast = NativeScript_getSelfVarID(ctx, "camylast");
    VM_registerNativeScript(ctx, "gml_Object_obj_towery_particle_Step_0", towerParticleStep);
}
