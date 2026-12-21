#ifndef _CINNAMON_RIPPLE_NATIVE_COMMON_H_
#define _CINNAMON_RIPPLE_NATIVE_COMMON_H_

#include "nativeScripts/DELTARUNEChapter5/chapter5_native_common.h"

#include "renderer.h"

#ifdef PLATFORM_3DS
#include "3ds/3ds_renderer.h"
#endif

static inline void NativeRipple_drawBand(Renderer* renderer, GMLReal cx, GMLReal cy, GMLReal inner, GMLReal outer,
    GMLReal yratio, uint32_t color, float alpha, int32_t segments) {
    if (inner < 0) inner = 0;
    if (outer <= inner || alpha <= 0.0f) return;
#ifdef PLATFORM_3DS
    if (C3D_drawEllipseRing(renderer, (float)cx, (float)cy, (float)inner, (float)outer, (float)yratio, color, alpha)) return;
#endif
    GMLReal step = (GMLReal)(2.0 * M_PI) / segments;
    float previousInnerX = (float)(cx + inner), previousInnerY = (float)cy;
    float previousOuterX = (float)(cx + outer), previousOuterY = (float)cy;
    for (int32_t i = 1; i <= segments; ++i) {
        GMLReal c = GMLReal_cos(step * i), s = GMLReal_sin(step * i);
        float innerX = (float)(cx + inner * c), innerY = (float)(cy + inner * s / yratio);
        float outerX = (float)(cx + outer * c), outerY = (float)(cy + outer * s / yratio);
        renderer->vtable->drawTriangle(renderer, previousOuterX, previousOuterY, outerX, outerY,
            previousInnerX, previousInnerY, color, color, color, alpha, false);
        if (inner > 0) {
            renderer->vtable->drawTriangle(renderer, previousInnerX, previousInnerY, outerX, outerY,
                innerX, innerY, color, color, color, alpha, false);
        }
        previousInnerX = innerX;
        previousInnerY = innerY;
        previousOuterX = outerX;
        previousOuterY = outerY;
    }
}

#endif /* _CINNAMON_RIPPLE_NATIVE_COMMON_H_ */
