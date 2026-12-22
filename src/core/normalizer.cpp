#include "unified_upscaler.h"

#include <algorithm>
#include <cmath>

namespace {
const UnifiedBackendOps* g_backend = nullptr;
}

extern "C" {

void unified_register_backend(const UnifiedBackendOps* ops) {
    g_backend = ops;
}

const UnifiedBackendOps* unified_get_backend(void) {
    return g_backend;
}

void unified_compute_mv_scale(
    bool isNdcVelocity,
    bool flipY,
    uint32_t refWidth,
    uint32_t refHeight,
    float userScaleX,
    float userScaleY,
    float* outScaleX,
    float* outScaleY
) {
    float sx = userScaleX;
    float sy = userScaleY;

    if (isNdcVelocity) {
        /* NDC spans [-1, 1] (width 2), texture pixel coordinates span [0, W] with Y-down */
        sx *= 0.5f * static_cast<float>(refWidth);
        sy *= -0.5f * static_cast<float>(refHeight);
    }

    if (flipY) {
        sy = -sy;
    }

    if (outScaleX) *outScaleX = sx;
    if (outScaleY) *outScaleY = sy;
}

void unified_clamp_subrect(
    uint32_t requestedWidth,
    uint32_t requestedHeight,
    uint32_t maxWidth,
    uint32_t maxHeight,
    uint32_t* outWidth,
    uint32_t* outHeight
) {
    const uint32_t safeMaxW = std::max<uint32_t>(1u, maxWidth);
    const uint32_t safeMaxH = std::max<uint32_t>(1u, maxHeight);

    const uint32_t w = (requestedWidth == 0) ? safeMaxW : std::min(requestedWidth, safeMaxW);
    const uint32_t h = (requestedHeight == 0) ? safeMaxH : std::min(requestedHeight, safeMaxH);

    if (outWidth) *outWidth = w;
    if (outHeight) *outHeight = h;
}

uint32_t unified_clamp_fg_interpolated_frames(uint32_t requestedFrames) {
    /* MetalFX MTL4FXFrameInterpolator natively produces 1 interpolated frame (2x).
     * Clamp XeSS 3 Multi-Frame Generation (2x–4x) to 1 to prevent swapchain desync. */
    if (requestedFrames == 0) {
        return 0;
    }
    return 1;
}

void unified_calc_render_resolution(
    uint32_t outputWidth,
    uint32_t outputHeight,
    float scaleFactor,
    uint32_t* outInputWidth,
    uint32_t* outInputHeight
) {
    const float safeScale = std::max(1.0f, scaleFactor);
    uint32_t w = static_cast<uint32_t>(std::lround(static_cast<float>(outputWidth) / safeScale));
    uint32_t h = static_cast<uint32_t>(std::lround(static_cast<float>(outputHeight) / safeScale));

    /* Align to even pixel dimensions for temporal history buffers */
    w = std::max<uint32_t>(2u, w & ~1u);
    h = std::max<uint32_t>(2u, h & ~1u);

    if (outInputWidth) *outInputWidth = w;
    if (outInputHeight) *outInputHeight = h;
}

} /* extern "C" */
