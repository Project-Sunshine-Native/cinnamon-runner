#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "chapter3_native_common.h"

#include "gml_array.h"
#include "int_rvalue_hashmap.h"

enum {
    CHART_REMTRACKPOS_OWNER = 165714,
    CHART_TARGETNOTE_OWNER = 171354,
    CHART_PRESSEDTIMER_OWNER = 171315,
    CHART_BUFFER_OWNER = 169090,
    CHART_HOLD_END_OWNER = 165742,
    CHART_HOLD_START_OWNER = 171316,
    CHART_HIT_TIMER_OWNER = 165689,
    CHART_NOTESCORE_OWNER = 165723,
    CHART_NOTEALIVE_OWNER = 165721,
};

static struct {
    int32_t rhythmgameObject, snare;
    int32_t sprDrumPlay, sprDrumPlayRight, sprDrumPlayMid, sprDrumsticks, sprDrumsticks2;
    int32_t loadsong, playtimer, trackpos, remtrackpos, minnote, maxnote, notetime, autoPlay, targetnote;
    int32_t pressedtimer, buffer, holdScore, con, instrument, masher, rhythmgame, mashHit, mashSpeed;
    int32_t hurtFlash, invc, fade, i, missTimer, missnotecon, performer, holdEnd, holdStart, meter;
    int32_t scoreScale, combo, noteHitTimer, notetype, notealive, notescore, noteend, tennaBoss, noteStreak;
    int32_t songInitialized, pitch, fame, fixedPenalty, songId, totalScore, totalFame, maxFame, freeplay;
    int32_t idle, mid;
    Chapter3Builtin irandom, variableInstanceExists;
    NativeCallBinding sndPlayX;
} cache;

static bool chartNumeric(RValue value) {
    return value.type == RVALUE_REAL || value.type == RVALUE_INT32;
}

static RValue chartAdd(RValue a, RValue b) {
    if (a.type == RVALUE_INT32 && b.type == RVALUE_INT32) return RValue_makeInt32((int32_t)((uint32_t)a.int32 + (uint32_t)b.int32));
    return RValue_makeReal(RValue_toReal(a) + RValue_toReal(b));
}

static RValue chartSub(RValue a, RValue b) {
    if (a.type == RVALUE_INT32 && b.type == RVALUE_INT32) return RValue_makeInt32((int32_t)((uint32_t)a.int32 - (uint32_t)b.int32));
    return RValue_makeReal(RValue_toReal(a) - RValue_toReal(b));
}

static GMLArray* chartArray(Instance* inst, int32_t id, int32_t minLength) {
    RValue value = Instance_getSelfVar(inst, id);
    if (value.type != RVALUE_ARRAY || value.array == nullptr) return nullptr;
    return GMLArray_length1D(value.array) >= minLength ? value.array : nullptr;
}

static RValue chartAt(Instance* inst, int32_t id, int32_t index) {
    RValue value = Instance_getSelfVar(inst, id);
    return GMLArray_get(value.array, index);
}

static GMLReal chartAtReal(Instance* inst, int32_t id, int32_t index) {
    return RValue_toReal(chartAt(inst, id, index));
}

static void chartSet(VMContext* ctx, Instance* inst, int32_t id, int32_t index, RValue value, intptr_t owner) {
    ctx->currentArrayOwner = (void*)owner;
    RValue* slot = IntRValueHashMap_getOrInsertUndefined(&inst->selfVars, id);
    VM_setArrayElement(ctx, slot, index, value);
}

static int chartCmp(VMContext* ctx, GMLReal a, GMLReal b) {
    return Chapter3_compare(ctx, a, b);
}

static Instance* chartInstanceOf(VMContext* ctx, RValue value) {
    if (!chartNumeric(value)) return nullptr;
    int32_t id = RValue_toInt32(value);
    if (id < (int32_t)ctx->runner->dataWin->objt.count) return nullptr;
    Instance* inst = hmget(ctx->runner->instancesById, id);
    return inst != nullptr && inst->active ? inst : nullptr;
}

static bool chartTargetValid(VMContext* ctx, RValue value) {
    if (!chartNumeric(value)) return false;
    int32_t id = RValue_toInt32(value);
    return id >= (int32_t)ctx->runner->dataWin->objt.count || id == -4;
}

static void chartPerformerSprite(VMContext* ctx, Instance* self, GMLReal sprite) {
    Instance* performer = chartInstanceOf(ctx, Instance_getSelfVar(self, cache.performer));
    if (performer != nullptr) Chapter3_setBuiltin(ctx, performer, BUILTIN_VAR_SPRITE_INDEX, "sprite_index", sprite);
}

static void chartPerformerSpriteFrom(VMContext* ctx, Instance* self, int32_t varId) {
    Instance* performer = chartInstanceOf(ctx, Instance_getSelfVar(self, cache.performer));
    if (performer == nullptr) return;
    RValue value = Instance_getSelfVar(performer, varId);
    VMBuiltins_setVariable(ctx, performer, BUILTIN_VAR_SPRITE_INDEX, "sprite_index", RValue_makeIndependent(value), -1);
}

static void chartPerformerEvent(VMContext* ctx, Instance* self) {
    Instance* performer = chartInstanceOf(ctx, Instance_getSelfVar(self, cache.performer));
    if (performer != nullptr)
        Runner_executeEventFromObject(ctx->runner, performer, self, performer->objectIndex, EVENT_OTHER, OTHER_USER0);
}

static GMLReal chartMoveTowards(VMContext* ctx, GMLReal a, GMLReal b, GMLReal step, bool* same) {
    *same = false;
    if (chartCmp(ctx, a, b) == 0) {
        *same = true;
        return a;
    }
    if (chartCmp(ctx, a, b) > 0) return (a - step) > b ? a - step : b;
    return b > (a + step) ? a + step : b;
}

static bool chartStep(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    if (self == nullptr) return false;
    Runner* runner = ctx->runner;
    if (cache.rhythmgameObject < 0 || arrlen(runner->instancesByObject[cache.rhythmgameObject]) != 1) return false;
    Instance* obj = Chapter3_resolveInstance(runner, RValue_makeReal(cache.rhythmgameObject));
    if (obj == nullptr) return false;
    bool initialized = RValue_toBool(Instance_getSelfVar(obj, cache.songInitialized));

    if (initialized) {
        RValue maxnoteValue = Instance_getSelfVar(self, cache.maxnote);
        RValue minnoteValue = Instance_getSelfVar(self, cache.minnote);
        if (!chartNumeric(maxnoteValue) || !chartNumeric(minnoteValue)) return false;
        GMLReal maxnote = RValue_toReal(maxnoteValue);
        int32_t maxIndex = maxnote > 0 ? (int32_t)GMLReal_ceil(maxnote) : 0;
        if (chartArray(self, cache.remtrackpos, 4) == nullptr) return false;
        if (chartArray(self, cache.pressedtimer, 3) == nullptr || chartArray(self, cache.buffer, 3) == nullptr ||
            chartArray(self, cache.holdEnd, 3) == nullptr || chartArray(self, cache.holdStart, 3) == nullptr ||
            chartArray(self, cache.noteHitTimer, 3) == nullptr) return false;
        if (maxIndex > 0 && (chartArray(self, cache.notetime, maxIndex) == nullptr || chartArray(self, cache.notetype, maxIndex) == nullptr ||
            chartArray(self, cache.notealive, maxIndex) == nullptr || chartArray(self, cache.notescore, maxIndex) == nullptr ||
            chartArray(self, cache.noteend, maxIndex) == nullptr)) return false;
        if (RValue_toReal(minnoteValue) < 0) return false;
        const int32_t scalars[] = { cache.masher, cache.hurtFlash, cache.invc, cache.fade, cache.scoreScale, cache.combo,
            cache.noteStreak, cache.con, cache.mashHit };
        for (size_t k = 0; k < sizeof(scalars) / sizeof(scalars[0]); k++) {
            if (!chartNumeric(Instance_getSelfVar(self, scalars[k]))) return false;
        }
        RValue rgValue = Instance_getSelfVar(self, cache.rhythmgame);
        Instance* rg = chartInstanceOf(ctx, rgValue);
        if (rg == nullptr) return false;
        if (!chartNumeric(Instance_getSelfVar(rg, cache.totalScore)) || !chartNumeric(Instance_getSelfVar(rg, cache.totalFame)) ||
            !chartNumeric(Instance_getSelfVar(rg, cache.fame)) || !chartNumeric(Instance_getSelfVar(rg, cache.pitch))) return false;
        if (!chartTargetValid(ctx, Instance_getSelfVar(self, cache.performer)) &&
            IntRValueHashMap_contains(&self->selfVars, cache.performer)) return false;
    }

    if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(self, cache.loadsong)), 1) == 0) {
        Instance_setSelfVar(self, cache.loadsong, RValue_makeReal(2));
        Instance_setSelfVar(self, cache.playtimer, RValue_makeReal(0));
    }
    if (!initialized) {
        *outResult = RValue_makeUndefined();
        return true;
    }

    Instance* rg = chartInstanceOf(ctx, Instance_getSelfVar(self, cache.rhythmgame));
    Instance_setSelfVar(self, cache.trackpos, Instance_getSelfVar(obj, cache.trackpos));
    GMLReal trackpos = RValue_toReal(Instance_getSelfVar(self, cache.trackpos));
    GMLReal r0 = chartAtReal(self, cache.remtrackpos, 0);
    GMLReal r1 = chartAtReal(self, cache.remtrackpos, 1);
    GMLReal r2 = chartAtReal(self, cache.remtrackpos, 2);
    GMLReal average = ((trackpos - r0) + (r0 - r1) + (r1 - r2)) / 3;
    for (int32_t k = 4; k >= 1; k--) {
        RValue previous = RValue_makeIndependent(chartAt(self, cache.remtrackpos, k - 1));
        chartSet(ctx, self, cache.remtrackpos, k, previous, CHART_REMTRACKPOS_OWNER);
        RValue_free(&previous);
    }
    RValue trackposValue = RValue_makeIndependent(Instance_getSelfVar(self, cache.trackpos));
    chartSet(ctx, self, cache.remtrackpos, 0, trackposValue, CHART_REMTRACKPOS_OWNER);
    RValue_free(&trackposValue);

    GMLReal maxnote = RValue_toReal(Instance_getSelfVar(self, cache.maxnote));
    bool autoPlay = RValue_toBool(Instance_getSelfVar(self, cache.autoPlay));
    bool autoPlayOne = chartCmp(ctx, RValue_toReal(Instance_getSelfVar(self, cache.autoPlay)), 1) == 0;
    GMLReal notecheckmax = -1;
    RValue notecheck = Instance_getSelfVar(self, cache.minnote);
    bool foundnotes = false;
    while (chartCmp(ctx, RValue_toReal(notecheck), maxnote) < 0) {
        notecheckmax++;
        GMLReal ntime = chartAtReal(self, cache.notetime, RValue_toInt32(notecheck));
        if (chartCmp(ctx, GMLReal_fabs(ntime - trackpos), (GMLReal)0.12) < 0 ||
            (autoPlayOne && chartCmp(ctx, ntime - trackpos, 0) < 0)) {
            foundnotes = true;
            chartSet(ctx, self, cache.targetnote, (int32_t)notecheckmax, notecheck, CHART_TARGETNOTE_OWNER);
            notecheck = Chapter3_increment(notecheck);
        } else {
            notecheckmax--;
            break;
        }
    }

    for (int32_t k = 0; k < 2; k++)
        chartSet(ctx, self, cache.pressedtimer, k, Chapter3_increment(chartAt(self, cache.pressedtimer, k)), CHART_PRESSEDTIMER_OWNER);
    for (int32_t k = 0; k < 2; k++)
        chartSet(ctx, self, cache.buffer, k, chartSub(chartAt(self, cache.buffer, k), RValue_makeInt32(1)), CHART_BUFFER_OWNER);
    Instance_setSelfVar(self, cache.holdScore, RValue_makeReal(0));

    GMLReal instrument = RValue_toReal(Instance_getSelfVar(self, cache.instrument));
    if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(self, cache.con)), 0) >= 0 && chartCmp(ctx, instrument, 1) == 0) {
        Instance_setSelfVar(self, cache.masher, chartSub(Instance_getSelfVar(self, cache.masher), Instance_getSelfVar(rg, cache.pitch)));
        if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(self, cache.masher)), 0) <= 0) {
            RValue con = Instance_getSelfVar(self, cache.con);
            GMLReal conReal = RValue_toReal(con);
            if (chartCmp(ctx, conReal, 3) < 0) {
                Instance_setSelfVar(self, cache.mashHit, con);
            } else if (chartCmp(ctx, conReal, 5) == 0) {
                Instance_setSelfVar(self, cache.mashHit, RValue_makeReal(0));
                Instance_setSelfVar(self, cache.con, RValue_makeReal(6));
            } else if (chartCmp(ctx, conReal, 6) == 0) {
                Instance_setSelfVar(self, cache.mashHit, RValue_makeReal(1));
                Instance_setSelfVar(self, cache.con, RValue_makeReal(5));
            } else if (chartCmp(ctx, conReal, 7) == 0) {
                RValue arg = RValue_makeInt32(2);
                Instance_setSelfVar(self, cache.mashHit, Chapter3_call(ctx, &cache.irandom, &arg, 1));
            } else if (chartCmp(ctx, conReal, 8) >= 0) {
                Instance_setSelfVar(self, cache.mashHit, chartSub(con, RValue_makeInt32(5)));
            }
            Instance_setSelfVar(self, cache.masher, Instance_getSelfVar(self, cache.mashSpeed));
        }
    }
    if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(self, cache.hurtFlash)), 0) > 0)
        Instance_setSelfVar(self, cache.hurtFlash, chartSub(Instance_getSelfVar(self, cache.hurtFlash), RValue_makeInt32(1)));
    Instance_setSelfVar(self, cache.invc, chartSub(Instance_getSelfVar(self, cache.invc), RValue_makeInt32(1)));
    GMLReal fade = RValue_toReal(Instance_getSelfVar(self, cache.fade));
    if (chartCmp(ctx, fade, 0) > 0 && chartCmp(ctx, fade, 1) < 0)
        Instance_setSelfVar(self, cache.fade, RValue_makeReal(fade - (GMLReal)0.02));

    GMLReal roomSpeed = Chapter3_getBuiltin(ctx, self, BUILTIN_VAR_ROOM_SPEED, "room_speed");
    GMLReal meter = RValue_toReal(Instance_getSelfVar(self, cache.meter));
    Instance_setSelfVar(self, cache.i, RValue_makeReal(0));
    while (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(self, cache.i)), 3) < 0) {
        GMLReal iReal = RValue_toReal(Instance_getSelfVar(self, cache.i));
        int32_t lane = (int32_t)iReal;
        bool checkpress = false;
        bool holdpress = false;
        fade = RValue_toReal(Instance_getSelfVar(self, cache.fade));
        autoPlay = RValue_toBool(Instance_getSelfVar(self, cache.autoPlay));
        if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(self, cache.mashHit)), iReal) == 0 && !autoPlay) {
            if (chartCmp(ctx, fade, 0) > 0) {
                Instance_setSelfVar(self, cache.missTimer, RValue_makeReal(10));
                if (chartCmp(ctx, fade, 1) == 0) {
                    Instance_setSelfVar(obj, cache.missnotecon, RValue_makeReal(1));
                    if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(obj, cache.fame)), 3000) > 0)
                        Instance_setSelfVar(obj, cache.fixedPenalty, RValue_makeReal(200));
                    else if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(obj, cache.songId)), 1) == 0)
                        Instance_setSelfVar(obj, cache.fixedPenalty, RValue_makeReal(100));
                    else
                        Instance_setSelfVar(obj, cache.fixedPenalty, RValue_makeReal(-1));
                    Instance_setSelfVar(self, cache.missnotecon, RValue_makeReal(1));
                }
                if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(obj, cache.songId)), 1) != 0) {
                    GMLReal volume = fade;
                    if (0 > volume) volume = 0;
                    if (volume > 1) volume = 1;
                    RValue args[] = { RValue_makeReal(cache.snare), RValue_makeReal(volume), Instance_getSelfVar(rg, cache.pitch) };
                    RValue result = NativeScript_call(ctx, &cache.sndPlayX, "gml_Script_snd_play_x", args, 3);
                    RValue_free(&result);
                }
            }
            checkpress = true;
            RValue existsArgs[] = { RValue_makeReal(self->instanceId), RValue_makeString("performer") };
            if (RValue_toBool(Chapter3_call(ctx, &cache.variableInstanceExists, existsArgs, 2))) {
                GMLReal mashHit = RValue_toReal(Instance_getSelfVar(self, cache.mashHit));
                if (chartCmp(ctx, mashHit, 0) == 0) chartPerformerSprite(ctx, self, cache.sprDrumPlay);
                if (chartCmp(ctx, mashHit, 1) == 0) chartPerformerSprite(ctx, self, cache.sprDrumPlayRight);
                if (chartCmp(ctx, mashHit, 2) == 0) chartPerformerSprite(ctx, self, cache.sprDrumPlayMid);
                if (chartCmp(ctx, mashHit, 3) == 0) chartPerformerSprite(ctx, self, cache.sprDrumsticks);
                if (chartCmp(ctx, mashHit, 4) == 0) chartPerformerSprite(ctx, self, cache.sprDrumsticks2);
                chartPerformerEvent(ctx, self);
            }
            Instance_setSelfVar(self, cache.mashHit, RValue_makeReal(-1));
        }

        GMLReal holdEnd = chartAtReal(self, cache.holdEnd, lane);
        if (chartCmp(ctx, holdEnd, 0) > 0) {
            trackpos = RValue_toReal(Instance_getSelfVar(self, cache.trackpos));
            GMLReal holdStart = chartAtReal(self, cache.holdStart, lane);
            if (chartCmp(ctx, holdEnd, trackpos) < 0 || (!holdpress && !autoPlay)) {
                if (chartCmp(ctx, trackpos, holdStart) >= 0) {
                    GMLReal lower = holdEnd > trackpos ? trackpos : holdEnd;
                    GMLReal chain = (GMLReal_floor(((lower - holdStart) / meter) * 40) * 10) + 50;
                    Instance_setSelfVar(rg, cache.totalScore, chartAdd(Instance_getSelfVar(rg, cache.totalScore), RValue_makeReal(chain)));
                    Instance_setSelfVar(self, cache.scoreScale, RValue_makeReal(4));
                    Instance_setSelfVar(rg, cache.totalFame, chartAdd(Instance_getSelfVar(rg, cache.totalFame), RValue_makeReal(chain)));
                    if (chartCmp(ctx, instrument, 2) == 0) chartPerformerSpriteFrom(ctx, self, cache.idle);
                    if (chartCmp(ctx, fade, 1) == 0) {
                        if (chartCmp(ctx, instrument, 2) == 0) {
                            GMLReal increase = (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(rg, cache.songId)), 0) == 0 &&
                                chartCmp(ctx, RValue_toReal(Instance_getSelfVar(rg, cache.trackpos)), (GMLReal)37.56) < 0) ? 100 : 0;
                            bool same = false;
                            GMLReal moved = chartMoveTowards(ctx, RValue_toReal(Instance_getSelfVar(rg, cache.fame)),
                                RValue_toReal(Instance_getSelfVar(rg, cache.maxFame)), increase, &same);
                            if (!same) Instance_setSelfVar(rg, cache.fame, RValue_makeReal(moved));
                        }
                        Instance_setSelfVar(self, cache.combo, Chapter3_increment(Instance_getSelfVar(self, cache.combo)));
                    }
                }
                chartSet(ctx, self, cache.holdEnd, lane, RValue_makeInt32(0), CHART_HOLD_END_OWNER);
            } else if (chartCmp(ctx, trackpos, holdStart) >= 0) {
                RValue scale = Instance_getSelfVar(self, cache.scoreScale);
                if (chartCmp(ctx, RValue_toReal(scale), (GMLReal)2.5) < 0)
                    Instance_setSelfVar(self, cache.scoreScale, RValue_makeReal(RValue_toReal(scale) + (GMLReal)0.4));
                if (chartCmp(ctx, chartAtReal(self, cache.noteHitTimer, lane), 1) <= 0)
                    chartSet(ctx, self, cache.noteHitTimer, lane, RValue_makeInt32(3), CHART_HIT_TIMER_OWNER);
            }
        }

        if (checkpress && chartCmp(ctx, chartAtReal(self, cache.buffer, lane), 0) <= 0) {
            chartSet(ctx, self, cache.noteHitTimer, lane, RValue_makeInt32(5), CHART_HIT_TIMER_OWNER);
            chartSet(ctx, self, cache.pressedtimer, lane, RValue_makeInt32(0), CHART_PRESSEDTIMER_OWNER);
            chartSet(ctx, self, cache.buffer, lane, RValue_makeInt32(2), CHART_BUFFER_OWNER);
        }

        fade = RValue_toReal(Instance_getSelfVar(self, cache.fade));
        if ((chartCmp(ctx, chartAtReal(self, cache.pressedtimer, lane), roomSpeed / 10) < 0 || autoPlay) && foundnotes &&
            chartCmp(ctx, fade, 1) == 0) {
            for (GMLReal notei = 0; chartCmp(ctx, notei, notecheckmax) <= 0; notei++) {
                int32_t target = RValue_toInt32(chartAt(self, cache.targetnote, (int32_t)notei));
                if (chartCmp(ctx, chartAtReal(self, cache.notetype, target), iReal) != 0 ||
                    chartCmp(ctx, chartAtReal(self, cache.notealive, target), 1) != 0) continue;
                trackpos = RValue_toReal(Instance_getSelfVar(self, cache.trackpos));
                GMLReal leniency = (GMLReal)1.6;
                GMLReal ntime = chartAtReal(self, cache.notetime, target);
                if (autoPlay) {
                    if (chartCmp(ctx, ntime, trackpos + average) <= 0) {
                        chartSet(ctx, self, cache.notescore, target, RValue_makeInt32(100), CHART_NOTESCORE_OWNER);
                        if (chartCmp(ctx, instrument, 2) == 0) chartPerformerSpriteFrom(ctx, self, cache.mid);
                        if (chartCmp(ctx, instrument, 1) == 0) {
                            bool tenna = RValue_toBool(Instance_getSelfVar(self, cache.tennaBoss));
                            if (!tenna) {
                                Instance* first = Chapter3_resolveInstance(runner, RValue_makeReal(cache.rhythmgameObject));
                                tenna = first != nullptr && RValue_toBool(Instance_getSelfVar(first, cache.freeplay));
                            }
                            if (tenna) {
                                if (chartCmp(ctx, iReal, 0) == 0) chartPerformerSprite(ctx, self, cache.sprDrumPlayMid);
                                if (chartCmp(ctx, iReal, 1) == 0) chartPerformerSprite(ctx, self, cache.sprDrumPlay);
                            }
                            chartPerformerEvent(ctx, self);
                        }
                    } else {
                        break;
                    }
                } else if (chartCmp(ctx, GMLReal_fabs(ntime - trackpos), average * leniency) < 0) {
                    chartSet(ctx, self, cache.notescore, target, RValue_makeInt32(100), CHART_NOTESCORE_OWNER);
                } else if (chartCmp(ctx, GMLReal_fabs(ntime - trackpos), average * leniency * (GMLReal)1.5) < 0) {
                    chartSet(ctx, self, cache.notescore, target, RValue_makeInt32(60), CHART_NOTESCORE_OWNER);
                } else {
                    chartSet(ctx, self, cache.notescore, target, RValue_makeInt32(40), CHART_NOTESCORE_OWNER);
                }
                RValue noteScore = chartAt(self, cache.notescore, target);
                Instance_setSelfVar(rg, cache.totalScore, chartAdd(Instance_getSelfVar(rg, cache.totalScore), noteScore));
                noteScore = chartAt(self, cache.notescore, target);
                Instance_setSelfVar(rg, cache.totalFame, chartAdd(Instance_getSelfVar(rg, cache.totalFame), noteScore));
                GMLReal scoreValue = chartAtReal(self, cache.notescore, target);
                GMLReal scale = RValue_toReal(Instance_getSelfVar(self, cache.scoreScale)) + (scoreValue / 100);
                Instance_setSelfVar(self, cache.scoreScale, RValue_makeReal(scale > 4 ? 4 : scale));
                if (chartCmp(ctx, scoreValue, 40) >= 0 && chartCmp(ctx, chartAtReal(self, cache.noteend, target), 0) > 0) {
                    RValue start = RValue_makeIndependent(chartAt(self, cache.notetime, target));
                    chartSet(ctx, self, cache.holdStart, lane, start, CHART_HOLD_START_OWNER);
                    RValue_free(&start);
                    RValue end = RValue_makeIndependent(chartAt(self, cache.noteend, target));
                    chartSet(ctx, self, cache.holdEnd, lane, end, CHART_HOLD_END_OWNER);
                    RValue_free(&end);
                } else if (chartCmp(ctx, scoreValue, 40) >= 0) {
                    if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(self, cache.fade)), 1) == 0)
                        Instance_setSelfVar(self, cache.combo, Chapter3_increment(Instance_getSelfVar(self, cache.combo)));
                }
                if (chartCmp(ctx, scoreValue, 0) > 0) {
                    if (autoPlay) {
                        if (chartCmp(ctx, instrument, 2) == 0) {
                            chartSet(ctx, self, cache.noteHitTimer, 0, RValue_makeInt32(0), CHART_HIT_TIMER_OWNER);
                            chartSet(ctx, self, cache.noteHitTimer, 1, RValue_makeInt32(0), CHART_HIT_TIMER_OWNER);
                            chartSet(ctx, self, cache.noteHitTimer, 2, RValue_makeInt32(0), CHART_HIT_TIMER_OWNER);
                            chartSet(ctx, self, cache.noteHitTimer, lane, RValue_makeInt32(3), CHART_HIT_TIMER_OWNER);
                        }
                        chartSet(ctx, self, cache.noteHitTimer, lane, RValue_makeInt32(5), CHART_HIT_TIMER_OWNER);
                    }
                    Instance_setSelfVar(self, cache.noteStreak, Chapter3_increment(Instance_getSelfVar(self, cache.noteStreak)));
                }
                chartSet(ctx, self, cache.notealive, target, RValue_makeInt32(0), CHART_NOTEALIVE_OWNER);
            }
        }
        Instance_setSelfVar(self, cache.i, Chapter3_increment(Instance_getSelfVar(self, cache.i)));
    }

    if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(self, cache.missnotecon)), 1) == 0) {
        Instance_setSelfVar(self, cache.missnotecon, RValue_makeReal(0));
        Instance_setSelfVar(self, cache.combo, RValue_makeReal(0));
        Instance_setSelfVar(self, cache.invc, RValue_makeReal(60));
        if (chartCmp(ctx, RValue_toReal(Instance_getSelfVar(self, cache.fade)), 1) >= 0)
            Instance_setSelfVar(self, cache.hurtFlash, RValue_makeReal(6));
    }
    *outResult = RValue_makeUndefined();
    return true;
}

void NativeChapter3RhythmgameChartStep_register(VMContext* ctx) {
    cache.rhythmgameObject = Chapter3_findObject(ctx, "obj_rhythmgame");
    cache.snare = Chapter3_findSound(ctx, "rhythm_battle_snare");
    cache.sprDrumPlay = Chapter3_findSprite(ctx, "spr_susie_drum_play");
    cache.sprDrumPlayRight = Chapter3_findSprite(ctx, "spr_susie_drum_play_right");
    cache.sprDrumPlayMid = Chapter3_findSprite(ctx, "spr_susie_drum_play_mid");
    cache.sprDrumsticks = Chapter3_findSprite(ctx, "spr_susie_drumsticks");
    cache.sprDrumsticks2 = Chapter3_findSprite(ctx, "spr_susie_drumsticks_2");
    if (cache.rhythmgameObject < 0 || cache.snare < 0 || cache.sprDrumPlay < 0 || cache.sprDrumPlayRight < 0 ||
        cache.sprDrumPlayMid < 0 || cache.sprDrumsticks < 0 || cache.sprDrumsticks2 < 0) return;
    if (!Chapter3_bindBuiltin(ctx, &cache.irandom, "irandom") ||
        !Chapter3_bindBuiltin(ctx, &cache.variableInstanceExists, "variable_instance_exists")) return;
    if (!VM_registerNativeScript(ctx, "gml_Object_obj_rhythmgame_chart_Step_0", chartStep)) return;
    cache.loadsong = NativeScript_getSelfVarID(ctx, "loadsong");
    cache.playtimer = NativeScript_getSelfVarID(ctx, "playtimer");
    cache.trackpos = NativeScript_getSelfVarID(ctx, "trackpos");
    cache.remtrackpos = NativeScript_getSelfVarID(ctx, "remtrackpos");
    cache.minnote = NativeScript_getSelfVarID(ctx, "minnote");
    cache.maxnote = NativeScript_getSelfVarID(ctx, "maxnote");
    cache.notetime = NativeScript_getSelfVarID(ctx, "notetime");
    cache.autoPlay = NativeScript_getSelfVarID(ctx, "auto_play");
    cache.targetnote = NativeScript_getSelfVarID(ctx, "targetnote");
    cache.pressedtimer = NativeScript_getSelfVarID(ctx, "pressedtimer");
    cache.buffer = NativeScript_getSelfVarID(ctx, "buffer");
    cache.holdScore = NativeScript_getSelfVarID(ctx, "hold_score");
    cache.con = NativeScript_getSelfVarID(ctx, "con");
    cache.instrument = NativeScript_getSelfVarID(ctx, "instrument");
    cache.masher = NativeScript_getSelfVarID(ctx, "masher");
    cache.rhythmgame = NativeScript_getSelfVarID(ctx, "rhythmgame");
    cache.mashHit = NativeScript_getSelfVarID(ctx, "mash_hit");
    cache.mashSpeed = NativeScript_getSelfVarID(ctx, "mash_speed");
    cache.hurtFlash = NativeScript_getSelfVarID(ctx, "hurt_flash");
    cache.invc = NativeScript_getSelfVarID(ctx, "invc");
    cache.fade = NativeScript_getSelfVarID(ctx, "fade");
    cache.i = NativeScript_getSelfVarID(ctx, "i");
    cache.missTimer = NativeScript_getSelfVarID(ctx, "miss_timer");
    cache.missnotecon = NativeScript_getSelfVarID(ctx, "missnotecon");
    cache.performer = NativeScript_getSelfVarID(ctx, "performer");
    cache.holdEnd = NativeScript_getSelfVarID(ctx, "hold_end");
    cache.holdStart = NativeScript_getSelfVarID(ctx, "hold_start");
    cache.meter = NativeScript_getSelfVarID(ctx, "meter");
    cache.scoreScale = NativeScript_getSelfVarID(ctx, "score_scale");
    cache.combo = NativeScript_getSelfVarID(ctx, "combo");
    cache.noteHitTimer = NativeScript_getSelfVarID(ctx, "note_hit_timer");
    cache.notetype = NativeScript_getSelfVarID(ctx, "notetype");
    cache.notealive = NativeScript_getSelfVarID(ctx, "notealive");
    cache.notescore = NativeScript_getSelfVarID(ctx, "notescore");
    cache.noteend = NativeScript_getSelfVarID(ctx, "noteend");
    cache.tennaBoss = NativeScript_getSelfVarID(ctx, "tenna_boss");
    cache.noteStreak = NativeScript_getSelfVarID(ctx, "note_streak");
    cache.songInitialized = NativeScript_getSelfVarID(ctx, "song_initialized");
    cache.pitch = NativeScript_getSelfVarID(ctx, "pitch");
    cache.fame = NativeScript_getSelfVarID(ctx, "fame");
    cache.fixedPenalty = NativeScript_getSelfVarID(ctx, "fixed_penalty");
    cache.songId = NativeScript_getSelfVarID(ctx, "song_id");
    cache.totalScore = NativeScript_getSelfVarID(ctx, "total_score");
    cache.totalFame = NativeScript_getSelfVarID(ctx, "total_fame");
    cache.maxFame = NativeScript_getSelfVarID(ctx, "max_fame");
    cache.freeplay = NativeScript_getSelfVarID(ctx, "freeplay");
    cache.idle = NativeScript_getSelfVarID(ctx, "idle");
    cache.mid = NativeScript_getSelfVarID(ctx, "mid");
}
