#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "chapter3_native_common.h"

static struct {
    int32_t resetcolor;
    Chapter3Builtin drawGetColor, drawSetColor, drawText;
} cache;

static void outlineText(VMContext* ctx, GMLReal x, GMLReal y, RValue text) {
    RValue args[] = { RValue_makeReal(x), RValue_makeReal(y), text };
    Chapter3_callVoid(ctx, &cache.drawText, args, 3);
}

static bool drawTextOutline(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    int32_t argCount = ctx->currentCallFrame->scriptArgsCount;
    if (self == nullptr || argCount < 3) return false;
    RValue xValue = NativeScript_getArgument(ctx, 0);
    RValue yValue = NativeScript_getArgument(ctx, 1);
    RValue sizeValue = NativeScript_getArgument(ctx, 4);
    if (sizeValue.type == RVALUE_UNDEFINED) sizeValue = RValue_makeInt32(1);
    if (xValue.type == RVALUE_STRING || yValue.type == RVALUE_STRING || sizeValue.type == RVALUE_STRING) return false;
    RValue text = NativeScript_getArgument(ctx, 2);
    Instance_setSelfVar(self, cache.resetcolor, Chapter3_call(ctx, &cache.drawGetColor, nullptr, 0));
    RValue black = RValue_makeInt32(0);
    Chapter3_callVoid(ctx, &cache.drawSetColor, &black, 1);
    if (argCount >= 4) {
        RValue color = NativeScript_getArgument(ctx, 3);
        if (color.type == RVALUE_UNDEFINED) color = RValue_makeInt32(0);
        Chapter3_callVoid(ctx, &cache.drawSetColor, &color, 1);
    }
    GMLReal x = RValue_toReal(xValue);
    GMLReal y = RValue_toReal(yValue);
    GMLReal s = RValue_toReal(sizeValue);
    outlineText(ctx, x - s, y, text);
    outlineText(ctx, x - s, y - s, text);
    outlineText(ctx, x - s, y + s, text);
    outlineText(ctx, x + s, y, text);
    outlineText(ctx, x + s, y + s, text);
    outlineText(ctx, x + s, y - s, text);
    outlineText(ctx, x, y + s, text);
    outlineText(ctx, x, y - s, text);
    RValue reset = Instance_getSelfVar(self, cache.resetcolor);
    Chapter3_callVoid(ctx, &cache.drawSetColor, &reset, 1);
    outlineText(ctx, x, y, text);
    *outResult = RValue_makeUndefined();
    return true;
}

void NativeChapter3DrawTextOutline_register(VMContext* ctx) {
    if (!Chapter3_bindBuiltin(ctx, &cache.drawGetColor, "draw_get_color") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawSetColor, "draw_set_color") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawText, "draw_text")) return;
    if (!VM_registerNativeScript(ctx, "gml_Script_draw_text_outline", drawTextOutline)) return;
    cache.resetcolor = NativeScript_getSelfVarID(ctx, "resetcolor");
}
