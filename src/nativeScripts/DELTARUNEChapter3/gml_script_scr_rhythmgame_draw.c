#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "chapter3_native_common.h"
#include "chapter3_ossafe.h"

#include "gml_array.h"
#include "int_rvalue_hashmap.h"

enum {
    RG_BLACK = 0,
    RG_RED = 255,
    RG_YELLOW = 65535,
    RG_ORANGE = 4235519,
    RG_GRAY = 8421504,
    RG_WHITE = 16777215,
    RG_GOLD = 7532031,
    RG_NOTECOL_OWNER = 2590515,
    RG_HIT_TIMER_OWNER = 2590521,
    RG_NOTEALIVE_OWNER = 2590553,
};

static struct {
    int32_t rhythmgame;
    int32_t sprButton, sprGradient, sprArrow, sprNoteHit, sprHeldnote, sprNote;
    int32_t sprNameKris, sprNameSusie, sprNameRalsei, sprJaNameKris, sprJaNameSusie, sprJaNameRalsei;
    int32_t fntMain;
    int32_t fade, brightness, invc, hurtFlash, bottomy, notespacing, trackpos, startoffset, meter;
    int32_t noteColor, instrument, noteHitTimer, noteHitScore, autoPlay, lastNote, cooldown, notex, paused;
    int32_t loop, tutorial, chartEnd, trackLength, maxnote, notetime, notealive, notescore, noteend, notetype;
    int32_t chartStart, remtrackpos, minnote, hardmode, camy, missnotecon, miss, lastScore, holdEnd, bpm, combo;
    int32_t pitch, loseCon, songId, fame, soloDifficulty, timestamp, lang;
    Chapter3Builtin drawSetColor, drawGetColor, drawSetAlpha, drawSpriteExt, drawLine, gpuSetBlendmode;
    Chapter3Builtin gpuSetBlendenable, gpuSetColorwriteenable, gpuSetBlendmodeExt, gpuSetAlphatestenable, gpuSetAlphatestref;
    Chapter3Builtin drawSetHalign, drawSetFont, drawTextTransformedColor;
    NativeCallBinding stringsetloc;
} cache;

static GMLReal rgReal(Instance* inst, int32_t id) {
    return RValue_toReal(Instance_getSelfVar(inst, id));
}

static GMLArray* rgArray(Instance* inst, int32_t id, int32_t minLength) {
    RValue value = Instance_getSelfVar(inst, id);
    if (value.type != RVALUE_ARRAY || value.array == nullptr) return nullptr;
    return GMLArray_length1D(value.array) >= minLength ? value.array : nullptr;
}

static bool rgNumeric(RValue value) {
    return value.type == RVALUE_REAL || value.type == RVALUE_INT32 || value.type == RVALUE_INT64 || value.type == RVALUE_BOOL;
}

static GMLReal rgAt(GMLArray* array, int32_t index) {
    return RValue_toReal(GMLArray_get(array, index));
}

static GMLReal rgLerp(GMLReal a, GMLReal b, GMLReal t) {
    GMLReal result = a + (b - a) * t;
#ifdef USE_FLOAT_REALS
    if (result == a && a != b) result = GMLReal_nextafter(a, b);
#endif
    return result;
}

static GMLReal rgClamp(GMLReal value, GMLReal lo, GMLReal hi) {
    if (lo > value) value = lo;
    if (value > hi) value = hi;
    return value;
}

static GMLReal rgRemapClamped(VMContext* ctx, GMLReal a0, GMLReal a1, GMLReal a2, GMLReal a3, GMLReal a4) {
    GMLReal inv = Chapter3_compare(ctx, a1, a0) == 0 ? 0 : (a4 - a0) / (a1 - a0);
    GMLReal remapped = rgLerp(a2, a3, inv);
    GMLReal lo = a3 < a2 ? a3 : a2;
    GMLReal hi = a3 > a2 ? a3 : a2;
    return rgClamp(remapped, lo, hi);
}

static GMLReal rgMerge(GMLReal a, GMLReal b, GMLReal amount) {
    int32_t first = (int32_t)RValue_toColour(RValue_makeReal(a));
    int32_t second = (int32_t)RValue_toColour(RValue_makeReal(b));
    return (GMLReal)Color_lerp(first, second, (float)amount);
}

static GMLReal rgDamageFlash(VMContext* ctx, Instance* self) {
    if (Chapter3_compare(ctx, rgReal(self, cache.invc), 0) <= 0) return 0;
    return rgRemapClamped(ctx, 0, 6, 0, 1, rgReal(self, cache.hurtFlash));
}

static void rgColor(VMContext* ctx, GMLReal color) {
    RValue args[] = { RValue_makeReal(color) };
    Chapter3_callVoid(ctx, &cache.drawSetColor, args, 1);
}

static GMLReal rgGetColor(VMContext* ctx) {
    return Chapter3_callReal(ctx, &cache.drawGetColor, nullptr, 0);
}

static void rgAlpha(VMContext* ctx, GMLReal alpha) {
    RValue args[] = { RValue_makeReal(alpha) };
    Chapter3_callVoid(ctx, &cache.drawSetAlpha, args, 1);
}

static void rgBlend(VMContext* ctx, GMLReal mode) {
    RValue args[] = { RValue_makeReal(mode) };
    Chapter3_callVoid(ctx, &cache.gpuSetBlendmode, args, 1);
}

static void rgSprite(VMContext* ctx, GMLReal sprite, GMLReal subimg, GMLReal x, GMLReal y,
    GMLReal xscale, GMLReal yscale, GMLReal angle, GMLReal color, GMLReal alpha) {
    RValue args[] = { RValue_makeReal(sprite), RValue_makeReal(subimg), RValue_makeReal(x), RValue_makeReal(y),
        RValue_makeReal(xscale), RValue_makeReal(yscale), RValue_makeReal(angle), RValue_makeReal(color), RValue_makeReal(alpha) };
    Chapter3_callVoid(ctx, &cache.drawSpriteExt, args, 9);
}

static void rgRect(VMContext* ctx, GMLReal x1, GMLReal y1, GMLReal x2, GMLReal y2, bool outline) {
    Chapter3_ossafeFillRectangle(ctx, x1, y1, x2, y2, RValue_makeBool(outline));
}

static void rgRectColor(VMContext* ctx, GMLReal x1, GMLReal y1, GMLReal x2, GMLReal y2,
    GMLReal c1, GMLReal c2, GMLReal c3, GMLReal c4) {
    Chapter3_ossafeFillRectangleColor(ctx, x1, y1, x2, y2, RValue_makeReal(c1), RValue_makeReal(c2),
        RValue_makeReal(c3), RValue_makeReal(c4), RValue_makeBool(false));
}

static void rgBool1(VMContext* ctx, const Chapter3Builtin* builtin, bool value) {
    RValue args[] = { RValue_makeBool(value) };
    Chapter3_callVoid(ctx, builtin, args, 1);
}

static void rgColorWrite(VMContext* ctx, bool rgb) {
    RValue args[] = { RValue_makeBool(rgb), RValue_makeBool(rgb), RValue_makeBool(rgb), RValue_makeBool(true) };
    Chapter3_callVoid(ctx, &cache.gpuSetColorwriteenable, args, 4);
}

static void rgMaskFill(VMContext* ctx) {
    Runner* runner = ctx->runner;
    GMLReal cx = Chapter3_cameraX(runner);
    GMLReal cy = Chapter3_cameraY(runner);
    rgRect(ctx, cx, cy, Chapter3_cameraX(runner) + 640, Chapter3_cameraY(runner) + 480, false);
}

static bool rgArgFlag(VMContext* ctx, int32_t index) {
    RValue value = NativeScript_getArgument(ctx, index);
    return value.type != RVALUE_UNDEFINED && RValue_toBool(value);
}

static RValue rgResult(VMContext* ctx) {
    return DataWin_isVersionAtLeast(ctx->dataWin, 2, 3, 1, 0) ? RValue_makeUndefined() : RValue_makeReal(0.0);
}

static bool drawBacking(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    if (self == nullptr || rgArgFlag(ctx, 2)) return false;
    GMLReal speed = RValue_toReal(NativeScript_getArgument(ctx, 0));
    GMLReal centerx = RValue_toReal(NativeScript_getArgument(ctx, 1));
    GMLReal fade = rgReal(self, cache.fade);
    GMLReal brightness = rgReal(self, cache.brightness);
    if (Chapter3_compare(ctx, fade, 1) == 0 && Chapter3_compare(ctx, brightness, 1) == 0)
        rgColor(ctx, RG_GRAY);
    else
        rgColor(ctx, rgMerge(RG_BLACK, RG_GRAY, fade * brightness));
    GMLReal gray = rgMerge(RG_BLACK, RG_GRAY, brightness);
    rgColor(ctx, RG_BLACK);
    GMLReal flash = 0;
    if (Chapter3_compare(ctx, rgReal(self, cache.invc), 0) > 0 && Chapter3_compare(ctx, fade, 1) == 0)
        flash = rgRemapClamped(ctx, 0, 6, 0, 1, rgReal(self, cache.hurtFlash));
    GMLReal bottomy = rgReal(self, cache.bottomy);
    rgAlpha(ctx, (GMLReal)0.75);
    rgRect(ctx, centerx - 40, bottomy - 200, centerx + 40, bottomy + 50, false);
    rgAlpha(ctx, 1);
    rgBlend(ctx, 0);
    GMLReal notespacing = rgReal(self, cache.notespacing);
    GMLReal trackpos = rgReal(self, cache.trackpos);
    GMLReal startoffset = rgReal(self, cache.startoffset);
    GMLReal linegap = speed * notespacing * 16;
    GMLReal linestart = (bottomy - linegap) + (GMLReal_fmod(trackpos - startoffset, notespacing) * speed);
    GMLReal whitebarstart = (bottomy - linegap) + (GMLReal_fmod(trackpos - startoffset, notespacing * 4) * speed);
    rgColor(ctx, gray);
    for (int32_t i = 0; i < 20; i++) {
        GMLReal liney = linestart + (notespacing * speed * i);
        if (Chapter3_compare(ctx, liney, bottomy - 200) < 0 || Chapter3_compare(ctx, liney, bottomy + 50) > 0) continue;
        rgColor(ctx, gray);
        RValue args[] = { RValue_makeReal(centerx - 40), RValue_makeReal(liney), RValue_makeReal(centerx + 40), RValue_makeReal(liney) };
        Chapter3_callVoid(ctx, &cache.drawLine, args, 4);
    }
    for (int32_t i = 0; i < 5; i++) {
        GMLReal liney = whitebarstart + (notespacing * 4 * speed * i);
        if (Chapter3_compare(ctx, liney - 1, bottomy - 200) < 0 || Chapter3_compare(ctx, liney + 1, bottomy + 50) > 0) continue;
        rgRect(ctx, centerx - 40, liney - 1, centerx + 40, liney + 1, false);
    }
    if (Chapter3_compare(ctx, flash, 0) > 0) {
        rgBlend(ctx, 1);
        GMLReal flashCol = rgMerge(RG_BLACK, RG_RED, flash * fade * brightness);
        rgRectColor(ctx, centerx - 40, bottomy - 200, centerx + 40, bottomy + 50, RG_BLACK, RG_BLACK, flashCol, flashCol);
        rgBlend(ctx, 0);
    }
    rgColor(ctx, RG_WHITE);
    *outResult = rgResult(ctx);
    return true;
}

static bool drawBorder(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    if (self == nullptr) return false;
    GMLArray* noteColor = rgArray(self, cache.noteColor, 2);
    if (noteColor == nullptr) return false;
    bool hideName = rgArgFlag(ctx, 1);
    GMLReal instrument = rgReal(self, cache.instrument);
    int32_t kind = -1;
    if (Chapter3_compare(ctx, instrument, 0) == 0) kind = 0;
    else if (Chapter3_compare(ctx, instrument, 1) == 0) kind = 1;
    else if (Chapter3_compare(ctx, instrument, 2) == 0) kind = 2;
    if (!hideName && kind < 0) return false;

    GMLReal x = RValue_toReal(NativeScript_getArgument(ctx, 0));
    GMLReal brightness = rgReal(self, cache.brightness);
    GMLReal border = rgAt(noteColor, 1);
    if (Chapter3_compare(ctx, rgReal(self, cache.invc), 0) > 0)
        border = rgMerge(rgAt(noteColor, 1), RG_RED, rgDamageFlash(ctx, self));
    rgColor(ctx, rgMerge(RG_BLACK, border, brightness));
    GMLReal bottomy = rgReal(self, cache.bottomy);
    if (!hideName) {
        bool jp = Chapter3_isString(Instance_getSelfVar(ctx->globalScopeInstance, cache.lang), "ja");
        static const GMLReal icons[] = { 2847, 2849, 2848 };
        static const GMLReal offsets[] = { 21, 24, 30 };
        int32_t names[] = {
            jp ? cache.sprJaNameKris : cache.sprNameKris,
            jp ? cache.sprJaNameSusie : cache.sprNameSusie,
            jp ? cache.sprJaNameRalsei : cache.sprNameRalsei,
        };
        GMLReal hoff = offsets[kind];
        rgSprite(ctx, icons[kind], 0, x - hoff - 20, bottomy - 234, 1, 1, 0, rgMerge(RG_BLACK, RG_WHITE, brightness), 1);
        rgSprite(ctx, names[kind], 0, (x - hoff) + 20, bottomy - 228, 1, 1, 0, rgGetColor(ctx), 1);
    }
    rgColor(ctx, RG_BLACK);
    rgAlpha(ctx, (GMLReal)0.5);
    rgRect(ctx, (x - 40) + 2, (bottomy - 200) + 2, x + 40 + 2, bottomy + 50 + 2, true);
    rgRect(ctx, (x - 41) + 2, (bottomy - 201) + 2, x + 41 + 2, bottomy + 51 + 2, true);
    rgAlpha(ctx, 1);
    rgColor(ctx, rgMerge(RG_BLACK, border, brightness));
    rgRect(ctx, x - 40, bottomy - 200, x + 40, bottomy + 50, true);
    rgRect(ctx, x - 41, bottomy - 201, x + 41, bottomy + 51, true);
    *outResult = rgResult(ctx);
    return true;
}

static void rgDrawLocText(VMContext* ctx, GMLReal x, GMLReal y, RValue text, GMLReal xscale, GMLReal yscale, GMLReal c1, GMLReal c2) {
    RValue args[] = { RValue_makeReal(x), RValue_makeReal(y), text, RValue_makeReal(xscale), RValue_makeReal(yscale),
        RValue_makeReal(0), RValue_makeReal(c1), RValue_makeReal(c1), RValue_makeReal(c2), RValue_makeReal(c2), RValue_makeReal((GMLReal)0.25) };
    Chapter3_callVoid(ctx, &cache.drawTextTransformedColor, args, 11);
}

static RValue rgStringsetloc(VMContext* ctx, const char* text, const char* key) {
    RValue args[] = { RValue_makeString(text), RValue_makeString(key) };
    return NativeScript_call(ctx, &cache.stringsetloc, "gml_Script_stringsetloc", args, 2);
}

static bool drawCombo(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    if (self == nullptr) return false;
    RValue combo = Instance_getSelfVar(self, cache.combo);
    if (!rgNumeric(combo) || cache.fntMain < 0) return false;
    GMLReal comboValue = RValue_toReal(combo);
    if (Chapter3_compare(ctx, comboValue, 0) > 0) {
        GMLReal x = RValue_toReal(NativeScript_getArgument(ctx, 0));
        GMLReal bottomy = rgReal(self, cache.bottomy);
        RValue halign = RValue_makeReal(1);
        Chapter3_callVoid(ctx, &cache.drawSetHalign, &halign, 1);
        RValue font = RValue_makeReal(cache.fntMain);
        Chapter3_callVoid(ctx, &cache.drawSetFont, &font, 1);
        RValue text = Chapter3_compare(ctx, comboValue, 999) > 0
            ? rgStringsetloc(ctx, "BIG", "scr_rhythmgame_draw_slash_scr_rhythmgame_draw_gml_125_0")
            : combo;
        GMLReal scale = Chapter3_compare(ctx, comboValue, 100) >= 0 ? (GMLReal)3.5 : 5;
        rgDrawLocText(ctx, x + 2, bottomy - 121, text, scale, 5, 6710886, 12303291);
        if (Chapter3_compare(ctx, comboValue, 999) > 0) RValue_free(&text);
        RValue label = rgStringsetloc(ctx, "COMBO", "scr_rhythmgame_draw_slash_scr_rhythmgame_draw_gml_127_0");
        rgDrawLocText(ctx, x + 2, bottomy - 60, label, 2, 2, 12303291, 14540253);
        RValue_free(&label);
        halign = RValue_makeReal(0);
        Chapter3_callVoid(ctx, &cache.drawSetHalign, &halign, 1);
    }
    *outResult = rgResult(ctx);
    return true;
}

static GMLReal rgNoteskipEx(VMContext* ctx, Instance* rg, GMLArray* timestamp, GMLReal value, bool* modified) {
    GMLReal solo = rgReal(rg, cache.soloDifficulty);
    GMLReal trackpos = rgReal(rg, cache.trackpos);
    if (Chapter3_compare(ctx, solo, 2) < 0) {
        int32_t next = (int32_t)(solo + 1);
        GMLReal skiplength = rgAt(timestamp, 3) - rgAt(timestamp, next);
        GMLReal solodiff = rgAt(timestamp, next);
        if (Chapter3_compare(ctx, trackpos, solodiff) <= 0 && Chapter3_compare(ctx, value, rgAt(timestamp, 3)) >= 0)
            value -= skiplength, *modified = true;
        else if (Chapter3_compare(ctx, trackpos, rgAt(timestamp, 3)) >= 0 && Chapter3_compare(ctx, value, solodiff) <= 0)
            value += skiplength, *modified = true;
    }
    if (Chapter3_compare(ctx, solo, 0) > 0) {
        int32_t index = (int32_t)solo;
        GMLReal skiplength = rgAt(timestamp, index) - rgAt(timestamp, 0);
        GMLReal solodiff = rgAt(timestamp, index);
        if (Chapter3_compare(ctx, trackpos, rgAt(timestamp, 0)) <= 0 && Chapter3_compare(ctx, value, solodiff) >= 0)
            value -= skiplength, *modified = true;
        else if (Chapter3_compare(ctx, trackpos, solodiff) >= 0 && Chapter3_compare(ctx, value, rgAt(timestamp, 0)) <= 0)
            value += skiplength, *modified = true;
    }
    return value;
}

static GMLReal rgNoteskip(VMContext* ctx, Instance* rg, GMLArray* timestamp, GMLReal value) {
    bool modified = false;
    return rgNoteskipEx(ctx, rg, timestamp, value, &modified);
}

static GMLReal rgRoundToBeat(GMLReal value, GMLReal bpm) {
    GMLReal mps = 60 / bpm / 4;
    return (GMLReal_bankersRound((value - 0) / mps) * mps) + 0;
}

static GMLReal rgNoteloop(VMContext* ctx, Instance* self, GMLReal value) {
    GMLReal trackLength = rgReal(self, cache.trackLength);
    if (Chapter3_compare(ctx, value, trackLength / 2) < 0)
        value += rgRoundToBeat(trackLength, rgReal(self, cache.bpm));
    else
        value -= rgRoundToBeat(trackLength, rgReal(self, cache.bpm));
    return value;
}

static void rgDrawNote(VMContext* ctx, GMLReal instrument, bool paused, GMLReal x, GMLReal y, GMLReal type) {
    if (Chapter3_compare(ctx, instrument, 2) == 0) {
        x = (x - 30) + (type * 30);
        if (paused)
            rgRect(ctx, x - 10, y - 3, x + 10, y + 3, false);
        else
            rgSprite(ctx, cache.sprHeldnote, 0, x, y, 1, 1, 0, rgGetColor(ctx), 1);
    } else if (Chapter3_compare(ctx, instrument, 1) == 0 && Chapter3_compare(ctx, type, 2) == 0) {
        rgRect(ctx, x - 45, y - 1, x + 45, y + 1, false);
    } else {
        x = (x - 20) + (type * 40);
        rgSprite(ctx, cache.sprNote, 0, x, y, 1, 1, 0, rgGetColor(ctx), 1);
    }
}

static void rgDrawNoteLong(VMContext* ctx, GMLReal instrument, GMLReal brightness, GMLReal x, GMLReal y,
    GMLReal type, GMLReal length, bool held) {
    bool vocals = Chapter3_compare(ctx, instrument, 2) == 0;
    if (vocals) {
        x = (x - 30) + (type * 30);
        GMLReal col = rgGetColor(ctx);
        rgSprite(ctx, cache.sprHeldnote, 0, x, y - length, 1, 1, 0, col, 1);
        rgSprite(ctx, cache.sprHeldnote, 0, x, y, 1, 1, 0, col, 1);
    } else {
        x = (x - 20) + (type * 40);
    }
    rgRect(ctx, x - 3, y - length, x + 3, y, false);
    if (held) {
        GMLReal t = Chapter3_compare(ctx, y - 40, y) == 0 ? 0 : ((y - length) - y) / ((y - 40) - y);
        GMLReal endColor = rgMerge(RG_YELLOW, RG_ORANGE, rgClamp(t, 0, 1));
        endColor = rgMerge(RG_BLACK, endColor, brightness);
        GMLReal startColor = rgMerge(RG_BLACK, RG_YELLOW, brightness);
        if (vocals) {
            rgColor(ctx, endColor);
            rgSprite(ctx, cache.sprHeldnote, 0, x, y - length, 1, 1, 0, endColor, 1);
        }
        rgRectColor(ctx, x - 3, y - length, x + 3, y, endColor, endColor, startColor, startColor);
    }
}

static void rgSetArray(VMContext* ctx, Instance* self, int32_t varId, int32_t index, RValue value, intptr_t owner) {
    ctx->currentArrayOwner = (void*)owner;
    RValue* slot = IntRValueHashMap_getOrInsertUndefined(&self->selfVars, varId);
    VM_setArrayElement(ctx, slot, index, value);
}

static bool drawChart(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    if (self == nullptr || rgArgFlag(ctx, 2)) return false;
    Runner* runner = ctx->runner;
    if (cache.rhythmgame < 0 || arrlen(runner->instancesByObject[cache.rhythmgame]) != 1) return false;
    Instance* rg = Chapter3_resolveInstance(runner, RValue_makeReal(cache.rhythmgame));
    if (rg == nullptr) return false;

    GMLReal instrument = rgReal(self, cache.instrument);
    bool vocals = Chapter3_compare(ctx, instrument, 2) == 0;
    int32_t laneCount = vocals ? 3 : 2;
    int32_t noteCount = Chapter3_compare(ctx, instrument, 0) == 0 ? 1 : 2;
    RValue maxnoteValue = Instance_getSelfVar(self, cache.maxnote);
    if (!rgNumeric(maxnoteValue)) return false;
    GMLReal maxnote = RValue_toReal(maxnoteValue);
    int32_t maxIndex = maxnote > 0 ? (int32_t)GMLReal_ceil(maxnote) : 0;
    GMLArray* noteColor = rgArray(self, cache.noteColor, 3);
    GMLArray* hitTimer = rgArray(self, cache.noteHitTimer, laneCount);
    GMLArray* remtrackpos = rgArray(self, cache.remtrackpos, 3);
    GMLArray* holdEnd = rgArray(self, cache.holdEnd, noteCount + 1);
    GMLArray* notetime = rgArray(self, cache.notetime, maxIndex);
    GMLArray* notealive = rgArray(self, cache.notealive, maxIndex);
    GMLArray* notescore = rgArray(self, cache.notescore, maxIndex);
    GMLArray* noteend = rgArray(self, cache.noteend, maxIndex);
    GMLArray* notetype = rgArray(self, cache.notetype, maxIndex);
    if (noteColor == nullptr || hitTimer == nullptr || remtrackpos == nullptr || holdEnd == nullptr) return false;
    if (maxIndex > 0 && (notetime == nullptr || notealive == nullptr || notescore == nullptr || noteend == nullptr || notetype == nullptr)) return false;
    for (int32_t i = 0; i < maxIndex; i++) {
        GMLReal type = rgAt(notetype, i);
        if (!(type >= 0 && type < 3)) return false;
    }
    bool skipNotes = Chapter3_compare(ctx, instrument, 1) != 0 && Chapter3_compare(ctx, rgReal(rg, cache.songId), 0) == 0;
    GMLArray* timestamp = skipNotes ? rgArray(rg, cache.timestamp, 4) : nullptr;
    if (skipNotes && timestamp == nullptr) return false;
    if (skipNotes) {
        GMLReal solo = rgReal(rg, cache.soloDifficulty);
        if (!(solo >= -1 && solo < 4)) return false;
    }
    bool instrument0 = Chapter3_compare(ctx, instrument, 0) == 0;
    bool loopSong = RValue_toBool(Instance_getSelfVar(self, cache.loop));
    bool looper = (loopSong && (!instrument0 || Chapter3_compare(ctx, rgReal(self, cache.tutorial), 1) != 0));
    if (!looper && Chapter3_compare(ctx, rgReal(self, cache.chartEnd), rgReal(self, cache.trackLength)) > 0 &&
        Chapter3_compare(ctx, maxnote, 0) > 0) {
        if (notetime == nullptr || GMLArray_length1D(notetime) < 1) return false;
        looper = Chapter3_compare(ctx, rgAt(notetime, 0), rgReal(self, cache.chartStart)) < 0;
    }
    if (instrument0 && !vocals && rgArray(self, cache.noteHitScore, 2) == nullptr) return false;
    if (looper) {
        GMLArray* lastScore = rgArray(self, cache.lastScore, 5);
        if (lastScore == nullptr && maxIndex > 0) return false;
    }

    GMLReal speed = RValue_toReal(NativeScript_getArgument(ctx, 0));
    GMLReal centerx = RValue_toReal(NativeScript_getArgument(ctx, 1));
    GMLReal hitspeed = rgReal(rg, cache.pitch);
    if (Chapter3_compare(ctx, rgReal(rg, cache.loseCon), 2) == 0) hitspeed = 0;
    GMLReal brightness = rgReal(self, cache.brightness);
    ctx->currentArrayOwner = (void*)(intptr_t)RG_NOTECOL_OWNER;
    GMLReal flash = 0;
    if (Chapter3_compare(ctx, rgReal(self, cache.invc), 0) > 0) flash = rgDamageFlash(ctx, self);
    GMLReal notecol[3];
    for (int32_t k = 0; k < 3; k++) {
        notecol[k] = rgMerge(rgAt(noteColor, k), RG_RED, flash);
        notecol[k] = rgMerge(RG_BLACK, notecol[k], brightness);
    }
    GMLReal yellow = rgMerge(RG_BLACK, rgMerge(RG_YELLOW, RG_RED, flash), brightness);
    GMLReal gold = rgMerge(RG_BLACK, RG_GOLD, brightness);
    GMLReal orange = rgMerge(RG_BLACK, rgMerge(RG_ORANGE, RG_RED, flash), brightness);
    GMLReal white = rgMerge(RG_BLACK, rgMerge(RG_WHITE, RG_RED, flash), brightness);
    GMLReal gray = rgMerge(RG_BLACK, rgMerge(RG_GRAY, RG_RED, flash), brightness);
    GMLReal bottomy = rgReal(self, cache.bottomy);

    if (Chapter3_compare(ctx, instrument, 1) == 0) {
        rgSprite(ctx, cache.sprButton, 4, centerx - 20, bottomy, 1, 1, 0, notecol[0], 1);
        rgSprite(ctx, cache.sprButton, 4, centerx + 20, bottomy, 1, 1, 0, notecol[1], 1);
    }

    if (vocals) {
        rgColor(ctx, RG_BLACK);
        rgRect(ctx, centerx - 40, bottomy - 2, centerx + 40, bottomy + 2, false);
        rgColor(ctx, orange);
        rgRect(ctx, centerx - 40, bottomy - 1, centerx + 40, bottomy + 1, false);
        for (int32_t i = 0; i < 3; i++) {
            GMLReal timer = rgAt(hitTimer, i);
            GMLReal beam = GMLReal_pow(timer / 5, 2);
            if (Chapter3_compare(ctx, timer, 0) > 0) {
                rgSprite(ctx, cache.sprGradient, 1, (centerx - 30) + (30 * i), bottomy, beam * (GMLReal)0.75, 1, 0, gold, 1);
                rgSprite(ctx, cache.sprGradient, 2, (centerx - 30) + (30 * i), bottomy, beam * (GMLReal)0.75, 1, 0, white, 1);
                GMLReal cooldown = rgReal(self, cache.cooldown);
                if (Chapter3_compare(ctx, rgReal(self, cache.lastNote), i) != 0 && Chapter3_compare(ctx, cooldown, 1) > 0)
                    Instance_setSelfVar(self, cache.notex, RValue_makeReal(rgClamp(rgReal(self, cache.lastNote) - i, 0, 1) * 6));
                else if (Chapter3_compare(ctx, cooldown, 1) <= 0)
                    Instance_setSelfVar(self, cache.notex, RValue_makeReal(0));
                Instance_setSelfVar(self, cache.lastNote, RValue_makeReal(i));
                Instance_setSelfVar(self, cache.cooldown, RValue_makeReal(2));
            }
            rgSetArray(ctx, self, cache.noteHitTimer, i, RValue_makeReal(rgAt(hitTimer, i) - hitspeed), RG_HIT_TIMER_OWNER);
            hitTimer = rgArray(self, cache.noteHitTimer, laneCount);
        }
        GMLReal cooldown = rgReal(self, cache.cooldown);
        if (Chapter3_compare(ctx, cooldown, 0) > 0) {
            GMLReal arrow = Chapter3_compare(ctx, cooldown, 2) == 0 ? yellow : white;
            GMLReal notex = rgReal(self, cache.notex);
            rgSprite(ctx, cache.sprArrow, 0, (centerx - 30) + (30 * rgReal(self, cache.lastNote)) + notex, bottomy + 10, 1, 2, 180, arrow,
                rgClamp(cooldown, 0, 1));
            if (Chapter3_compare(ctx, notex, 0) != 0) {
                GMLReal moved = Chapter3_compare(ctx, notex, 0) > 0 ? (notex - 4 > 0 ? notex - 4 : 0) : (notex + 4 < 0 ? notex + 4 : 0);
                Instance_setSelfVar(self, cache.notex, RValue_makeReal(moved));
            }
            Instance_setSelfVar(self, cache.cooldown, RValue_makeReal(cooldown - (GMLReal)(1.0 / 15.0)));
        }
    } else {
        GMLArray* hitScore = instrument0 ? rgArray(self, cache.noteHitScore, 2) : nullptr;
        bool autoPlay = RValue_toBool(Instance_getSelfVar(self, cache.autoPlay));
        for (int32_t i = 0; i < 2; i++) {
            GMLReal timer = rgAt(hitTimer, i);
            if (Chapter3_compare(ctx, timer, 0) <= 0) continue;
            GMLReal beam = GMLReal_pow(timer / 5, 2);
            GMLReal ease = timer / 5;
            GMLReal col = white;
            bool cool = false;
            GMLReal side = (i * 2) - 1;
            GMLReal cenx = centerx + (20 * side);
            GMLReal score = 0;
            if (instrument0) {
                score = hitScore != nullptr ? rgAt(hitScore, i) : 0;
                cool = Chapter3_compare(ctx, score, 100) >= 0;
                col = cool ? gold : white;
            }
            if (Chapter3_compare(ctx, instrument, 1) == 0) {
                if (autoPlay) {
                    score = 100;
                    cool = true;
                    col = gold;
                }
                rgSprite(ctx, cache.sprButton, 3, cenx, bottomy, 1, 1, 0, white, timer / 5);
            }
            if (Chapter3_compare(ctx, rgReal(rg, cache.fame), 12000) >= 0 && Chapter3_compare(ctx, score, 0) > 0)
                rgSprite(ctx, cache.sprNoteHit, (1 - beam) * (GMLReal)2.9, cenx + (side * (1 - ease) * 2), bottomy, 2 - beam, 2 - beam, 0,
                    rgMerge(white, col, 1 - ease), ease);
            if (cool) {
                rgSprite(ctx, cache.sprGradient, 1, cenx, bottomy, beam, 1, 0, gold, 1);
                rgSprite(ctx, cache.sprGradient, 2, cenx, bottomy, beam, 1, 0, white, 1);
            } else {
                rgSprite(ctx, cache.sprGradient, 0, cenx, bottomy, beam, 1, 0, white, 1);
            }
            rgSetArray(ctx, self, cache.noteHitTimer, i, RValue_makeReal(rgAt(hitTimer, i) - hitspeed), RG_HIT_TIMER_OWNER);
            hitTimer = rgArray(self, cache.noteHitTimer, laneCount);
        }
    }

    bool paused = RValue_toBool(Instance_getSelfVar(self, cache.paused));
    if (!paused) {
        rgBool1(ctx, &cache.gpuSetBlendenable, false);
        rgColorWrite(ctx, false);
        rgAlpha(ctx, 0);
        rgMaskFill(ctx);
        rgAlpha(ctx, 1);
        rgRect(ctx, centerx - 40, bottomy + 50, centerx + 40, bottomy - 200, false);
        rgAlpha(ctx, 1);
        rgBool1(ctx, &cache.gpuSetBlendenable, true);
        rgColorWrite(ctx, true);
        RValue ext[] = { RValue_makeReal(7), RValue_makeReal(8) };
        Chapter3_callVoid(ctx, &cache.gpuSetBlendmodeExt, ext, 2);
        rgBool1(ctx, &cache.gpuSetAlphatestenable, true);
        RValue ref = RValue_makeReal(1);
        Chapter3_callVoid(ctx, &cache.gpuSetAlphatestref, &ref, 1);
    }

    GMLReal trackpos = rgReal(self, cache.trackpos);
    GMLReal trackLength = rgReal(self, cache.trackLength);
    bool hard = instrument0 && RValue_toBool(Instance_getSelfVar(self, cache.hardmode));
    GMLReal topy = rgReal(self, cache.camy) - 20;
    GMLReal fade = rgReal(self, cache.fade);
    bool loopcheck = false;
    GMLReal minnote0 = rgReal(self, cache.minnote) - 8;
    GMLReal notei = minnote0 > 0 ? minnote0 : 0;
    for (; Chapter3_compare(ctx, notei, maxnote) < 0; notei++) {
        int32_t index = (int32_t)notei;
        GMLReal ntime = rgAt(notetime, index);
        GMLReal nalive = rgAt(notealive, index);
        GMLReal nscore = rgAt(notescore, index);
        GMLReal nend = rgAt(noteend, index);
        if (skipNotes) {
            ntime = rgNoteskip(ctx, rg, timestamp, rgAt(notetime, index));
            if (Chapter3_compare(ctx, nend, 0) > 0) nend = rgNoteskip(ctx, rg, timestamp, nend);
        } else if (loopcheck) {
            ntime = rgNoteloop(ctx, self, rgAt(notetime, index));
            if (Chapter3_compare(ctx, ntime, trackLength / 2) > 0) {
                nalive = 1;
                nscore = 0;
            } else {
                nalive = 0;
                if (Chapter3_compare(ctx, notei, maxnote - 5) >= 0) {
                    GMLArray* lastScore = rgArray(self, cache.lastScore, 5);
                    nscore = rgAt(lastScore, (int32_t)(notei - (maxnote - 5)));
                }
            }
            if (Chapter3_compare(ctx, nend, 0) > 0) nend = rgNoteloop(ctx, self, nend);
        }
        GMLReal notey = (bottomy - (ntime * speed)) + (trackpos * speed);
        if (Chapter3_compare(ctx, notey, topy) < 0) {
            if (looper && !loopcheck && Chapter3_compare(ctx, trackpos, 4) < 0 && Chapter3_compare(ctx, maxnote, 9) > 0) {
                loopcheck = true;
                notei = maxnote - 9;
                continue;
            }
            break;
        }
        GMLReal minnote = rgReal(self, cache.minnote);
        if (Chapter3_compare(ctx, notei, minnote) >= 0 || Chapter3_compare(ctx, nscore, 0) <= 0 ||
            (loopcheck && nalive > (GMLReal)0.5)) {
            GMLReal endBuffer = trackpos - (GMLReal)0.12000000000000001;
            if (hard) endBuffer = trackpos - (GMLReal)0.08666666666666667;
            if (!loopcheck && Chapter3_compare(ctx, ntime, endBuffer) < 0) {
                if (Chapter3_compare(ctx, rgAt(notescore, index), 0) <= 0 && Chapter3_compare(ctx, rgAt(notealive, index), 1) == 0 &&
                    Chapter3_compare(ctx, fade, 1) == 0) {
                    Instance_setSelfVar(self, cache.missnotecon, RValue_makeReal(1));
                    if (instrument0) Instance_setSelfVar(self, cache.miss, Chapter3_increment(Instance_getSelfVar(self, cache.miss)));
                }
                rgSetArray(ctx, self, cache.notealive, index, RValue_makeInt32(0), RG_NOTEALIVE_OWNER);
                notealive = rgArray(self, cache.notealive, maxIndex);
                Instance_setSelfVar(self, cache.minnote, RValue_makeReal(notei + 1));
            }
            GMLReal type = rgAt(notetype, index);
            if (Chapter3_compare(ctx, nalive, 1) == 0)
                rgColor(ctx, notecol[(int32_t)type]);
            else
                rgColor(ctx, gray);
            if (Chapter3_compare(ctx, nscore, 100) >= 0)
                rgColor(ctx, yellow);
            else if (Chapter3_compare(ctx, nscore, 30) >= 0)
                rgColor(ctx, orange);
            if (Chapter3_compare(ctx, nalive, 1) == 0 || Chapter3_compare(ctx, nscore, 0) <= 0) {
                if (Chapter3_compare(ctx, nscore, 0) < 0 && Chapter3_compare(ctx, nend, 0) > 0 && Chapter3_compare(ctx, nalive, 0) == 0) {
                    ntime -= rgAt(notescore, index);
                    notey = (bottomy - (ntime * speed)) + (trackpos * speed);
                    nscore = 0;
                }
                rgDrawNote(ctx, instrument, paused, centerx, notey, type);
                if (Chapter3_compare(ctx, nend, 0) > 0) {
                    GMLReal length = (nend - ntime) * speed;
                    rgDrawNoteLong(ctx, instrument, brightness, centerx, notey, type, length, false);
                }
            }
        }
        if (looper && !loopcheck && Chapter3_compare(ctx, notei + 1, maxnote) == 0 && Chapter3_compare(ctx, trackpos, trackLength - 4) > 0) {
            notei = -1;
            loopcheck = true;
        }
    }

    for (int32_t i = 0; i <= noteCount; i++) {
        GMLReal holdEndValue = rgAt(holdEnd, i);
        if (Chapter3_compare(ctx, holdEndValue, 0) > 0) {
            GMLReal noteEnd = (holdEndValue - trackpos) * speed;
            rgColor(ctx, orange);
            rgDrawNoteLong(ctx, instrument, brightness, centerx, bottomy, i, noteEnd, true);
            rgColor(ctx, yellow);
            rgDrawNote(ctx, instrument, paused, centerx, bottomy, i);
        }
    }

    if (!paused) {
        RValue ref = RValue_makeReal(0);
        Chapter3_callVoid(ctx, &cache.gpuSetAlphatestref, &ref, 1);
        rgBool1(ctx, &cache.gpuSetAlphatestenable, false);
        rgBlend(ctx, 0);
        rgBool1(ctx, &cache.gpuSetBlendenable, false);
        rgColorWrite(ctx, false);
        rgMaskFill(ctx);
        rgBool1(ctx, &cache.gpuSetBlendenable, true);
        rgColorWrite(ctx, true);
    }
    *outResult = rgResult(ctx);
    return true;
}

static bool noteskipScript(VMContext* ctx, RValue* outResult) {
    Runner* runner = ctx->runner;
    if (cache.rhythmgame < 0 || arrlen(runner->instancesByObject[cache.rhythmgame]) != 1) return false;
    Instance* rg = Chapter3_resolveInstance(runner, RValue_makeReal(cache.rhythmgame));
    if (rg == nullptr) return false;
    RValue arg = NativeScript_getArgument(ctx, 0);
    GMLArray* timestamp = rgArray(rg, cache.timestamp, 4);
    GMLReal solo = rgReal(rg, cache.soloDifficulty);
    if (!rgNumeric(arg) || timestamp == nullptr || !(solo >= -1 && solo < 4)) return false;
    bool modified = false;
    GMLReal after = rgNoteskipEx(ctx, rg, timestamp, RValue_toReal(arg), &modified);
    *outResult = modified ? RValue_makeReal(after) : arg;
    return true;
}

static int32_t rgFindFont(VMContext* ctx, const char* name) {
    for (uint32_t i = 0; i < ctx->dataWin->font.count; i++) {
        const char* fontName = ctx->dataWin->font.fonts[i].name;
        if (fontName != nullptr && strcmp(fontName, name) == 0) return (int32_t)i;
    }
    return -1;
}

void NativeChapter3RhythmgameDraw_register(VMContext* ctx) {
    cache.rhythmgame = Chapter3_findObject(ctx, "obj_rhythmgame");
    cache.sprButton = Chapter3_findSprite(ctx, "spr_rhythmgame_button");
    cache.sprGradient = Chapter3_findSprite(ctx, "spr_whitegradientdown_rhythm");
    cache.sprArrow = Chapter3_findSprite(ctx, "spr_custommenu_arrow");
    cache.sprNoteHit = Chapter3_findSprite(ctx, "spr_rhythmgame_note_hit");
    cache.sprHeldnote = Chapter3_findSprite(ctx, "spr_rhythmgame_heldnote");
    cache.sprNote = Chapter3_findSprite(ctx, "spr_rhythmgame_note");
    cache.sprNameKris = Chapter3_findSprite(ctx, "spr_bnamekris");
    cache.sprNameSusie = Chapter3_findSprite(ctx, "spr_bnamesusie");
    cache.sprNameRalsei = Chapter3_findSprite(ctx, "spr_bnameralsei");
    cache.sprJaNameKris = Chapter3_findSprite(ctx, "spr_ja_bnamekris");
    cache.sprJaNameSusie = Chapter3_findSprite(ctx, "spr_ja_bnamesusie");
    cache.sprJaNameRalsei = Chapter3_findSprite(ctx, "spr_ja_bnameralsei");
    cache.fntMain = rgFindFont(ctx, "fnt_main");
    if (cache.rhythmgame < 0 || cache.sprButton < 0 || cache.sprGradient < 0 || cache.sprArrow < 0 || cache.sprNoteHit < 0 ||
        cache.sprHeldnote < 0 || cache.sprNote < 0 || cache.sprNameKris < 0 || cache.sprNameSusie < 0 || cache.sprNameRalsei < 0 ||
        cache.sprJaNameKris < 0 || cache.sprJaNameSusie < 0 || cache.sprJaNameRalsei < 0) return;
    if (!NativeChapter3Ossafe_bind(ctx) ||
        !Chapter3_bindBuiltin(ctx, &cache.drawSetColor, "draw_set_color") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawGetColor, "draw_get_color") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawSetAlpha, "draw_set_alpha") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawSpriteExt, "draw_sprite_ext") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawLine, "draw_line") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetBlendmode, "gpu_set_blendmode") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetBlendenable, "gpu_set_blendenable") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetColorwriteenable, "gpu_set_colorwriteenable") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetBlendmodeExt, "gpu_set_blendmode_ext") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetAlphatestenable, "gpu_set_alphatestenable") ||
        !Chapter3_bindBuiltin(ctx, &cache.gpuSetAlphatestref, "gpu_set_alphatestref") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawSetHalign, "draw_set_halign") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawSetFont, "draw_set_font") ||
        !Chapter3_bindBuiltin(ctx, &cache.drawTextTransformedColor, "draw_text_transformed_color")) return;
    VM_registerNativeScript(ctx, "gml_Script_scr_rhythmgame_draw_backing", drawBacking);
    VM_registerNativeScript(ctx, "gml_Script_scr_rhythmgame_draw_border", drawBorder);
    VM_registerNativeScript(ctx, "gml_Script_scr_rhythmgame_draw_combo", drawCombo);
    VM_registerNativeScript(ctx, "gml_Script_scr_rhythmgame_draw_chart", drawChart);
    VM_registerNativeScript(ctx, "gml_Script_scr_rhythmgame_noteskip", noteskipScript);
    cache.fade = NativeScript_getSelfVarID(ctx, "fade");
    cache.brightness = NativeScript_getSelfVarID(ctx, "brightness");
    cache.invc = NativeScript_getSelfVarID(ctx, "invc");
    cache.hurtFlash = NativeScript_getSelfVarID(ctx, "hurt_flash");
    cache.bottomy = NativeScript_getSelfVarID(ctx, "bottomy");
    cache.notespacing = NativeScript_getSelfVarID(ctx, "notespacing");
    cache.trackpos = NativeScript_getSelfVarID(ctx, "trackpos");
    cache.startoffset = NativeScript_getSelfVarID(ctx, "startoffset");
    cache.meter = NativeScript_getSelfVarID(ctx, "meter");
    cache.noteColor = NativeScript_getSelfVarID(ctx, "note_color");
    cache.instrument = NativeScript_getSelfVarID(ctx, "instrument");
    cache.noteHitTimer = NativeScript_getSelfVarID(ctx, "note_hit_timer");
    cache.noteHitScore = NativeScript_getSelfVarID(ctx, "note_hit_score");
    cache.autoPlay = NativeScript_getSelfVarID(ctx, "auto_play");
    cache.lastNote = NativeScript_getSelfVarID(ctx, "last_note");
    cache.cooldown = NativeScript_getSelfVarID(ctx, "cooldown");
    cache.notex = NativeScript_getSelfVarID(ctx, "notex");
    cache.paused = NativeScript_getSelfVarID(ctx, "paused");
    cache.loop = NativeScript_getSelfVarID(ctx, "loop");
    cache.tutorial = NativeScript_getSelfVarID(ctx, "tutorial");
    cache.chartEnd = NativeScript_getSelfVarID(ctx, "chart_end");
    cache.trackLength = NativeScript_getSelfVarID(ctx, "track_length");
    cache.maxnote = NativeScript_getSelfVarID(ctx, "maxnote");
    cache.notetime = NativeScript_getSelfVarID(ctx, "notetime");
    cache.notealive = NativeScript_getSelfVarID(ctx, "notealive");
    cache.notescore = NativeScript_getSelfVarID(ctx, "notescore");
    cache.noteend = NativeScript_getSelfVarID(ctx, "noteend");
    cache.notetype = NativeScript_getSelfVarID(ctx, "notetype");
    cache.chartStart = NativeScript_getSelfVarID(ctx, "chart_start");
    cache.remtrackpos = NativeScript_getSelfVarID(ctx, "remtrackpos");
    cache.minnote = NativeScript_getSelfVarID(ctx, "minnote");
    cache.hardmode = NativeScript_getSelfVarID(ctx, "hardmode");
    cache.camy = NativeScript_getSelfVarID(ctx, "camy");
    cache.missnotecon = NativeScript_getSelfVarID(ctx, "missnotecon");
    cache.miss = NativeScript_getSelfVarID(ctx, "miss");
    cache.lastScore = NativeScript_getSelfVarID(ctx, "last_score");
    cache.holdEnd = NativeScript_getSelfVarID(ctx, "hold_end");
    cache.bpm = NativeScript_getSelfVarID(ctx, "bpm");
    cache.combo = NativeScript_getSelfVarID(ctx, "combo");
    cache.pitch = NativeScript_getSelfVarID(ctx, "pitch");
    cache.loseCon = NativeScript_getSelfVarID(ctx, "lose_con");
    cache.songId = NativeScript_getSelfVarID(ctx, "song_id");
    cache.fame = NativeScript_getSelfVarID(ctx, "fame");
    cache.soloDifficulty = NativeScript_getSelfVarID(ctx, "solo_difficulty");
    cache.timestamp = NativeScript_getSelfVarID(ctx, "timestamp");
    cache.lang = NativeScript_getGlobalVarID(ctx, "lang");
}
