#ifndef _CINNAMON_CHAPTER3_OSSAFE_H_
#define _CINNAMON_CHAPTER3_OSSAFE_H_

#include "nativeScripts/native_runtime.h"

bool NativeChapter3Ossafe_bind(VMContext* ctx);
void Chapter3_ossafeFillRectangle(VMContext* ctx, GMLReal x1, GMLReal y1, GMLReal x2, GMLReal y2, RValue outline);
void Chapter3_ossafeFillRectangleColor(VMContext* ctx, GMLReal x1, GMLReal y1, GMLReal x2, GMLReal y2,
    RValue col1, RValue col2, RValue col3, RValue col4, RValue outline);

#endif /* _CINNAMON_CHAPTER3_OSSAFE_H_ */
