#include "nativeScripts/native_runtime.h"

#include "gml_array.h"
#include "instance.h"
#include "runner.h"
#include "stb_ds.h"
#include "vm_builtins.h"

#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

static struct {
    int32_t init, tilemax, tile, staticTile, hole, i, remx, remy;
} cache;

static void rotationTrackUpdateInstance(VMContext* ctx, Instance* inst, GMLReal x, GMLReal y,
    GMLReal alpha, uint32_t blend) {
    VMBuiltins_setVariable(ctx, inst, BUILTIN_VAR_X, nullptr, RValue_makeReal(x), -1);
    VMBuiltins_setVariable(ctx, inst, BUILTIN_VAR_Y, nullptr, RValue_makeReal(y), -1);
    inst->imageAlpha = (float)alpha;
    inst->imageBlend = blend;
}

static void rotationTrackMoveTarget(VMContext* ctx, int32_t target, GMLReal dx, GMLReal dy,
    GMLReal alpha, uint32_t blend, bool requireActive) {
    Instance* first = VM_findInstanceByTarget(ctx, target);
    if (first == nullptr || (requireActive && !first->active)) return;
    GMLReal x = (GMLReal)first->x + dx;
    GMLReal y = (GMLReal)first->y + dy;
    if (target >= INSTANCE_ID_BASE) {
        rotationTrackUpdateInstance(ctx, first, x, y, alpha, blend);
        return;
    }
    Runner* runner = ctx->runner;
    int32_t base = Runner_pushInstancesForTarget(runner, target);
    int32_t end = (int32_t)arrlen(runner->instanceSnapshots);
    for (int32_t k = base; k < end; ++k) {
        Instance* inst = runner->instanceSnapshots[k];
        if (!inst->active) continue;
        rotationTrackUpdateInstance(ctx, inst, x, y, alpha, blend);
    }
    Runner_popInstanceSnapshot(runner, base);
}

static bool rotationTrackEndStep(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    GMLReal epsilon = ctx->runner->mathEpsilon;
    if (NativeScript_compareReals(RValue_toReal(Instance_getSelfVar(self, cache.init)), 1, epsilon) == 0) {
        GMLReal dx = (GMLReal)self->x - self->xprevious;
        GMLReal dy = (GMLReal)self->y - self->yprevious;
        GMLReal tilemax = RValue_toReal(Instance_getSelfVar(self, cache.tilemax));
        RValue tiles = Instance_getSelfVar(self, cache.tile);
        GMLReal i = 0;
        Instance_setSelfVar(self, cache.i, RValue_makeReal(i));
        while (NativeScript_compareReals(i, tilemax, epsilon) <= 0) {
            int32_t target = RValue_toInt32(GMLArray_getOnArrayRef(&tiles, (int32_t)i));
            rotationTrackMoveTarget(ctx, target, dx, dy, self->imageAlpha, self->imageBlend, false);
            i += 1;
            Instance_setSelfVar(self, cache.i, RValue_makeReal(i));
        }
        RValue staticTiles = Instance_getSelfVar(self, cache.staticTile);
        for (int32_t j = 0; j <= 20; ++j) {
            Instance_setSelfVar(self, cache.i, RValue_makeReal(j));
            int32_t target = RValue_toInt32(GMLArray_getOnArrayRef(&staticTiles, j));
            if (target > 0)
                rotationTrackMoveTarget(ctx, target, dx, dy, self->imageAlpha, self->imageBlend, true);
        }
        Instance_setSelfVar(self, cache.i, RValue_makeReal(21));
        rotationTrackMoveTarget(ctx, RValue_toInt32(Instance_getSelfVar(self, cache.hole)),
            dx, dy, self->imageAlpha, self->imageBlend, false);
    }
    Instance_setSelfVar(self, cache.remx, RValue_makeReal(self->xprevious));
    Instance_setSelfVar(self, cache.remy, RValue_makeReal(self->yprevious));
    *outResult = RValue_makeUndefined();
    return true;
}

void NativeChapter2RotationTrackEndStep_register(VMContext* ctx) {
    cache.init = NativeScript_getSelfVarID(ctx, "init");
    cache.tilemax = NativeScript_getSelfVarID(ctx, "tilemax");
    cache.tile = NativeScript_getSelfVarID(ctx, "tile");
    cache.staticTile = NativeScript_getSelfVarID(ctx, "staticTile");
    cache.hole = NativeScript_getSelfVarID(ctx, "hole");
    cache.i = NativeScript_getSelfVarID(ctx, "i");
    cache.remx = NativeScript_getSelfVarID(ctx, "remx");
    cache.remy = NativeScript_getSelfVarID(ctx, "remy");
    VM_registerNativeScript(ctx, "gml_Object_obj_rotationTile_track1_Step_2", rotationTrackEndStep);
    VM_registerNativeScript(ctx, "gml_Object_obj_rotationTile_track2_Step_2", rotationTrackEndStep);
    VM_registerNativeScript(ctx, "gml_Object_obj_rotationTile_track3_Step_2", rotationTrackEndStep);
}
