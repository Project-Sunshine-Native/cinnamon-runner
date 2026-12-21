#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on)
#elif defined(__GNUC__)
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

#include "nativeScripts/DELTARUNEChapter5/chapter5_native_common.h"

#include "renderer.h"

#define TOWER_MAX_COLUMNS 256
#define TOWER_MAX_TILESETS 8
#define TOWER_STATIC_HEIGHT 2560
#define TILE_INDEX_MASK 0x7FFFF
#define TILE_MIRROR_FLAG 0x10000000
#define TILE_FLIP_FLAG 0x20000000
#define TILE_ROTATE_FLAG 0x40000000

#define EQ(a, b) (Chapter3_compare(ctx, (a), (b)) == 0)
#define GT(a, b) (Chapter3_compare(ctx, (a), (b)) > 0)
#define GE(a, b) (Chapter3_compare(ctx, (a), (b)) >= 0)
#define LT(a, b) (Chapter3_compare(ctx, (a), (b)) < 0)
#define LE(a, b) (Chapter3_compare(ctx, (a), (b)) <= 0)

static struct {
    int32_t debug;
    int32_t tileWidth, tileHeight, columns, rows, appearance, useTilesets, tilesetCount;
    int32_t towerX, towerY, towerYstart, towerXshake, towerYshake, towerRadius, towerHeight, towerCircumference;
    int32_t towerAngle, towerAnglePrevious, towerAngleAdd, towerAngleFineTune, angleDifference, lastTileAngle;
    int32_t tileX, tileXscale, tileVis, tileColor, tileAngle, tileSprite, tileIndex, tileDarkColor, colBlend;
    int32_t validIndices, visibleIndices, backfaceIndices;
    int32_t eyeWidth, eyeHeight, krisX, krisY, krisTileX, krisTileY, checkDamageFloor, i;
    int32_t climbstarter, destroyClimbstarter, fallsApartCon, fallsApartIndex, endclimb, endclimbTimer;
    int32_t height, shakex, angle, drawwater, enabled, cullY, eyex, eyey, eyetimer;
    int32_t siner, flashspeed, flash, width, yo, faderate, drawoffsety, onRotatingTower, damage, damagecon;
    int32_t tunnelX, tunnelY;

    int32_t objKris, objMainchara, objObstacle, objSetpathenemy, objEnemy, objEyewater, objBucket;
    int32_t objGenerator, objClimbstarter, objEye, objMover, objSpawner, objKiller, objSusie, objGrowth;
    int32_t objFlash, objCutHalf, objBullet, objBackground, objTitan2, objChurchTower;

    int32_t sprNothing, sprSpike, sprTitan1, sprTitan2, sprChurch, sprFountain, sprEye, sprBucket;
    int32_t sprSplash, sprGradient;
    int32_t shaderDepth, shaderFountain;
    Chapter3Builtin makeColorHsv, instanceDestroy, pointDistance, pointDirection;
} cache;

typedef struct {
    Instance* self;
    Renderer* renderer;
    GMLArray *xs, *xscales, *vis, *colors, *sprites, *indices;
    GMLReal x, radius, circumference, angle, angleDifference, tileWidth, tileHeight, colBlend, indent;
    GMLReal tileX[TOWER_MAX_COLUMNS + 1], tileXscale[TOWER_MAX_COLUMNS + 1];
    uint32_t tileColor[TOWER_MAX_COLUMNS + 1];
    uint8_t tileVis[TOWER_MAX_COLUMNS + 1];
    int32_t columns, tilesetCount, appearance, darkColor;
    int32_t firstRow, lastRow;
} Tower;

static GMLReal lengthdirX(GMLReal length, GMLReal degrees) {
    GMLReal direction = degrees * (M_PI / 180.0);
    GMLReal result = length * GMLReal_cos(direction);
    return (GMLReal)1e-4 > GMLReal_fabs(result) ? 0 : result;
}

static GMLReal lengthdirY(GMLReal length, GMLReal degrees) {
    GMLReal direction = degrees * (M_PI / 180.0);
    GMLReal result = -length * GMLReal_sin(direction);
    return (GMLReal)1e-4 > GMLReal_fabs(result) ? 0 : result;
}

static GMLArray* getArray(Instance* self, int32_t varId) {
    RValue value = Instance_getSelfVar(self, varId);
    return value.type == RVALUE_ARRAY ? value.array : nullptr;
}

static RValue cellGet(GMLArray* rows, int32_t row, int32_t column) {
    RValue* slot = GMLArray_slot(rows, row);
    return GMLArray_getOnArrayRef(slot, column);
}

static bool shaderCompiled(Renderer* renderer, int32_t shader) {
    return shader >= 0 && renderer->vtable->shaderIsCompiled != nullptr &&
        renderer->vtable->shaderIsCompiled(renderer, shader);
}

static GMLReal spriteHeight(VMContext* ctx, const Instance* inst) {
    if (0 > inst->spriteIndex || ctx->dataWin->sprt.count <= (uint32_t)inst->spriteIndex) return 0;
    return (GMLReal)ctx->dataWin->sprt.sprites[inst->spriteIndex].height * inst->imageYscale;
}

static bool loadTower(VMContext* ctx, Instance* self, Tower* tower) {
    tower->self = self;
    tower->renderer = ctx->runner->renderer;
    tower->xs = getArray(self, cache.tileX);
    tower->xscales = getArray(self, cache.tileXscale);
    tower->vis = getArray(self, cache.tileVis);
    tower->colors = getArray(self, cache.tileColor);
    tower->sprites = getArray(self, cache.tileSprite);
    tower->indices = getArray(self, cache.tileIndex);
    if (tower->xs == nullptr || tower->xscales == nullptr || tower->vis == nullptr || tower->colors == nullptr ||
        tower->sprites == nullptr || tower->indices == nullptr) return false;
    tower->columns = (int32_t)GMLReal_bankersRound(Chapter3_getReal(self, cache.columns));
    tower->tilesetCount = (int32_t)Chapter3_getReal(self, cache.tilesetCount);
    if (tower->columns <= 0 || tower->columns > TOWER_MAX_COLUMNS || tower->tilesetCount > TOWER_MAX_TILESETS) return false;
    tower->appearance = (int32_t)Chapter3_getReal(self, cache.appearance);
    tower->x = Chapter3_getReal(self, cache.towerX);
    tower->radius = Chapter3_getReal(self, cache.towerRadius);
    tower->circumference = Chapter3_getReal(self, cache.towerCircumference);
    tower->angle = Chapter3_getReal(self, cache.towerAngle);
    tower->angleDifference = Chapter3_getReal(self, cache.angleDifference);
    tower->tileWidth = Chapter3_getReal(self, cache.tileWidth);
    tower->tileHeight = Chapter3_getReal(self, cache.tileHeight);
    tower->colBlend = Chapter3_getReal(self, cache.colBlend);
    tower->darkColor = (int32_t)RValue_toColour(Instance_getSelfVar(self, cache.tileDarkColor));
    tower->indent = tower->appearance == 1 ? R(0.98) : 1;
    if (tower->tileWidth <= 0 || tower->tileHeight <= 0) return false;
    for (int32_t i = 0; tower->columns >= i; i++) {
        tower->tileX[i] = RValue_toReal(GMLArray_get(tower->xs, i));
        tower->tileXscale[i] = RValue_toReal(GMLArray_get(tower->xscales, i));
        tower->tileColor[i] = RValue_toColour(GMLArray_get(tower->colors, i));
        tower->tileVis[i] = (uint8_t)RValue_toInt32(GMLArray_get(tower->vis, i));
    }
    return true;
}

static int32_t wrapColumn(VMContext* ctx, const Tower* tower, GMLReal column) {
    GMLReal last = tower->columns - 1;
    if (GT(column, last)) column -= last;
    else if (LT(column, 0)) column += last;
    int32_t index = (int32_t)column;
    return index < 0 || index > tower->columns ? -1 : index;
}

static void drawStaticTiles(const Tower* tower, int32_t sprite, int32_t count, int32_t offset, int32_t stride,
    uint8_t visibility, bool dark, GMLArray* list, GMLReal originX, GMLReal ystart) {
    GMLReal top = tower->firstRow * tower->tileHeight;
    GMLReal bottom = tower->lastRow * tower->tileHeight;
    int32_t length = GMLArray_length1D(list);
    for (int32_t i = 0; length > i; i++) {
        int32_t k = RValue_toInt32(GMLArray_get(list, i));
        if (k < 0 || k >= tower->columns || tower->tileVis[k] != visibility) continue;
        GMLReal x = originX + tower->tileX[k] + tower->tileXscale[k] * R(0.5);
        float xscale = (float)((tower->tileXscale[k] / -tower->tileWidth) * 2);
        for (int32_t j = 0; count > j; j++) {
            GMLReal start = offset + TOWER_STATIC_HEIGHT * j;
            if (top > start + TOWER_STATIC_HEIGHT || bottom < start) continue;
            Renderer_drawSpriteExt(tower->renderer, sprite, k + stride * j, (float)x, (float)(ystart + start),
                xscale, 2, 0, dark ? 0x404040 : tower->tileColor[k], 1);
        }
    }
}

static void drawTile(const Tower* tower, int32_t position, int32_t layer, int32_t column, float x, float y) {
    int32_t tile = RValue_toInt32(cellGet(tower->indices, position, layer));
    if (tile <= 0) return;
    GMLReal xscale = -tower->tileXscale[column] / tower->tileWidth;
    GMLReal yscale = (tile & TILE_FLIP_FLAG) != 0 ? -1 : 1;
    float rotation = 0;
    if ((tile & TILE_MIRROR_FLAG) != 0) xscale = -xscale;
    if ((tile & TILE_ROTATE_FLAG) != 0) {
        rotation = -90;
        yscale *= GMLReal_fabs(xscale);
        xscale = xscale > 0 ? 1 : xscale < 0 ? -1 : 0;
    }
    Renderer_drawSpriteExt(tower->renderer, RValue_toInt32(cellGet(tower->sprites, position, layer)),
        tile & TILE_INDEX_MASK, x, y, (float)xscale, (float)yscale, rotation, tower->tileColor[column], 1);
}

static void drawTilesetTiles(const Tower* tower, GMLArray* valid, GMLReal originX, GMLReal ystart) {
    int32_t length = GMLArray_length1D(valid);
    int32_t first = tower->firstRow * tower->columns;
    int32_t last = (tower->lastRow + 1) * tower->columns;
    int32_t low = 0, high = length;
    while (low < high) {
        int32_t middle = low + (high - low) / 2;
        if (RValue_toInt32(GMLArray_get(valid, middle)) < first) low = middle + 1;
        else high = middle;
    }
    for (int32_t i = low; length > i; i++) {
        int32_t position = RValue_toInt32(GMLArray_get(valid, i));
        if (position >= last) break;
        int32_t column = position % tower->columns;
        if (tower->tileVis[column] != 1) continue;
        GMLReal x = originX + tower->tileX[column] + tower->tileXscale[column] * R(0.5);
        GMLReal y = tower->tileHeight * (position / tower->columns) + ystart + 10;
        for (int32_t layer = 0; tower->tilesetCount > layer; layer++)
            drawTile(tower, position, layer, column, (float)x, (float)y);
    }
}

static void drawPlainTiles(const Tower* tower, GMLReal ystart) {
    for (int32_t row = tower->firstRow; tower->lastRow > row; row++) {
        float y = (float)(tower->tileHeight * row + ystart);
        for (int32_t column = 0; tower->columns > column; column++) {
            if (tower->tileVis[column] != 1) continue;
            int32_t position = row * tower->columns + column;
            float x = (float)(tower->x + tower->tileX[column] + tower->tileXscale[column]);
            float xscale = (float)(tower->tileXscale[column] / -tower->tileWidth);
            for (int32_t layer = 0; layer < 2; layer++) {
                int32_t sprite = RValue_toInt32(cellGet(tower->sprites, position, layer));
                if (sprite == cache.sprNothing) {
                    if (layer == 0 && tower->appearance == 2) break;
                    if (layer == 1) continue;
                }
                Renderer_drawSpriteExt(tower->renderer, sprite, RValue_toInt32(cellGet(tower->indices, position, layer)),
                    x, y, xscale, 1, 0, tower->tileColor[column], 1);
            }
        }
    }
}

static void drawFountain(VMContext* ctx, const Tower* tower, GMLReal cameraY) {
    if (cache.sprFountain < 0) return;
    const Sprite* sprite = &ctx->dataWin->sprt.sprites[cache.sprFountain];
    GMLReal time = Chapter3_getBuiltin(ctx, tower->self, BUILTIN_VAR_CURRENT_TIME, "current_time");
    RValue args[] = {
        RValue_makeReal(GMLReal_fmod(time / 400, 256)),
        RValue_makeReal(50),
        RValue_makeReal((GMLReal_sin(time / 1600) * 10) + 70),
    };
    uint32_t color = (uint32_t)Chapter3_callReal(ctx, &cache.makeColorHsv, args, 3);
    Renderer_drawSpriteExt(tower->renderer, cache.sprFountain, 0, (float)(tower->x - tower->radius * tower->indent),
        (float)cameraY, (float)((tower->radius * 2 * tower->indent) / sprite->width), (float)(R(480) / sprite->height),
        0, color, 1);
}

static GMLReal eyeAngle(VMContext* ctx, const Tower* tower, GMLReal column, GMLReal eyex) {
    int32_t index = wrapColumn(ctx, tower, column);
    GMLReal angle = RValue_toReal(GMLArray_get(getArray(tower->self, cache.tileAngle), index)) +
        (tower->angleDifference * (-eyex / tower->tileWidth)) + tower->angle;
    while (LT(angle, 0)) angle += 360;
    while (GT(angle, 360)) angle -= 360;
    return angle;
}

static void followKris(VMContext* ctx, Instance* eye, GMLReal centerX, GMLReal centerY) {
    GMLReal targetX = 0, targetY = 0, speed = R(0.1);
    Instance* kris = Chapter5_firstInstance(ctx, cache.objKris);
    if (kris != nullptr) {
        RValue args[] = { RValue_makeReal(centerX), RValue_makeReal(centerY), RValue_makeReal(kris->x), RValue_makeReal(kris->y) };
        if (LE(Chapter3_callReal(ctx, &cache.pointDistance, args, 4), 640)) {
            GMLReal direction = Chapter3_callReal(ctx, &cache.pointDirection, args, 4);
            targetX = lengthdirX(70, direction);
            targetY = lengthdirY(20, direction);
            speed = R(0.25);
        }
    }
    Chapter5_setReal(eye, cache.eyex, Chapter5_lerp(Chapter3_getReal(eye, cache.eyex), targetX, speed));
    Chapter5_setReal(eye, cache.eyey, Chapter5_lerp(Chapter3_getReal(eye, cache.eyey), targetY, speed));
}

static void drawBigEyes(VMContext* ctx, const Tower* tower, int32_t object, GMLReal cameraY, GMLReal cameraHeight) {
    GMLReal width = Chapter3_getReal(tower->self, cache.eyeWidth);
    GMLReal height = Chapter3_getReal(tower->self, cache.eyeHeight);
    Instance** eyes = Chapter5_withList(ctx, object);
    for (int32_t n = 0; n < (int32_t)arrlen(eyes); n++) {
        Instance* eye = eyes[n];
        GMLReal x = eye->x, y = eye->y;
        if (LT(y + 400, cameraY) || GT(y - 300, cameraY + cameraHeight)) continue;
        float alpha = (float)((eye->objectIndex == cache.objGrowth ? R(0.75) : R(0.12)) * eye->imageAlpha);
        GMLReal left = width - 20;
        for (int32_t i = 0; i < 20; i++, left -= 20) {
            int32_t column = wrapColumn(ctx, tower, (x / tower->tileWidth) + (2 + i));
            if (column < 0 || tower->tileVis[column] != 1) continue;
            Renderer_drawSpritePartExt(tower->renderer, eye->spriteIndex, (int32_t)eye->imageIndex, (float)left, 0, 20,
                (float)height, (float)(tower->x + tower->tileX[column] * tower->indent), (float)y,
                (float)((tower->tileXscale[column] / tower->tileWidth) * tower->indent), 1, 0, 0, 0,
                tower->tileColor[column], alpha);
        }

        GMLReal centerY = y + R(0.5) * height;
        if (EQ(Chapter3_getReal(eye, cache.eyetimer), 0)) followKris(ctx, eye, x + R(0.5) * height, centerY);

        GMLReal eyex = Chapter3_getReal(eye, cache.eyex);
        GMLReal middle = (x + width * R(0.5)) / tower->tileWidth;
        GMLReal angle = eyeAngle(ctx, tower, middle + 2 - 4, eyex);
        if (GE(angle, 207) || LT(angle, 25)) continue;
        GMLReal x1 = lengthdirX(tower->radius, angle);
        GMLReal xscale = GMLReal_fabs(lengthdirX(tower->radius, eyeAngle(ctx, tower, middle + 2 + 2, eyex)) - x1);
        GMLReal shade = Chapter5_clamp(GMLReal_fabs(x1 + R(0.5) * xscale) / 190, 0, 1);
        uint32_t color = (uint32_t)Color_lerp(0xFFFFFF, tower->darkColor, (float)(tower->colBlend * shade));
        Renderer_drawSpriteExt(tower->renderer, cache.sprEye, 0, (float)(tower->x + x1 * R(1.05)),
            (float)((centerY - 70) + Chapter3_getReal(eye, cache.eyey) + 4), (float)(xscale / (6 * tower->tileWidth)), 1,
            0, color, alpha);
    }
    arrfree(eyes);
}

static void drawPathEnemy(VMContext* ctx, const Tower* tower, Instance* inst) {
    GMLReal adjustment = tower->appearance == 1 ? -520 : -260;
    GMLReal angle1 = Chapter5_lerp(360, 0, (inst->x + adjustment) / tower->circumference) + tower->angle;
    while (GT(angle1, 360)) angle1 -= 360;
    if (LT(angle1, 0)) angle1 += 360;
    if (LE(angle1, 350) && GT(angle1, 170)) return;
    GMLReal x = lengthdirX(tower->radius, angle1);
    GMLReal angle2 = angle1 + tower->angleDifference;
    if (GT(angle2, 360)) angle2 -= 360;
    else if (LT(angle2, 0)) angle2 += 360;
    GMLReal xscale = lengthdirX(tower->radius, angle2) - x;
    GMLReal yscale = tower->tileWidth;
    GMLReal rotation = Chapter3_getReal(inst, cache.angle);
    if (EQ(GMLReal_fmod(rotation, 180), 90)) {
        yscale = xscale;
        xscale = tower->tileWidth;
    }
    xscale /= tower->tileWidth;
    yscale /= tower->tileWidth;
    uint32_t color = (uint32_t)Color_lerp(0xFFFFFF, 0x808080, (float)(GMLReal_fabs(x + xscale / 2) / 190));
    GMLReal time = Chapter3_getBuiltin(ctx, inst, BUILTIN_VAR_CURRENT_TIME, "current_time");
    Renderer_drawSpriteExt(tower->renderer, inst->spriteIndex, (int32_t)GMLReal_fmod(time, 2),
        (float)(tower->x + Chapter3_getReal(inst, cache.shakex) + x), inst->y + 20, (float)xscale, (float)yscale,
        (float)rotation, color, inst->imageAlpha);
}

static bool obstacleIsHidden(int32_t object) {
    return object == cache.objClimbstarter || object == cache.objEye || object == cache.objMover ||
        object == cache.objSpawner || object == cache.objKiller || object == cache.objSusie || object == cache.objGrowth;
}

static void drawObstacle(VMContext* ctx, const Tower* tower, Instance* inst) {
    int32_t object = inst->objectIndex;
    if (obstacleIsHidden(object)) return;
    if (object == cache.objSetpathenemy) {
        drawPathEnemy(ctx, tower, inst);
        return;
    }

    GMLReal scaled = R(1) / tower->tileWidth;
    GMLReal x = inst->x;
    GMLReal offset = 1;
    if (object == cache.objEyewater) {
        if (GE(x, 830)) x -= 20;
        if (tower->appearance == 1) offset = 3;
    } else if (object != cache.objEnemy && object != cache.objBucket && object != cache.objGenerator && tower->appearance == 1) {
        offset = 3;
    }
    int32_t column = wrapColumn(ctx, tower, (x * scaled) + offset);
    if (column < 0 || tower->tileVis[column] != 1) return;

    Renderer* renderer = tower->renderer;
    GMLReal tileX = tower->tileX[column];
    GMLReal tileXscale = tower->tileXscale[column];
    uint32_t color = tower->tileColor[column];
    int32_t frame = (int32_t)inst->imageIndex;
    float drawX = (float)(tower->x + tileX);
    float xscale = (float)(tileXscale / tower->tileWidth);
    if (object == cache.objEnemy) {
        Renderer_drawSpriteExt(renderer, inst->spriteIndex, frame,
            (float)(tower->x + Chapter3_getReal(inst, cache.shakex) + tileX), inst->y - 20, xscale, 1, 0, color, 1);
    } else if (object == cache.objEyewater) {
        Renderer_drawSpriteExt(renderer, inst->spriteIndex, frame,
            (float)(tower->x + Chapter3_getReal(inst, cache.shakex) + tileX * tower->indent), inst->y,
            (float)((tileXscale / tower->tileWidth) * tower->indent), 1, 0, color, 1);
    } else if (object == cache.objBucket || object == cache.objGenerator) {
        bool bucket = object == cache.objBucket;
        xscale = (float)((tileXscale * 2) / tower->tileWidth);
        Renderer_drawSpriteExt(renderer, bucket ? inst->spriteIndex : cache.sprBucket, frame, drawX, inst->y, xscale,
            bucket ? 2.2f : -2.0f, 0, color, 1);
        GMLReal drawwater = Chapter3_getReal(inst, cache.drawwater);
        if (GT(drawwater, 0)) {
            GMLReal frames = (GMLReal)ctx->dataWin->sprt.sprites[cache.sprSplash].textureCount;
            Renderer_drawSpriteExt(renderer, cache.sprSplash, (int32_t)(frames - drawwater / 3), drawX, inst->y, xscale,
                2.2f, 0, color, 1);
        }
    } else {
        Renderer_drawSpriteExt(renderer, inst->spriteIndex, frame, drawX, inst->y, xscale, 1, 0, color, 1);
    }
}

static void drawObstacles(VMContext* ctx, const Tower* tower, GMLReal cullTop, GMLReal cullBottom) {
    Instance** obstacles = Chapter5_withList(ctx, cache.objObstacle);
    for (int32_t i = 0; i < (int32_t)arrlen(obstacles); i++) {
        Instance* inst = obstacles[i];
        if (GT(inst->y, cullBottom) || LT((GMLReal)inst->y + spriteHeight(ctx, inst), cullTop)) continue;
        drawObstacle(ctx, tower, inst);
    }
    arrfree(obstacles);
}

static void drawFlashes(VMContext* ctx, const Tower* tower) {
    Renderer* renderer = tower->renderer;
    Instance** flashes = Chapter5_withList(ctx, cache.objFlash);
    for (int32_t i = 0; i < (int32_t)arrlen(flashes); i++) {
        Instance* inst = flashes[i];
        int32_t column = wrapColumn(ctx, tower, (inst->x * (R(1) / tower->tileWidth)) + 1);
        GMLReal siner = Chapter3_getReal(inst, cache.siner) + Chapter3_getReal(inst, cache.flashspeed);
        Chapter5_setReal(inst, cache.siner, siner);
        if (column < 0 || tower->tileVis[column] != 1) continue;
        if (renderer->vtable->gpuSetFog != nullptr) renderer->vtable->gpuSetFog(renderer, true, 0xFFFFFF, 0, 1);
        Renderer_drawSpriteExt(renderer, inst->spriteIndex, (int32_t)inst->imageIndex,
            (float)(tower->x + tower->tileX[column] + GMLReal_fmod(inst->x, tower->tileWidth)), inst->y,
            (float)(tower->tileXscale[column] / tower->tileWidth), 1, 0, tower->tileColor[column],
            (float)GMLReal_sin(siner / 3));
        if (renderer->vtable->gpuSetFog != nullptr) renderer->vtable->gpuSetFog(renderer, false, 0, 0, 0);
    }
    arrfree(flashes);
}

static void drawCutHalves(VMContext* ctx, const Tower* tower) {
    Instance** halves = Chapter5_withList(ctx, cache.objCutHalf);
    for (int32_t i = 0; i < (int32_t)arrlen(halves); i++) {
        Instance* inst = halves[i];
        if (!inst->active) continue;
        int32_t column = wrapColumn(ctx, tower, (inst->x * (R(1) / tower->tileWidth)) + 1);
        GMLReal siner = Chapter3_getReal(inst, cache.siner) + 1;
        Chapter5_setReal(inst, cache.siner, siner);
        if (column >= 0 && tower->tileVis[column] == 1) {
            GMLReal width = Chapter3_getReal(inst, cache.width);
            GMLReal half = Chapter3_getReal(inst, cache.height) / 2;
            GMLReal split = Chapter5_lerp(0, spriteHeight(ctx, inst) / 2,
                GMLReal_sin(((siner + 2) / 10) * R(1.5707963267948966)));
            GMLReal shift = Chapter3_getReal(inst, cache.yo) / 2;
            float x = (float)((tower->x + tower->tileX[column]) - 20 - (width / 2));
            inst->imageAlpha = (float)((GMLReal)inst->imageAlpha - Chapter3_getReal(inst, cache.faderate));
            Renderer_drawSpritePartExt(tower->renderer, inst->spriteIndex, (int32_t)inst->imageIndex, 0, 0, (float)width,
                (float)half, x, (float)(inst->y - split - shift), 1, inst->imageYscale, 0, 0, 0, inst->imageBlend,
                inst->imageAlpha);
            Renderer_drawSpritePartExt(tower->renderer, inst->spriteIndex, (int32_t)inst->imageIndex, 0, (float)half,
                (float)width, (float)half, x, (float)(inst->y + split - shift), 1, inst->imageYscale, 0, 0, 0,
                inst->imageBlend, inst->imageAlpha);
        }
        if (LT(inst->imageAlpha, 0)) Chapter3_callVoidAs(ctx, inst, &cache.instanceDestroy, nullptr, 0);
    }
    arrfree(halves);
}

static bool anyCutHalfFlashing(VMContext* ctx) {
    Instance** source = ctx->runner->instancesByObject[cache.objCutHalf];
    for (int32_t i = 0; i < (int32_t)arrlen(source); i++) {
        if (source[i]->active && RValue_toBool(Instance_getSelfVar(source[i], cache.flash))) return true;
    }
    return false;
}

static void updateEnabled(VMContext* ctx, GMLReal cameraY, GMLReal cullTop, GMLReal cullBottom) {
    Instance** bullets = ctx->runner->instancesByObject[cache.objBullet];
    for (int32_t i = 0; i < (int32_t)arrlen(bullets); i++) {
        Instance* inst = bullets[i];
        if (!inst->active) continue;
        bool enabled = LE(inst->y, cullBottom) && GE((GMLReal)inst->y + spriteHeight(ctx, inst), cullTop);
        Instance_setSelfVar(inst, cache.enabled, RValue_makeBool(enabled));
    }
    GMLReal limit = cameraY + 480 + 100;
    Instance** enemies = ctx->runner->instancesByObject[cache.objSetpathenemy];
    for (int32_t i = 0; i < (int32_t)arrlen(enemies); i++) {
        Instance* inst = enemies[i];
        if (!inst->active) continue;
        GMLReal cullY = Chapter3_getReal(inst, cache.cullY);
        bool enabled = LT(limit, EQ(cullY, -4) ? (GMLReal)inst->y : cullY);
        Instance_setSelfVar(inst, cache.enabled, RValue_makeBool(enabled));
    }
}

static bool towerDraw(VMContext* ctx, RValue* outResult) {
    static Tower tower;
    Instance* self = ctx->currentCallFrame->self;
    Runner* runner = ctx->runner;
    Renderer* renderer = runner->renderer;
    if (self == nullptr || renderer == nullptr) return false;
    if (EQ(Chapter3_getReal(ctx->globalScopeInstance, cache.debug), 1) || anyCutHalfFlashing(ctx)) return false;
    if (!loadTower(ctx, self, &tower)) return false;
    if (tower.appearance == 1 &&
        (shaderCompiled(renderer, cache.shaderDepth) || shaderCompiled(renderer, cache.shaderFountain))) return false;
    GMLArray* valid = getArray(self, cache.validIndices);
    GMLArray* visible = getArray(self, cache.visibleIndices);
    GMLArray* backface = getArray(self, cache.backfaceIndices);
    if (valid == nullptr || visible == nullptr || backface == nullptr) return false;
    *outResult = RValue_makeUndefined();

    GMLReal cameraY = Chapter3_cameraY(runner);
    GMLReal cameraHeight = Chapter3_cameraHeight(runner);
    int32_t rows = (int32_t)Chapter3_getReal(self, cache.rows);
    int32_t row = (int32_t)GMLReal_bankersRound(cameraY / tower.tileHeight);
    tower.firstRow = row - 1 < 0 ? 0 : row - 1;
    tower.lastRow = row + 25 > rows ? rows : row + 25;
    GMLReal ystart = Chapter3_getReal(self, cache.towerYstart);
    GMLReal unshakenX = tower.x;
    tower.x += Chapter3_getReal(self, cache.towerXshake);

    if (tower.appearance == 1) {
        bool second = Chapter5_firstInstance(ctx, cache.objTitan2) != nullptr;
        int32_t sprite = second ? cache.sprTitan2 : cache.sprTitan1;
        int32_t count = second ? 3 : 2;
        int32_t offset = second ? 320 : 760;
        drawStaticTiles(&tower, sprite, count, offset, 44, 2, true, backface, tower.x, ystart);
        drawFountain(ctx, &tower, cameraY);
        drawBigEyes(ctx, &tower, cache.objEye, cameraY, cameraHeight);
        drawBigEyes(ctx, &tower, cache.objGrowth, cameraY, cameraHeight);
        drawStaticTiles(&tower, sprite, count, offset, 44, 1, false, visible, tower.x, ystart);
        drawTilesetTiles(&tower, valid, tower.x, ystart);
    } else if (RValue_toBool(Instance_getSelfVar(self, cache.useTilesets))) {
        if (Chapter5_firstInstance(ctx, cache.objChurchTower) != nullptr)
            drawStaticTiles(&tower, cache.sprChurch, 2, 0, tower.columns, 1, false, visible, unshakenX, ystart);
        drawTilesetTiles(&tower, valid, unshakenX, ystart);
    } else {
        drawPlainTiles(&tower, ystart);
    }

    GMLReal cullTop = tower.firstRow * tower.tileHeight;
    GMLReal cullBottom = tower.lastRow * tower.tileHeight;
    drawObstacles(ctx, &tower, cullTop, cullBottom);
    drawFlashes(ctx, &tower);
    drawCutHalves(ctx, &tower);
    updateEnabled(ctx, cameraY, cullTop, cullBottom);

    if (tower.appearance == 0) {
        GMLReal tileWidth = tower.tileWidth;
        float y = (float)(Chapter3_getReal(self, cache.towerY) + Chapter3_getReal(self, cache.towerYshake) + 400);
        float alpha = (float)(R(0.6) * tower.colBlend);
        Renderer_drawSpriteExt(renderer, cache.sprGradient, 0, (float)((tower.x - tower.radius) + tileWidth), y,
            (float)-rows, 1, 270, 0, alpha);
        Renderer_drawSpriteExt(renderer, cache.sprGradient, 0, (float)((tower.x + tower.radius) - tileWidth), y,
            (float)rows, 1, 90, 0, alpha);
    }
    return true;
}

static bool ownsArray(const GMLArray* array, int32_t length) {
    return array != nullptr && array->type == GML_MODERN_ARRAY && array->refCount == 1 && array->modern.length >= length;
}

static bool rebuildColumns(VMContext* ctx, Instance* self, GMLReal towerAngle, int32_t columns, int32_t appearance) {
    GMLArray* angles = getArray(self, cache.tileAngle);
    GMLArray* xs = getArray(self, cache.tileX);
    GMLArray* xscales = getArray(self, cache.tileXscale);
    GMLArray* vis = getArray(self, cache.tileVis);
    GMLArray* colors = getArray(self, cache.tileColor);
    GMLArray* visible = getArray(self, cache.visibleIndices);
    GMLArray* backface = getArray(self, cache.backfaceIndices);
    GMLReal difference = Chapter3_getReal(self, cache.angleDifference);
    GMLReal radius = Chapter3_getReal(self, cache.towerRadius);
    GMLReal colBlend = Chapter3_getReal(self, cache.colBlend);
    int32_t dark = (int32_t)RValue_toColour(Instance_getSelfVar(self, cache.tileDarkColor));

    visible->modern.length = 0;
    backface->modern.length = 0;
    GMLReal last = RValue_toReal(GMLArray_get(angles, 0)) + towerAngle;
    if (LT(last, 0)) last += 360;
    else if (GT(last, 360)) last -= 360;
    Chapter5_setReal(self, cache.lastTileAngle, last);

    for (int32_t i = 0; columns > i; i++) {
        GMLReal angle1 = RValue_toReal(GMLArray_get(angles, i)) + towerAngle;
        if (GE(angle1, 360)) angle1 -= 360;
        else if (LT(angle1, 0)) angle1 += 360;
        bool front = appearance < 2 ? GT(angle1, 350) || LE(angle1, 170) : GE(angle1, 345) || LE(angle1, 165);
        bool back = !front && appearance == 1 && (GE(angle1, 340) || LE(angle1, 190));
        GMLArray_set(vis, i, back ? RValue_makeReal(2) : RValue_makeBool(front));
        if (!front && !back) continue;
        GMLReal x = lengthdirX(radius, angle1);
        GMLReal angle2 = angle1 + difference;
        if (GT(angle2, 360)) angle2 -= 360;
        else if (LT(angle2, 0)) angle2 += 360;
        GMLReal xscale = lengthdirX(radius, angle2) - x;
        GMLReal shade = colBlend * Chapter5_clamp(GMLReal_fabs(x + xscale * R(0.5)) / 190, 0, 1);
        GMLArray_set(xs, i, RValue_makeReal(x));
        GMLArray_set(xscales, i, RValue_makeReal(xscale));
        GMLArray_set(colors, i, RValue_makeReal((GMLReal)Color_lerp(0xFFFFFF, dark, (float)shade)));
        GMLArray_add(front ? visible : backface, RValue_makeReal(i));
    }
    Chapter5_setReal(self, cache.i, columns);
    return true;
}

static void scrollBackground(VMContext* ctx, Instance* kris) {
    Instance* background = Chapter5_firstInstance(ctx, cache.objBackground);
    if (background == nullptr) return;
    Instance* hero = kris != nullptr ? kris : Chapter5_firstInstance(ctx, cache.objMainchara);
    if (hero == nullptr) return;
    GMLReal moveX = ((GMLReal)hero->x - hero->xprevious) * (kris != nullptr ? R(2) : R(0.2));
    GMLReal moveY = ((GMLReal)hero->y - hero->yprevious) * (kris != nullptr ? R(0.4) : R(0.3));
    Chapter5_setReal(background, cache.tunnelX, Chapter3_getReal(background, cache.tunnelX) + moveX);
    Chapter5_setReal(background, cache.tunnelY, Chapter3_getReal(background, cache.tunnelY) - moveY);
}

static void hurtKris(VMContext* ctx) {
    Instance** source = ctx->runner->instancesByObject[cache.objKris];
    for (int32_t i = 0; i < (int32_t)arrlen(source); i++) {
        if (!source[i]->active) continue;
        Chapter5_setReal(source[i], cache.damage, 30);
        Chapter5_setReal(source[i], cache.damagecon, 1);
    }
}

static bool towerStep(VMContext* ctx, RValue* outResult) {
    Instance* self = ctx->currentCallFrame->self;
    if (self == nullptr || EQ(Chapter3_getReal(ctx->globalScopeInstance, cache.debug), 1)) return false;
    int32_t appearance = (int32_t)Chapter3_getReal(self, cache.appearance);
    if (appearance == 2 && EQ(Chapter3_getReal(self, cache.fallsApartCon), 1) &&
        GE(Chapter3_getReal(self, cache.fallsApartIndex), 0)) return false;
    Instance* kris = Chapter5_firstInstance(ctx, cache.objKris);
    if (kris != nullptr && RValue_toBool(Instance_getSelfVar(self, cache.destroyClimbstarter)) &&
        Chapter3_instanceExists(ctx, Instance_getSelfVar(self, cache.climbstarter))) return false;
    GMLReal columnCount = Chapter3_getReal(self, cache.columns);
    int32_t columns = (int32_t)GMLReal_bankersRound(columnCount);
    if (columns <= 0 || !ownsArray(getArray(self, cache.tileAngle), columns) ||
        !ownsArray(getArray(self, cache.tileX), columns) || !ownsArray(getArray(self, cache.tileXscale), columns) ||
        !ownsArray(getArray(self, cache.tileVis), columns) || !ownsArray(getArray(self, cache.tileColor), columns) ||
        !ownsArray(getArray(self, cache.visibleIndices), 0) || !ownsArray(getArray(self, cache.backfaceIndices), 0)) return false;
    *outResult = RValue_makeUndefined();

    GMLReal towerAngle = Chapter3_getReal(self, cache.towerAngle);
    GMLReal tileWidth = Chapter3_getReal(self, cache.tileWidth);
    if (kris != nullptr) {
        GMLReal towerX = Chapter3_getReal(self, cache.towerX);
        Chapter5_setReal(self, cache.krisX, Chapter3_cameraX(ctx->runner) + towerX);
        Chapter5_setReal(self, cache.krisY, kris->y + Chapter3_getReal(kris, cache.drawoffsety));
        if (EQ(Chapter3_getReal(kris, cache.onRotatingTower), 1)) {
            GMLReal lastAngle = towerAngle;
            GMLReal adjustment = towerX - Chapter3_getReal(self, cache.towerAngleFineTune);
            towerAngle = Chapter5_lerp(0, 360, (kris->x - adjustment) / Chapter3_getReal(self, cache.towerCircumference)) -
                (Chapter3_getReal(self, cache.angleDifference) / 2);
            towerAngle = GMLReal_fmod(towerAngle + 360, 360);
            Chapter5_setReal(self, cache.towerAngle, towerAngle);
            if (GT(GMLReal_fabs(towerAngle - lastAngle), 100))
                Chapter5_setReal(self, cache.towerAngleAdd,
                    Chapter3_getReal(self, cache.towerAngleAdd) + (towerAngle > lastAngle ? 360 : -360));
            GMLReal towerHeight = Chapter3_getReal(self, cache.towerHeight);
            Chapter5_setReal(self, cache.towerY,
                Chapter5_lerp(Chapter3_getReal(self, cache.towerYstart), towerHeight, kris->y / towerHeight));
        }
        GMLReal tileX = (kris->x / tileWidth) + 1;
        GMLReal tileY = kris->y / tileWidth;
        GMLReal lastRow = Chapter3_getReal(self, cache.rows) - 1;
        if (GT(tileY, lastRow)) tileY = lastRow;
        if (GT(tileX, columnCount)) tileX -= columnCount;
        if (LT(tileX, 0)) tileX += columnCount;
        Chapter5_setReal(self, cache.krisTileX, tileX);
        Chapter5_setReal(self, cache.krisTileY, tileY);
    }

    if (RValue_toBool(Instance_getSelfVar(self, cache.checkDamageFloor))) {
        int32_t position = (int32_t)((Chapter3_getReal(self, cache.krisTileY) * columnCount) +
            Chapter3_getReal(self, cache.krisTileX));
        GMLArray* sprites = getArray(self, cache.tileSprite);
        if (sprites != nullptr && RValue_toInt32(cellGet(sprites, position, 1)) == cache.sprSpike) hurtKris(ctx);
        Chapter5_setReal(self, cache.checkDamageFloor, 0);
    }
    scrollBackground(ctx, kris);
    if (RValue_toBool(Instance_getSelfVar(self, cache.endclimb)))
        Chapter5_setReal(self, cache.endclimbTimer, Chapter3_getReal(self, cache.endclimbTimer) + 1);

    if (!EQ(towerAngle, Chapter3_getReal(self, cache.towerAnglePrevious))) {
        Chapter5_setReal(self, cache.towerAnglePrevious, towerAngle);
        rebuildColumns(ctx, self, towerAngle, columns, appearance);
    }
    return true;
}

static int32_t findShader(VMContext* ctx, const char* name) {
    for (uint32_t i = 0; i < ctx->dataWin->shdr.count; i++) {
        const Shader* shader = &ctx->dataWin->shdr.shaders[i];
        if (shader->present && shader->name != nullptr && strcmp(shader->name, name) == 0) return (int32_t)i;
    }
    return -1;
}

void NativeChapter4RotatingTower_register(VMContext* ctx) {
    if (!Chapter3_bindBuiltin(ctx, &cache.makeColorHsv, "make_color_hsv") ||
        !Chapter3_bindBuiltin(ctx, &cache.instanceDestroy, "instance_destroy") ||
        !Chapter3_bindBuiltin(ctx, &cache.pointDistance, "point_distance") ||
        !Chapter3_bindBuiltin(ctx, &cache.pointDirection, "point_direction")) return;

#define OBJECT(field, name) if ((cache.field = Chapter3_findObject(ctx, name)) < 0) return;
    OBJECT(objKris, "obj_climb_kris") OBJECT(objMainchara, "obj_mainchara") OBJECT(objObstacle, "obj_climb_obstacle")
    OBJECT(objSetpathenemy, "obj_climb_setpathenemy")
    OBJECT(objEnemy, "obj_climb_enemy") OBJECT(objEyewater, "obj_climb_eyewaterenemy")
    OBJECT(objBucket, "obj_climb_waterbucket") OBJECT(objGenerator, "obj_climb_watergenerator")
    OBJECT(objClimbstarter, "obj_climbstarter") OBJECT(objEye, "obj_climb_immobileeye")
    OBJECT(objMover, "obj_climb_mover") OBJECT(objSpawner, "obj_climb_enemyspawner")
    OBJECT(objKiller, "obj_climb_enemykiller") OBJECT(objSusie, "obj_climb_susie")
    OBJECT(objGrowth, "obj_climb_evilgrowth") OBJECT(objFlash, "obj_oflash_tower")
    OBJECT(objCutHalf, "obj_afterimage_cut_half_tower") OBJECT(objBullet, "obj_rotating_bullet_new")
    OBJECT(objBackground, "obj_rotating_bg_controller_new") OBJECT(objTitan2, "obj_dw_churchc_titanclimb2")
    OBJECT(objChurchTower, "obj_dw_churchb_rotatingtower")
#undef OBJECT

#define SPRITE(field, name) if ((cache.field = Chapter3_findSprite(ctx, name)) < 0) return;
    SPRITE(sprNothing, "spr_nothing") SPRITE(sprSpike, "spr_climb_spike_2scale")
    SPRITE(sprTitan1, "spr_titanclimb1_static_tiles") SPRITE(sprTitan2, "spr_titanclimb2_static_tiles")
    SPRITE(sprChurch, "spr_churchb_rotatingtower_static_tiles") SPRITE(sprFountain, "bg_fountain1")
    SPRITE(sprEye, "spr_climb_eyeenemy_eye")
    SPRITE(sprBucket, "spr_climb_waterbucket") SPRITE(sprSplash, "spr_climb_waterbucket_splash")
    SPRITE(sprGradient, "spr_whitegradientdown_40")
#undef SPRITE
    cache.shaderDepth = findShader(ctx, "shd_fakedepth");
    cache.shaderFountain = findShader(ctx, "shd_fountaineffect");
    cache.debug = NativeScript_getGlobalVarID(ctx, "debug");

#define SELF_VAR(field, name) cache.field = NativeScript_getSelfVarID(ctx, name);
    SELF_VAR(tileWidth, "tile_width_fine") SELF_VAR(tileHeight, "tile_height_fine")
    SELF_VAR(columns, "horizontaltilecount") SELF_VAR(rows, "verticaltilecount") SELF_VAR(appearance, "appearance")
    SELF_VAR(useTilesets, "use_tilesets") SELF_VAR(tilesetCount, "tileset_count")
    SELF_VAR(towerX, "tower_x") SELF_VAR(towerY, "tower_y") SELF_VAR(towerYstart, "tower_ystart")
    SELF_VAR(towerXshake, "tower_xshake") SELF_VAR(towerYshake, "tower_yshake") SELF_VAR(towerRadius, "tower_radius")
    SELF_VAR(towerHeight, "tower_height") SELF_VAR(towerCircumference, "tower_circumference")
    SELF_VAR(towerAngle, "tower_angle") SELF_VAR(towerAnglePrevious, "tower_angle_prev2")
    SELF_VAR(towerAngleAdd, "tower_angle_add") SELF_VAR(towerAngleFineTune, "tower_angle_fine_tune")
    SELF_VAR(angleDifference, "tile_angle_difference") SELF_VAR(lastTileAngle, "last_tile_angle")
    SELF_VAR(tileX, "tile_x") SELF_VAR(tileXscale, "tile_xscale") SELF_VAR(tileVis, "tile_vis")
    SELF_VAR(tileColor, "tile_color") SELF_VAR(tileAngle, "tile_angle") SELF_VAR(tileSprite, "tile_sprite")
    SELF_VAR(tileIndex, "tile_index") SELF_VAR(tileDarkColor, "tile_dark_color") SELF_VAR(colBlend, "col_blend")
    SELF_VAR(validIndices, "valid_tile_indices") SELF_VAR(visibleIndices, "visible_indices")
    SELF_VAR(backfaceIndices, "backface_indices") SELF_VAR(eyeWidth, "eye_sprite_width")
    SELF_VAR(eyeHeight, "eye_sprite_height") SELF_VAR(krisX, "krisx") SELF_VAR(krisY, "krisy")
    SELF_VAR(krisTileX, "kristilex") SELF_VAR(krisTileY, "kristiley") SELF_VAR(checkDamageFloor, "checkdamagefloor")
    SELF_VAR(i, "i") SELF_VAR(climbstarter, "climbstarter_obj") SELF_VAR(destroyClimbstarter, "destroy_climbstarter")
    SELF_VAR(fallsApartCon, "tower_falls_apart_con") SELF_VAR(fallsApartIndex, "tower_falls_apart_i")
    SELF_VAR(endclimb, "endclimb") SELF_VAR(endclimbTimer, "endclimbtimer")
    SELF_VAR(height, "height") SELF_VAR(shakex, "shakex")
    SELF_VAR(angle, "angle") SELF_VAR(drawwater, "drawwater") SELF_VAR(enabled, "enabled")
    SELF_VAR(cullY, "tower_cull_y") SELF_VAR(eyex, "eyex") SELF_VAR(eyey, "eyey") SELF_VAR(eyetimer, "eyetimer")
    SELF_VAR(siner, "siner") SELF_VAR(flashspeed, "flashspeed") SELF_VAR(flash, "flash") SELF_VAR(width, "width")
    SELF_VAR(yo, "yo") SELF_VAR(faderate, "faderate") SELF_VAR(drawoffsety, "drawoffsety")
    SELF_VAR(onRotatingTower, "onrotatingtower") SELF_VAR(damage, "damage") SELF_VAR(damagecon, "damagecon")
    SELF_VAR(tunnelX, "tunnel_offset_x") SELF_VAR(tunnelY, "tunnel_offset_y")
#undef SELF_VAR

    VM_registerNativeScript(ctx, "gml_Object_obj_rotating_tower_controller_new_Draw_0", towerDraw);
    VM_registerNativeScript(ctx, "gml_Object_obj_rotating_tower_controller_new_Step_0", towerStep);
}
