#include "../chapter5_native_common.h"

#ifdef PLATFORM_3DS
void C3D_clearColorGrades(void);
void C3D_setColorGrade(int32_t tpagIndex, const float matrix[12]);


// for the love of god dont change these unless you do the math, theyre hardcoded for a reason
// if you feel like checking my work (please do these could be slighlty off):
// 1. grab the 10 spr_luts from the chapter 5 win
// 2. given 8x8 grid 64x64 cells for every rgb∈(0, ..., 63), input is rgb/63 output is the pixel at x = (64)(b%8)+r, y = (64)(b/8)+g
// make sure your frame 0 is an identity matrix I HATE MATRICES I HATE MATRICES I HATE MATRICES 
// 3. solve for A = [RGB1](262,144(4)), Y = outputs, plug into numpy.linalg.lstsq(A, Y) and get the 12 coefficients row major for the 3x4 matrix
// 4: FINALLY we can plug in the 10 matrices into the kLutGrades array and we are done. i hate this so much
// i genuinely cannot think of a better way to do this.

static const float kLutGrades[][12] = {
    {1.0139f, 0.0000f, 0.0000f, -0.0070f, 0.0000f, 1.0139f, 0.0000f, -0.0070f, 0.0000f, 0.0000f, 1.0004f, -0.0003f},
    {0.9629f, 0.1115f, 0.0842f, 0.0493f, 0.1439f, 0.8139f, 0.0435f, -0.0206f, 0.0897f, 0.1399f, 0.6391f, 0.0821f},
    {1.0130f, 0.1638f, -0.0926f, 0.0055f, -0.0770f, 0.8656f, 0.1406f, -0.0094f, 0.1076f, -0.0591f, 0.6375f, -0.0085f},
    {0.5454f, 0.1705f, 0.1787f, 0.3594f, -0.0622f, 1.0270f, -0.0515f, -0.0300f, -0.0208f, -0.0874f, 0.4481f, -0.0523f},
    {0.7795f, -0.0840f, -0.0900f, 0.0121f, -0.0587f, 1.1719f, -0.0433f, 0.0239f, -0.0370f, -0.1385f, 0.8082f, 0.0172f},
    {1.0510f, 0.0000f, 0.0000f, -0.0044f, 0.0000f, 1.0139f, 0.0000f, -0.0070f, 0.0000f, 0.0000f, 1.0817f, 0.1515f},
    {1.1502f, 0.0257f, -0.0529f, 0.0512f, -0.1031f, 1.0442f, 0.0393f, -0.0054f, 0.0476f, -0.1072f, 0.8228f, 0.0032f},
    {0.7576f, 0.1685f, -0.1502f, 0.0066f, -0.1381f, 1.0042f, 0.1614f, 0.0268f, 0.0875f, -0.1099f, 1.0886f, 0.0985f},
    {1.0963f, -0.0615f, 0.0373f, 0.0091f, 0.0804f, 1.0161f, -0.0472f, -0.0048f, -0.0752f, 0.0794f, 0.5657f, 0.0015f},
    {1.1301f, 0.0000f, 0.0000f, 0.0567f, 0.0000f, 1.0139f, 0.0000f, -0.0070f, 0.0000f, 0.0000f, 1.0682f, 0.0079f},
};

void NativeChapter5LutGrades_register(VMContext* ctx) {
    C3D_clearColorGrades();
    if (!Chapter5_isGame(ctx)) return;
    int32_t spriteIndex = Chapter3_findSprite(ctx, "spr_luts");
    if (spriteIndex < 0) return;
    const Sprite* sprite = &ctx->dataWin->sprt.sprites[spriteIndex];
    uint32_t count = (uint32_t)(sizeof(kLutGrades) / sizeof(kLutGrades[0]));
    if (sprite->textureCount != count) return;
    for (uint32_t i = 0; i < count; ++i)
        C3D_setColorGrade(sprite->tpagIndices[i], kLutGrades[i]);
}
#else
void NativeChapter5LutGrades_register(MAYBE_UNUSED VMContext* ctx) {}
#endif
