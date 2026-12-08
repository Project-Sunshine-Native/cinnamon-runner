#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "chapter3_native_common.h"
#include "chapter3_ossafe.h"

static Chapter3Builtin drawRectangle, drawRectangleColor;

void Chapter3_ossafeFillRectangle(VMContext* ctx, GMLReal x1, GMLReal y1, GMLReal x2, GMLReal y2, RValue outline) {
    if (Chapter3_compare(ctx, x1, x2) > 0) {
        GMLReal temp = x1;
        x1 = x2;
        x2 = temp;
    }
    if (Chapter3_compare(ctx, y1, y2) > 0) {
        GMLReal temp = y1;
        y1 = y2;
        y2 = temp;
    }
    if (ctx->runner->osType == OS_PS4 || ctx->runner->osType == OS_PSVITA) {
        x2++;
        y2++;
    }
    RValue args[] = { RValue_makeReal(x1), RValue_makeReal(y1), RValue_makeReal(x2), RValue_makeReal(y2), outline };
    Chapter3_callVoid(ctx, &drawRectangle, args, 5);
}

void Chapter3_ossafeFillRectangleColor(VMContext* ctx, GMLReal x1, GMLReal y1, GMLReal x2, GMLReal y2,
    RValue col1, RValue col2, RValue col3, RValue col4, RValue outline) {
    if (Chapter3_compare(ctx, x1, x2) > 0) {
        GMLReal temp = x1;
        x1 = x2;
        x2 = temp;
    }
    if (Chapter3_compare(ctx, y1, y2) > 0) {
        GMLReal temp = y1;
        y1 = y2;
        y2 = temp;
    }
    if (ctx->runner->osType == OS_PS4 || ctx->runner->osType == OS_PSVITA) {
        x2++;
        y2++;
    }
    RValue args[] = { RValue_makeReal(x1), RValue_makeReal(y1), RValue_makeReal(x2), RValue_makeReal(y2), col1, col2, col3, col4, outline };
    Chapter3_callVoid(ctx, &drawRectangleColor, args, 9);
}

static RValue ossafeResult(VMContext* ctx) {
    return DataWin_isVersionAtLeast(ctx->dataWin, 2, 3, 1, 0) ? RValue_makeUndefined() : RValue_makeReal(0.0);
}

static bool ossafeFillRectangleScript(VMContext* ctx, RValue* outResult) {
    int32_t argCount = ctx->currentCallFrame->scriptArgsCount;
    if (argCount < 4) return false;
    RValue outline = argCount > 4 ? NativeScript_getArgument(ctx, 4) : RValue_makeBool(false);
    Chapter3_ossafeFillRectangle(ctx,
        RValue_toReal(NativeScript_getArgument(ctx, 0)), RValue_toReal(NativeScript_getArgument(ctx, 1)),
        RValue_toReal(NativeScript_getArgument(ctx, 2)), RValue_toReal(NativeScript_getArgument(ctx, 3)), outline);
    *outResult = ossafeResult(ctx);
    return true;
}

static bool ossafeFillRectangleColorScript(VMContext* ctx, RValue* outResult) {
    int32_t argCount = ctx->currentCallFrame->scriptArgsCount;
    if (argCount < 8) return false;
    RValue outline = argCount > 8 ? NativeScript_getArgument(ctx, 8) : RValue_makeBool(false);
    Chapter3_ossafeFillRectangleColor(ctx,
        RValue_toReal(NativeScript_getArgument(ctx, 0)), RValue_toReal(NativeScript_getArgument(ctx, 1)),
        RValue_toReal(NativeScript_getArgument(ctx, 2)), RValue_toReal(NativeScript_getArgument(ctx, 3)),
        NativeScript_getArgument(ctx, 4), NativeScript_getArgument(ctx, 5),
        NativeScript_getArgument(ctx, 6), NativeScript_getArgument(ctx, 7), outline);
    *outResult = ossafeResult(ctx);
    return true;
}

bool NativeChapter3Ossafe_bind(VMContext* ctx) {
    return Chapter3_bindBuiltin(ctx, &drawRectangle, "draw_rectangle") &&
        Chapter3_bindBuiltin(ctx, &drawRectangleColor, "draw_rectangle_color");
}

void NativeChapter3Ossafe_register(VMContext* ctx) {
    if (!NativeChapter3Ossafe_bind(ctx)) return;
    VM_registerNativeScript(ctx, "gml_Script_ossafe_fill_rectangle", ossafeFillRectangleScript);
    VM_registerNativeScript(ctx, "gml_Script_ossafe_fill_rectangle_color", ossafeFillRectangleColorScript);
}
