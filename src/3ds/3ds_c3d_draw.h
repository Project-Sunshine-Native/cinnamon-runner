#pragma once
#include "../matrix_math.h"
#include <3ds.h>
#include <citro3d.h>

typedef struct {
    float x;
    float y;
    float u;
    float v;
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} N3DSC3DVertex;

typedef struct {
    float x;
    float y;
} N3DSVec2;

typedef struct {
    float u;
    float v;
} N3DSUV;

typedef struct {
    N3DSVec2 pos;
    N3DSUV uv;
} N3DSVertex;

typedef enum {
    N3DS_FX_NONE = 0,
    N3DS_FX_FORCE_COLOUR,
    N3DS_FX_SHADOW_BLEND,
    N3DS_FX_FORCE_FULL_ALPHA,
    N3DS_FX_COLOR_GRADE,
    N3DS_FX_CRT,
    N3DS_FX_UNDERWATER,
    N3DS_FX_PINWHEEL,
    N3DS_FX_MOTION_BLUR,
    N3DS_FX_RADIAL_BLUR,
    N3DS_FX_PAL_SWAP,
    N3DS_FX_HSV,
    N3DS_FX_KIND_COUNT
} N3DSFxKind;

typedef struct {
    uint8_t kind;
    float params[4][4];
    float grade[12];
} N3DSC3DFx;

typedef struct {
    DVLB_s* dvlb;
    shaderProgram_s shaderProg;
    C3D_AttrInfo attrInfo;
    C3D_BufInfo bufInfo;
    int uLocProjection;
    int uLocTexelBias;
    int uLocTexOff[3];
    shaderProgram_s ringProg;
    C3D_AttrInfo ringAttrInfo;
    C3D_BufInfo ringBufInfo;
    float* ringMesh;
    uint16_t ringVertexCount;
    bool ringReady;
    int uLocRingProjection;
    int uLocRingCenter;
    int uLocRingAxes;
    int uLocRingRadii;
    int uLocRingColor;
    uint16_t texelBiasWidth;
    uint16_t texelBiasHeight;
    bool texelBiasNearest;
    C3D_Mtx projection;
    C3D_Tex whiteTex;
    bool whiteTexReady;
    N3DSC3DVertex* vertexBuffer;
    N3DSC3DVertex* vertices;
    uint16_t* quadIndexBuffer;
    uint16_t* triangleIndexBuffer;
    uint32_t vertexCapacity;
    uint32_t quadCapacity;
    uint32_t streamVertexCapacity;
    uint32_t streamVertexOffset;
    uint32_t submitVertexOffset;
    uint32_t vertexCount;
    C3D_Tex* currentTexture;
    C3D_Tex* boundTexture;
    C3D_Tex boundTextureState;
    bool blendEnabled;
    bool premultiplyAlpha;
    bool fogEnabled;
    uint32_t fogColor;
    GPU_BLENDEQUATION blendColorEq;
    GPU_BLENDEQUATION blendAlphaEq;
    GPU_BLENDFACTOR blendSrcColor;
    GPU_BLENDFACTOR blendDstColor;
    GPU_BLENDFACTOR blendSrcAlpha;
    GPU_BLENDFACTOR blendDstAlpha;
    bool alphaTestEnabled;
    GPU_TESTFUNC alphaTestFunc;
    int alphaTestRef;
    uint8_t colorMask;
    bool batchIndexedQuads;
    bool texFilter;
    bool forceNearest;
    bool batchTexFilter;
    bool bufferDirty;
    bool stateDirty;
    bool projectionDirty;
    bool frameActive;
    bool framePending;
    u64 frameWaitTicks;
    float previousGpuMs;
    void (*finishDraws)(void* user);
    void* finishDrawsUser;
    bool (*targetSize)(void* user, float* width, float* height);
    // Eyes 0 and 1 are used for each draw, and -1 puts things back to normal
    bool (*selectStereoEye)(void* user, int eye, C3D_Mtx* projection, C3D_Tex** texture);
    N3DSC3DFx fx;
    bool fxTevDirty;
} N3DSC3DDrawContext;

bool n3ds_c3dInit(N3DSC3DDrawContext* ctx, uint32_t maxQuads);
void n3ds_c3dDestroy(N3DSC3DDrawContext* ctx);
void n3ds_c3dBeginFrame(N3DSC3DDrawContext* ctx);
void n3ds_c3dAcquireFrame(N3DSC3DDrawContext* ctx);
void n3ds_c3dEndFrame(N3DSC3DDrawContext* ctx);
void n3ds_c3dUpdateProjection(N3DSC3DDrawContext* ctx, float width, float height);
void n3ds_c3dSetSurfaceProj(N3DSC3DDrawContext* ctx, float width, float height);
void n3ds_c3dSetProjectionC3D(N3DSC3DDrawContext* ctx, const C3D_Mtx* matrix);
void n3ds_c3dSetProjectionMatrix(N3DSC3DDrawContext* ctx, const Matrix4f* matrix);
void n3ds_c3dSetBlend(N3DSC3DDrawContext* ctx, bool enabled, GPU_BLENDEQUATION colorEq,
    GPU_BLENDEQUATION alphaEq, GPU_BLENDFACTOR srcColor, GPU_BLENDFACTOR dstColor,
    GPU_BLENDFACTOR srcAlpha, GPU_BLENDFACTOR dstAlpha);
void n3ds_c3dSetAlphaTest(N3DSC3DDrawContext* ctx, bool enabled, GPU_TESTFUNC func, int ref);
void n3ds_c3dSetPremultiplyAlpha(N3DSC3DDrawContext* ctx, bool enabled);
void n3ds_c3dSetFog(N3DSC3DDrawContext* ctx, bool enabled, uint32_t color);
void n3ds_c3dSetFx(N3DSC3DDrawContext* ctx, const N3DSC3DFx* fx);
void n3ds_c3dPrepareDraw(N3DSC3DDrawContext* ctx);
void n3ds_c3dDrawRange(
    N3DSC3DDrawContext* ctx, uint32_t firstVertex, uint32_t vertexCount, bool indexedQuads);
void n3ds_c3dSetTexOffsets(N3DSC3DDrawContext* ctx, const float offsets[6]);
bool n3ds_c3dRing(N3DSC3DDrawContext* ctx, float centerX, float centerY, const float axes[4],
    float inner, float outer, uint32_t color);
void n3ds_c3dSetTexFilter(N3DSC3DDrawContext* ctx, bool linear);
void n3ds_c3dSetColorMask(N3DSC3DDrawContext* ctx, bool red, bool green, bool blue, bool alpha);
void n3ds_c3dFlush(N3DSC3DDrawContext* ctx);
void n3ds_c3dInvalidateTexture(N3DSC3DDrawContext* ctx, C3D_Tex* tex);
void n3ds_c3dFrameSplit(N3DSC3DDrawContext* ctx);
N3DSC3DVertex* n3ds_c3dBeginQuads(
    N3DSC3DDrawContext* ctx, C3D_Tex* tex, uint32_t quadCount);
N3DSC3DVertex* n3ds_c3dBeginVertices(
    N3DSC3DDrawContext* ctx, C3D_Tex* tex, uint32_t vertexCount);
void n3ds_c3dCommitVertices(N3DSC3DDrawContext* ctx, uint32_t vertexCount);
void n3ds_c3dQuad(N3DSC3DDrawContext* ctx, C3D_Tex* tex,
    const N3DSVertex vertices[4], uint32_t color);
void n3ds_c3dQuadGradientUV(N3DSC3DDrawContext* ctx, C3D_Tex* tex,
    const N3DSVertex vertices[4], const uint32_t colors[4]);
void n3ds_c3dLineQuad(N3DSC3DDrawContext* ctx, const N3DSVec2 quad[4],
    uint32_t color1, uint32_t color2);
void n3ds_c3dTriangle(N3DSC3DDrawContext* ctx, C3D_Tex* tex,
    const N3DSVertex vertices[3], const uint32_t colors[3]);
void n3ds_c3dSolidRect(N3DSC3DDrawContext* ctx, N3DSVec2 pos, N3DSVec2 size, uint32_t color);
uint32_t n3ds_c3dClearColor(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
