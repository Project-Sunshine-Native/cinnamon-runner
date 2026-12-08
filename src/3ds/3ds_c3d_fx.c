#include "3ds_c3d_fx.h"
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define FX_MAX_SOURCE_QUADS 32u
#define FX_MAX_TAPS 24
#define FX_CRT_COLS 16
#define FX_CRT_ROWS 24
#define FX_WAVE_COLS 64
#define FX_PINWHEEL_STRIP 4.0f
#define FX_PINWHEEL_MAX_POLY 12

typedef struct {
    N3DSC3DVertex v[4];
} FxQuad;

typedef struct {
    float x, y;
} FxPoint;

bool n3ds_c3dFxUsesGeometry(uint8_t kind) {
    return kind == N3DS_FX_CRT || kind == N3DS_FX_UNDERWATER || kind == N3DS_FX_PINWHEEL ||
        kind == N3DS_FX_MOTION_BLUR || kind == N3DS_FX_RADIAL_BLUR;
}

static uint8_t fxByte(float value) {
    if (!(value > 0.0f)) return 0u;
    if (value >= 1.0f) return 255u;
    return (uint8_t)(value * 255.0f + 0.5f);
}

static uint32_t fxColor(float r, float g, float b, float a) {
    return (uint32_t)fxByte(r) | ((uint32_t)fxByte(g) << 8) | ((uint32_t)fxByte(b) << 16) |
        ((uint32_t)fxByte(a) << 24);
}

static C3D_TexEnv* fxEnv(int stage) {
    C3D_TexEnv* env = C3D_GetTexEnv(stage);
    C3D_TexEnvInit(env);
    return env;
}

static void fxTevModulateBase(C3D_TexEnv* env) {
    C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
}

static void fxTevAlphaBase(C3D_TexEnv* env) {
    C3D_TexEnvSrc(env, C3D_Alpha, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(env, C3D_Alpha, GPU_MODULATE);
}

static GPU_TEVOP_RGB fxChannelOp(int channel, bool inverted) {
    static const GPU_TEVOP_RGB ops[3][2] = {
        {GPU_TEVOP_RGB_SRC_R, GPU_TEVOP_RGB_ONE_MINUS_SRC_R},
        {GPU_TEVOP_RGB_SRC_G, GPU_TEVOP_RGB_ONE_MINUS_SRC_G},
        {GPU_TEVOP_RGB_SRC_B, GPU_TEVOP_RGB_ONE_MINUS_SRC_B},
    };
    return ops[channel][inverted ? 1 : 0];
}

typedef struct {
    int channel;
    bool inverted;
    float c[3];
} FxGradeTerm;

static float fxMaxComponent(const float c[3]) {
    float m = c[0];
    if (c[1] > m) m = c[1];
    if (c[2] > m) m = c[2];
    return m;
}

static int fxBuildGrade(const N3DSC3DFx* fx, FxGradeTerm terms[6], float bias[3]) {
    float strength = fx->params[0][0];
    if (strength < 0.0f) strength = 0.0f;
    if (strength > 1.0f) strength = 1.0f;
    float m[3][3];
    for (int i = 0; i < 3; ++i) {
        for (int j = 0; j < 3; ++j)
            m[i][j] = strength * fx->grade[i * 4 + j] + (i == j ? 1.0f - strength : 0.0f);
        bias[i] = strength * fx->grade[i * 4 + 3];
    }
    int count = 0;
    for (int j = 0; j < 3; ++j) {
        float pos[3], neg[3];
        bool anyPos = false, anyNeg = false;
        for (int i = 0; i < 3; ++i) {
            pos[i] = m[i][j] > 0.0f ? m[i][j] : 0.0f;
            neg[i] = m[i][j] < 0.0f ? -m[i][j] : 0.0f;
            anyPos |= pos[i] > 0.002f;
            anyNeg |= neg[i] > 0.002f;
        }
        if (anyPos) {
            terms[count].channel = j;
            terms[count].inverted = false;
            memcpy(terms[count].c, pos, sizeof(pos));
            count++;
        }
        if (anyNeg) {
            terms[count].channel = j;
            terms[count].inverted = true;
            memcpy(terms[count].c, neg, sizeof(neg));
            for (int i = 0; i < 3; ++i)
                bias[i] -= neg[i];
            count++;
        }
    }
    while (count > 5) {
        int drop = -1;
        float dropMax = 0.0f;
        for (int t = 0; t < count; ++t) {
            if (!terms[t].inverted) continue;
            float tm = fxMaxComponent(terms[t].c);
            if (drop < 0 || tm < dropMax) {
                drop = t;
                dropMax = tm;
            }
        }
        if (drop < 0) drop = count - 1;
        for (int i = 0; i < 3; ++i)
            bias[i] += terms[drop].c[i] * 0.5f;
        for (int t = drop; t < count - 1; ++t)
            terms[t] = terms[t + 1];
        count--;
    }
    if (count == 0) {
        terms[0].channel = 0;
        terms[0].inverted = false;
        terms[0].c[0] = terms[0].c[1] = terms[0].c[2] = 0.0f;
        count = 1;
    }
    return count;
}

static void fxTevColorGrade(const N3DSC3DFx* fx) {
    FxGradeTerm terms[6];
    float bias[3];
    int count = fxBuildGrade(fx, terms, bias);
    for (int t = 0; t < count; ++t) {
        C3D_TexEnv* env = fxEnv(t);
        GPU_TEVOP_RGB op = fxChannelOp(terms[t].channel, terms[t].inverted);
        if (t == 0) {
            C3D_TexEnvSrc(env, C3D_RGB, GPU_TEXTURE0, GPU_CONSTANT, 0);
            C3D_TexEnvOpRgb(env, op, GPU_TEVOP_RGB_SRC_COLOR, 0);
            C3D_TexEnvFunc(env, C3D_RGB, GPU_MODULATE);
            fxTevAlphaBase(env);
        } else {
            C3D_TexEnvSrc(env, C3D_RGB, GPU_TEXTURE0, GPU_CONSTANT, GPU_PREVIOUS);
            C3D_TexEnvOpRgb(env, op, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR);
            C3D_TexEnvFunc(env, C3D_RGB, GPU_MULTIPLY_ADD);
        }
        C3D_TexEnvColor(env, fxColor(terms[t].c[0] * 0.5f, terms[t].c[1] * 0.5f,
            terms[t].c[2] * 0.5f, 1.0f));
    }
    C3D_TexEnv* env = fxEnv(count);
    C3D_TexEnvSrc(env, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, 0);
    C3D_TexEnvFunc(env, C3D_RGB, GPU_ADD_SIGNED);
    C3D_TexEnvScale(env, C3D_RGB, GPU_TEVSCALE_2);
    C3D_TexEnvColor(env, fxColor(bias[0] * 0.5f + 0.5f, bias[1] * 0.5f + 0.5f,
        bias[2] * 0.5f + 0.5f, 1.0f));
    for (int i = count + 1; i < 6; ++i)
        fxEnv(i);
}

static void fxTevTapAverage(void) {
    uint32_t third = fxColor(1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f);
    C3D_TexEnv* env = fxEnv(0);
    C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE0, GPU_CONSTANT, 0);
    C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
    C3D_TexEnvColor(env, third);
    env = fxEnv(1);
    C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE1, GPU_CONSTANT, GPU_PREVIOUS);
    C3D_TexEnvFunc(env, C3D_Both, GPU_MULTIPLY_ADD);
    C3D_TexEnvColor(env, third);
    env = fxEnv(2);
    C3D_TexEnvSrc(env, C3D_Both, GPU_TEXTURE2, GPU_CONSTANT, GPU_PREVIOUS);
    C3D_TexEnvFunc(env, C3D_Both, GPU_MULTIPLY_ADD);
    C3D_TexEnvColor(env, third);
    env = fxEnv(3);
    C3D_TexEnvSrc(env, C3D_Both, GPU_PREVIOUS, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(env, C3D_Both, GPU_MODULATE);
    fxEnv(4);
    fxEnv(5);
}

static void fxTevCrt(void) {
    C3D_TexEnv* env = fxEnv(0);
    C3D_TexEnvSrc(env, C3D_RGB, GPU_TEXTURE0, GPU_CONSTANT, 0);
    C3D_TexEnvFunc(env, C3D_RGB, GPU_MODULATE);
    C3D_TexEnvColor(env, 0xFF0000FFu);
    fxTevAlphaBase(env);
    env = fxEnv(1);
    C3D_TexEnvSrc(env, C3D_RGB, GPU_TEXTURE1, GPU_CONSTANT, GPU_PREVIOUS);
    C3D_TexEnvFunc(env, C3D_RGB, GPU_MULTIPLY_ADD);
    C3D_TexEnvColor(env, 0xFF00FF00u);
    env = fxEnv(2);
    C3D_TexEnvSrc(env, C3D_RGB, GPU_TEXTURE2, GPU_CONSTANT, GPU_PREVIOUS);
    C3D_TexEnvFunc(env, C3D_RGB, GPU_MULTIPLY_ADD);
    C3D_TexEnvColor(env, 0xFFFF0000u);
    env = fxEnv(3);
    C3D_TexEnvSrc(env, C3D_RGB, GPU_PREVIOUS, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(env, C3D_RGB, GPU_MODULATE);
    C3D_TexEnvScale(env, C3D_RGB, GPU_TEVSCALE_2);
    fxEnv(4);
    fxEnv(5);
}

void n3ds_c3dFxBindTev(N3DSC3DDrawContext* ctx) {
    const N3DSC3DFx* fx = &ctx->fx;
    const float* p0 = fx->params[0];
    C3D_TexEnv* env;
    switch (fx->kind) {
        case N3DS_FX_FORCE_COLOUR:
            env = fxEnv(0);
            C3D_TexEnvSrc(env, C3D_RGB, GPU_CONSTANT, GPU_TEXTURE0, 0);
            C3D_TexEnvOpRgb(env, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA, 0);
            C3D_TexEnvFunc(env, C3D_RGB, GPU_MODULATE);
            C3D_TexEnvColor(env, fxColor(p0[0], p0[1], p0[2], 1.0f));
            fxTevAlphaBase(env);
            for (int i = 1; i < 6; ++i)
                fxEnv(i);
            break;
        case N3DS_FX_SHADOW_BLEND: {
            uint32_t color = fxColor(p0[0], p0[1], p0[2], p0[3]);
            env = fxEnv(0);
            C3D_TexEnvSrc(env, C3D_RGB, GPU_CONSTANT, 0, 0);
            C3D_TexEnvColor(env, color);
            fxTevAlphaBase(env);
            for (int i = 1; i < 3; ++i) {
                env = fxEnv(i);
                C3D_TexEnvSrc(env, C3D_Alpha, GPU_CONSTANT, GPU_PREVIOUS, 0);
                C3D_TexEnvFunc(env, C3D_Alpha, GPU_SUBTRACT);
                C3D_TexEnvColor(env, color);
            }
            for (int i = 3; i < 6; ++i)
                fxEnv(i);
            break;
        }
        case N3DS_FX_FORCE_FULL_ALPHA:
            env = fxEnv(0);
            fxTevModulateBase(env);
            C3D_TexEnvScale(env, C3D_Alpha, GPU_TEVSCALE_4);
            for (int i = 1; i < 4; ++i) {
                env = fxEnv(i);
                C3D_TexEnvScale(env, C3D_Alpha, GPU_TEVSCALE_4);
            }
            fxEnv(4);
            fxEnv(5);
            break;
        case N3DS_FX_COLOR_GRADE:
            fxTevColorGrade(fx);
            break;
        case N3DS_FX_CRT:
            fxTevCrt();
            break;
        case N3DS_FX_UNDERWATER:
        case N3DS_FX_MOTION_BLUR:
        case N3DS_FX_RADIAL_BLUR:
            fxTevTapAverage();
            break;
        default:
            env = fxEnv(0);
            fxTevModulateBase(env);
            for (int i = 1; i < 6; ++i)
                fxEnv(i);
            break;
    }
}

static void fxWriteVertex(N3DSC3DVertex* out, float x, float y, float u, float v, uint8_t r,
    uint8_t g, uint8_t b, uint8_t a) {
    out->x = x;
    out->y = y;
    out->u = u;
    out->v = v;
    out->r = r;
    out->g = g;
    out->b = b;
    out->a = a;
}

static void fxQuadPos(const FxQuad* q, float nx, float ny, float* x, float* y) {
    const N3DSC3DVertex* v = q->v;
    *x = v[0].x + nx * (v[1].x - v[0].x) + ny * (v[2].x - v[0].x);
    *y = v[0].y + nx * (v[1].y - v[0].y) + ny * (v[2].y - v[0].y);
}

static void fxQuadUV(const FxQuad* q, float nx, float ny, float* u, float* v) {
    const N3DSC3DVertex* t = q->v;
    *u = t[0].u + nx * (t[1].u - t[0].u) + ny * (t[2].u - t[0].u);
    *v = t[0].v + nx * (t[1].v - t[0].v) + ny * (t[2].v - t[0].v);
}

static void fxQuadUVDelta(const FxQuad* q, float nx, float ny, float* du, float* dv) {
    const N3DSC3DVertex* t = q->v;
    *du = nx * (t[1].u - t[0].u) + ny * (t[2].u - t[0].u);
    *dv = nx * (t[1].v - t[0].v) + ny * (t[2].v - t[0].v);
}

static uint8_t fxLerpByte(uint8_t a, uint8_t b, uint8_t c, uint8_t d, float nx, float ny) {
    float top = (float)a + ((float)b - (float)a) * nx;
    float bottom = (float)c + ((float)d - (float)c) * nx;
    float value = top + (bottom - top) * ny;
    if (value <= 0.0f) return 0u;
    if (value >= 255.0f) return 255u;
    return (uint8_t)(value + 0.5f);
}

static void fxQuadColor(const FxQuad* q, float nx, float ny, uint8_t out[4]) {
    const N3DSC3DVertex* v = q->v;
    out[0] = fxLerpByte(v[0].r, v[1].r, v[2].r, v[3].r, nx, ny);
    out[1] = fxLerpByte(v[0].g, v[1].g, v[2].g, v[3].g, nx, ny);
    out[2] = fxLerpByte(v[0].b, v[1].b, v[2].b, v[3].b, nx, ny);
    out[3] = fxLerpByte(v[0].a, v[1].a, v[2].a, v[3].a, nx, ny);
}

static void fxBindExtraUnits(N3DSC3DDrawContext* ctx) {
    C3D_TexBind(1, ctx->currentTexture);
    C3D_TexBind(2, ctx->currentTexture);
}

static void fxReleaseExtraUnits(N3DSC3DDrawContext* ctx) {
    static const float zeroOffsets[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
    n3ds_c3dSetTexOffsets(ctx, zeroOffsets);
    C3D_TexBind(1, NULL);
    C3D_TexBind(2, NULL);
}

static void fxDrawTapPasses(N3DSC3DDrawContext* ctx, const FxQuad* ref, uint32_t first,
    uint32_t count, bool indexed, const float taps[][2], int tapCount) {
    if (tapCount < 1) tapCount = 1;
    int passes = (tapCount + 2) / 3;
    n3ds_c3dPrepareDraw(ctx);
    fxBindExtraUnits(ctx);
    for (int pass = 0; pass < passes; ++pass) {
        float offsets[6];
        for (int t = 0; t < 3; ++t) {
            int index = pass * 3 + t;
            float nx = index < tapCount ? taps[index][0] : 0.0f;
            float ny = index < tapCount ? taps[index][1] : 0.0f;
            fxQuadUVDelta(ref, nx, ny, &offsets[t * 2], &offsets[t * 2 + 1]);
        }
        if (pass > 0) {
            C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_CONSTANT_ALPHA,
                GPU_ONE_MINUS_CONSTANT_ALPHA, GPU_CONSTANT_ALPHA, GPU_ONE_MINUS_CONSTANT_ALPHA);
            C3D_BlendingColor((uint32_t)fxByte(1.0f / (float)(pass + 1)) << 24);
        }
        n3ds_c3dSetTexOffsets(ctx, offsets);
        n3ds_c3dDrawRange(ctx, first, count, indexed);
    }
    fxReleaseExtraUnits(ctx);
    if (passes > 1) ctx->stateDirty = true;
}

static float fxCrtRandom(float x, float y) {
    float value = cosf(x * 83.4827f + y * 92.2842f) * 43758.5453123f;
    return value - floorf(value);
}

static float fxSmoothstep(float edge0, float edge1, float x) {
    float t = (x - edge0) / (edge1 - edge0);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

static float fxCrtRollLine(float y, float time) {
    float x = y * 3.0f - time * 0.5f;
    float f = cosf(x) * cosf(x * 2.35f + 1.1f) * cosf(x * 4.45f + 2.3f);
    return fxSmoothstep(0.5f, 0.9f, f) * 0.4f;
}

static float fxCrtVignette(float x, float y) {
    float t = x * (1.0f - x) * y * (1.0f - y) * 15.0f;
    if (t <= 0.0f) return 0.0f;
    return powf(t, 0.42f);
}

static void fxCrtUnwarp(float sx, float sy, float* qx, float* qy) {
    float dx = (sx - 0.5f) * 1.024f;
    float dy = (sy - 0.5f) * 1.024f;
    float target = sqrtf(dx * dx + dy * dy);
    if (target < 1e-6f) {
        *qx = 0.5f;
        *qy = 0.5f;
        return;
    }
    float r = target;
    for (int i = 0; i < 5; ++i) {
        float r4 = r * r * r * r;
        r -= (r + 0.6f * r4 * r - target) / (1.0f + 3.0f * r4);
    }
    float k = r / target;
    *qx = 0.5f + dx * k;
    *qy = 0.5f + dy * k;
}

static uint32_t fxGenCrt(const N3DSC3DFx* fx, const FxQuad* src, uint32_t quadCount,
    N3DSC3DVertex* out) {
    float time = fx->params[0][0];
    float aberration = fx->params[1][0];
    float timeFract = time - floorf(time);
    static float gridX[FX_CRT_ROWS + 1][FX_CRT_COLS + 1];
    static float gridY[FX_CRT_ROWS + 1][FX_CRT_COLS + 1];
    static uint8_t gridShade[FX_CRT_ROWS + 1][FX_CRT_COLS + 1];
    float rowShift[FX_CRT_ROWS];
    for (int j = 0; j < FX_CRT_ROWS; ++j) {
        float rowY = ((float)j + 0.5f) / (float)FX_CRT_ROWS;
        float line = fxCrtRollLine(rowY, time);
        float noise = fxCrtRandom(rowY + timeFract, rowY + timeFract);
        rowShift[j] = noise * (0.25f + line * 6.0f) / 640.0f - aberration / 640.0f;
    }
    uint32_t written = 0;
    for (uint32_t qi = 0; qi < quadCount; ++qi) {
        const FxQuad* q = &src[qi];
        uint8_t alpha = q->v[0].a;
        float cu, cv;
        fxQuadUV(q, 0.5f, 0.5f, &cu, &cv);
        for (int k = 0; k < 4; ++k)
            fxWriteVertex(&out[written + k], q->v[k].x, q->v[k].y, cu, cv, 0, 0, 0, alpha);
        written += 4;
        for (int j = 0; j <= FX_CRT_ROWS; ++j) {
            float sy = (float)j / (float)FX_CRT_ROWS;
            float line = fxCrtRollLine(sy, time);
            for (int i = 0; i <= FX_CRT_COLS; ++i) {
                float sx = (float)i / (float)FX_CRT_COLS;
                float qx, qy;
                fxCrtUnwarp(sx, sy, &qx, &qy);
                fxQuadPos(q, qx, qy, &gridX[j][i], &gridY[j][i]);
                float shade = 0.901f * 0.6f * (2.44f + 3.0f * line) * fxCrtVignette(sx, sy);
                gridShade[j][i] = fxByte(shade * 0.5f);
            }
        }
        for (int j = 0; j < FX_CRT_ROWS; ++j) {
            for (int i = 0; i < FX_CRT_COLS; ++i) {
                for (int k = 0; k < 4; ++k) {
                    int gi = i + (k & 1);
                    int gj = j + (k >> 1);
                    float sx = (float)gi / (float)FX_CRT_COLS + rowShift[j];
                    float sy = (float)gj / (float)FX_CRT_ROWS;
                    float u, v;
                    fxQuadUV(q, sx, sy, &u, &v);
                    uint8_t shade = gridShade[gj][gi];
                    fxWriteVertex(&out[written + k], gridX[gj][gi], gridY[gj][gi], u, v, shade,
                        shade, shade, alpha);
                }
                written += 4;
            }
        }
    }
    return written;
}

static uint32_t fxGenWave(const N3DSC3DFx* fx, const FxQuad* src, uint32_t quadCount,
    N3DSC3DVertex* out) {
    float radius = fx->params[1][0];
    float time = fx->params[2][0];
    float amplitude = radius / 3.0f / 240.0f;
    uint32_t written = 0;
    for (uint32_t qi = 0; qi < quadCount; ++qi) {
        const FxQuad* q = &src[qi];
        for (int c = 0; c < FX_WAVE_COLS; ++c) {
            for (int k = 0; k < 4; ++k) {
                float nx = (float)(c + (k & 1)) / (float)FX_WAVE_COLS;
                float ny = (float)(k >> 1);
                float shift = amplitude * sinf(time + nx * (320.0f / 6.0f));
                float x, y, u, v;
                uint8_t color[4];
                fxQuadPos(q, nx, ny, &x, &y);
                fxQuadUV(q, nx, ny + shift, &u, &v);
                fxQuadColor(q, nx, ny, color);
                fxWriteVertex(&out[written + k], x, y, u, v, color[0], color[1], color[2],
                    color[3]);
            }
            written += 4;
        }
    }
    return written;
}

static void fxProjectionMap(const N3DSC3DDrawContext* ctx, float width, float height,
    float map[6]) {
    const C3D_Mtx* m = &ctx->projection;
    int rowX = fabsf(m->r[0].x) >= fabsf(m->r[1].x) ? 0 : 1;
    int rowY = 1 - rowX;
    float sx = m->r[rowX].x < 0.0f ? -1.0f : 1.0f;
    float sy = m->r[rowY].y > 0.0f ? -1.0f : 1.0f;
    float hx = width * 0.5f;
    float hy = height * 0.5f;
    map[0] = sx * m->r[rowX].x * hx;
    map[1] = sx * m->r[rowX].y * hx;
    map[2] = (sx * (m->r[rowX].z * 0.5f + m->r[rowX].w) + 1.0f) * hx;
    map[3] = -sy * m->r[rowY].x * hy;
    map[4] = -sy * m->r[rowY].y * hy;
    map[5] = (1.0f - sy * (m->r[rowY].z * 0.5f + m->r[rowY].w)) * hy;
}

static int fxClip(const FxPoint* in, int count, FxPoint* out, float a, float b, float c) {
    int written = 0;
    for (int i = 0; i < count; ++i) {
        FxPoint p = in[i];
        FxPoint n = in[(i + 1) % count];
        float dp = a * p.x + b * p.y + c;
        float dn = a * n.x + b * n.y + c;
        if (dp >= 0.0f) out[written++] = p;
        if ((dp >= 0.0f) != (dn >= 0.0f)) {
            float t = dp / (dp - dn);
            out[written].x = p.x + (n.x - p.x) * t;
            out[written].y = p.y + (n.y - p.y) * t;
            written++;
        }
        if (written >= FX_PINWHEEL_MAX_POLY - 1) break;
    }
    return written;
}

static uint32_t fxPinwheelCapacity(
    const N3DSC3DDrawContext* ctx, const FxQuad* src, uint32_t quadCount, float map[6]) {
    float width, height;
    if (ctx->targetSize == NULL || !ctx->targetSize(ctx->finishDrawsUser, &width, &height) ||
        width <= 0.0f || height <= 0.0f)
        return 0u;
    fxProjectionMap(ctx, width, height, map);
    uint32_t total = 0;
    for (uint32_t qi = 0; qi < quadCount; ++qi) {
        float minY = 0.0f, maxY = 0.0f;
        for (int k = 0; k < 4; ++k) {
            float py = map[3] * src[qi].v[k].x + map[4] * src[qi].v[k].y + map[5];
            if (k == 0 || py < minY) minY = py;
            if (k == 0 || py > maxY) maxY = py;
        }
        float strips = (maxY - minY) / FX_PINWHEEL_STRIP + 2.0f;
        if (strips > 1024.0f) strips = 1024.0f;
        total += (uint32_t)strips * (uint32_t)((FX_PINWHEEL_MAX_POLY - 2) * 3);
    }
    return total;
}

static uint32_t fxGenPinwheel(const N3DSC3DFx* fx, const FxQuad* src, uint32_t quadCount,
    const float map[6], N3DSC3DVertex* out, uint32_t capacity) {
    const float degToRad = (float)M_PI / 180.0f;
    float baseAngle = fx->params[0][0];
    float time = fx->params[1][0];
    float wavyness = fx->params[2][0];
    float centerAngle = (baseAngle + 180.0f) * degToRad;
    float ax = cosf(centerAngle - 60.0f * degToRad);
    float ay = sinf(centerAngle - 60.0f * degToRad);
    float bx = cosf(centerAngle + 60.0f * degToRad);
    float by = sinf(centerAngle + 60.0f * degToRad);
    const float cx = 160.0f;
    const float cy = 120.0f;
    uint32_t written = 0;
    for (uint32_t qi = 0; qi < quadCount; ++qi) {
        const FxQuad* q = &src[qi];
        FxPoint corner[4];
        for (int k = 0; k < 4; ++k) {
            corner[k].x = map[0] * q->v[k].x + map[1] * q->v[k].y + map[2];
            corner[k].y = map[3] * q->v[k].x + map[4] * q->v[k].y + map[5];
        }
        float e1x = corner[1].x - corner[0].x, e1y = corner[1].y - corner[0].y;
        float e2x = corner[2].x - corner[0].x, e2y = corner[2].y - corner[0].y;
        float det = e1x * e2y - e1y * e2x;
        if (fabsf(det) < 1e-6f) continue;
        float inv = 1.0f / det;
        FxPoint quadPoly[4] = {corner[0], corner[1], corner[3], corner[2]};
        float minY = corner[0].y, maxY = corner[0].y;
        for (int k = 1; k < 4; ++k) {
            if (corner[k].y < minY) minY = corner[k].y;
            if (corner[k].y > maxY) maxY = corner[k].y;
        }
        float stripStart = floorf(minY / FX_PINWHEEL_STRIP) * FX_PINWHEEL_STRIP;
        uint8_t color[4] = {q->v[0].r, q->v[0].g, q->v[0].b, q->v[0].a};
        for (float y0 = stripStart; y0 < maxY; y0 += FX_PINWHEEL_STRIP) {
            float y1 = y0 + FX_PINWHEEL_STRIP;
            FxPoint polyA[FX_PINWHEEL_MAX_POLY], polyB[FX_PINWHEEL_MAX_POLY];
            int n = fxClip(quadPoly, 4, polyA, 0.0f, 1.0f, -y0);
            n = fxClip(polyA, n, polyB, 0.0f, -1.0f, y1);
            n = fxClip(polyB, n, polyA, -ay, -ax, ay * cx + ax * cy);
            n = fxClip(polyA, n, polyB, by, bx, -(by * cx + bx * cy));
            if (n < 3) continue;
            if (written + (uint32_t)(n - 2) * 3u > capacity) return written;
            float yc = (y0 + y1) * 0.5f;
            float shift = (sinf(time + yc * 0.125f) - sinf(time + yc * 0.075f)) * 0.0025f *
                wavyness;
            for (int t = 1; t < n - 1; ++t) {
                const FxPoint* tri[3] = {&polyB[0], &polyB[t], &polyB[t + 1]};
                for (int k = 0; k < 3; ++k) {
                    float rx = tri[k]->x - corner[0].x;
                    float ry = tri[k]->y - corner[0].y;
                    float nx = (rx * e2y - ry * e2x) * inv;
                    float ny = (e1x * ry - e1y * rx) * inv;
                    float x, y, u, v;
                    fxQuadPos(q, nx, ny, &x, &y);
                    fxQuadUV(q, nx + shift, ny, &u, &v);
                    fxWriteVertex(&out[written++], x, y, u, v, color[0], color[1], color[2],
                        color[3]);
                }
            }
        }
    }
    return written;
}

static int fxUnderwaterTaps(const N3DSC3DFx* fx, float taps[][2]) {
    float angle = fx->params[0][0];
    float radius = fx->params[1][0];
    float dx = cosf(angle) * radius / 320.0f;
    float dy = sinf(angle) * radius / 240.0f;
    int count = 0;
    taps[count][0] = 0.0f;
    taps[count][1] = 0.0f;
    count++;
    for (int i = 1; i <= 5; ++i) {
        float s = (float)i / 5.0f;
        taps[count][0] = dx * s;
        taps[count][1] = dy * s;
        count++;
        taps[count][0] = -dx * s;
        taps[count][1] = -dy * s;
        count++;
    }
    taps[count][0] = 0.0f;
    taps[count][1] = 0.0f;
    return count + 1;
}

static int fxMotionTaps(const N3DSC3DFx* fx, float taps[][2]) {
    int samples = (int)floorf(fx->params[1][0] + 0.5f);
    if (samples < 1) samples = 1;
    if (samples > 128) samples = 128;
    int count = samples > FX_MAX_TAPS ? FX_MAX_TAPS : samples;
    float half = (float)(samples - 1) * 0.5f;
    for (int i = 0; i < count; ++i) {
        float index = count == samples ? (float)i
                                       : (float)i * (float)(samples - 1) / (float)(count - 1);
        taps[i][0] = fx->params[0][0] * (index - half);
        taps[i][1] = fx->params[0][1] * (index - half);
    }
    return count;
}

static int fxRadialTaps(const N3DSC3DFx* fx, float taps[][2]) {
    float texW = fx->params[0][0] > 0.0f ? fx->params[0][0] : 320.0f;
    float texH = fx->params[0][1] > 0.0f ? fx->params[0][1] : 240.0f;
    float radius = fx->params[1][0];
    int samples = (int)floorf(fx->params[2][0] + 0.5f);
    if (samples < 1) samples = 1;
    if (samples > FX_MAX_TAPS) samples = FX_MAX_TAPS;
    float scale = radius / sqrtf(fx->params[2][0] > 1.0f ? fx->params[2][0] : 1.0f);
    float rx = 0.6f * scale;
    float ry = 0.8f * scale;
    float current = 1.0f;
    for (int i = 0; i < samples; ++i) {
        current += 1.0f / current;
        float nx = rx * -0.7373688f + ry * -0.6754904f;
        float ny = rx * 0.6754904f + ry * -0.7373688f;
        rx = nx;
        ry = ny;
        taps[i][0] = rx * (current - 1.0f) / texW;
        taps[i][1] = ry * (current - 1.0f) / texH;
    }
    return samples;
}

bool n3ds_c3dFxFlush(N3DSC3DDrawContext* ctx) {
    if (!ctx->batchIndexedQuads || (ctx->vertexCount & 3u) != 0u) return false;
    uint32_t quadCount = ctx->vertexCount / 4u;
    if (quadCount == 0u || quadCount > FX_MAX_SOURCE_QUADS) return false;
    static FxQuad src[FX_MAX_SOURCE_QUADS];
    memcpy(src, ctx->vertexBuffer + ctx->streamVertexOffset, sizeof(FxQuad) * quadCount);
    const N3DSC3DFx* fx = &ctx->fx;
    float taps[FX_MAX_TAPS + 2][2];
    int tapCount;

    if (fx->kind == N3DS_FX_MOTION_BLUR || fx->kind == N3DS_FX_RADIAL_BLUR) {
        tapCount = fx->kind == N3DS_FX_MOTION_BLUR ? fxMotionTaps(fx, taps)
                                                   : fxRadialTaps(fx, taps);
        uint32_t first = ctx->streamVertexOffset;
        uint32_t count = ctx->vertexCount;
        fxDrawTapPasses(ctx, &src[0], first, count, true, (const float(*)[2])taps, tapCount);
        ctx->streamVertexOffset += count;
        return true;
    }

    if (fx->kind == N3DS_FX_UNDERWATER) {
        uint32_t needed = quadCount * FX_WAVE_COLS * 4u;
        uint32_t first;
        N3DSC3DVertex* out = n3ds_c3dReserveScratch(ctx, needed, &first);
        if (out == NULL) return false;
        uint32_t written = fxGenWave(fx, src, quadCount, out);
        tapCount = fxUnderwaterTaps(fx, taps);
        if (fabsf(fx->params[1][0]) < 0.001f) tapCount = 1;
        fxDrawTapPasses(ctx, &src[0], first, written, true, (const float(*)[2])taps, tapCount);
        ctx->streamVertexOffset = first + written;
        return true;
    }

    if (fx->kind == N3DS_FX_CRT) {
        uint32_t needed = quadCount * (4u + FX_CRT_COLS * FX_CRT_ROWS * 4u);
        uint32_t first;
        N3DSC3DVertex* out = n3ds_c3dReserveScratch(ctx, needed, &first);
        if (out == NULL) return false;
        uint32_t written = fxGenCrt(fx, src, quadCount, out);
        float aberration = fx->params[1][0];
        float offsets[6] = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        fxQuadUVDelta(&src[0], aberration / 640.0f, aberration / 960.0f, &offsets[2],
            &offsets[3]);
        fxQuadUVDelta(&src[0], aberration * 2.0f / 640.0f, 0.0f, &offsets[4], &offsets[5]);
        n3ds_c3dPrepareDraw(ctx);
        fxBindExtraUnits(ctx);
        n3ds_c3dSetTexOffsets(ctx, offsets);
        n3ds_c3dDrawRange(ctx, first, written, true);
        fxReleaseExtraUnits(ctx);
        ctx->streamVertexOffset = first + written;
        return true;
    }

    if (fx->kind == N3DS_FX_PINWHEEL) {
        float map[6];
        uint32_t needed = fxPinwheelCapacity(ctx, src, quadCount, map);
        if (needed == 0u) return false;
        uint32_t first;
        N3DSC3DVertex* out = n3ds_c3dReserveScratch(ctx, needed, &first);
        if (out == NULL) return false;
        uint32_t written = fxGenPinwheel(fx, src, quadCount, map, out, needed);
        if (written > 0u) {
            n3ds_c3dPrepareDraw(ctx);
            n3ds_c3dDrawRange(ctx, first, written, false);
        }
        ctx->streamVertexOffset = first + written;
        return true;
    }
    return false;
}
