#pragma once
#include "3ds_c3d_draw.h"

bool n3ds_c3dFxUsesGeometry(uint8_t kind);
void n3ds_c3dFxBindTev(N3DSC3DDrawContext* ctx);
bool n3ds_c3dFxFlush(N3DSC3DDrawContext* ctx);
N3DSC3DVertex* n3ds_c3dReserveScratch(
    N3DSC3DDrawContext* ctx, uint32_t vertexCount, uint32_t* outFirst);
