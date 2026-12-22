#include "unified_upscaler.h"
#include "xess_abi.h"

#include <memory>

struct _xess_context_handle_t {
    void* device = nullptr;
    void* backendCtx = nullptr;
    uint32_t outputWidth = 0;
    uint32_t outputHeight = 0;
    uint32_t maxInputWidth = 0;
    uint32_t maxInputHeight = 0;
    uint32_t initFlags = 0;
    float velocityScaleX = 1.0f;
    float velocityScaleY = 1.0f;
    float jitterScaleX = 1.0f;
    float jitterScaleY = 1.0f;
    float exposureMultiplier = 1.0f;
    bool initialized = false;
};

namespace {

float quality_to_scale(xess_quality_settings_t q) {
    switch (q) {
        case XESS_QUALITY_SETTING_AA:                 return 1.0f;
        case XESS_QUALITY_SETTING_ULTRA_QUALITY_PLUS: return 1.3f;
        case XESS_QUALITY_SETTING_ULTRA_QUALITY:      return 1.5f;
        case XESS_QUALITY_SETTING_QUALITY:            return 1.7f;
        case XESS_QUALITY_SETTING_BALANCED:           return 2.0f;
        case XESS_QUALITY_SETTING_PERFORMANCE:        return 2.3f;
        case XESS_QUALITY_SETTING_ULTRA_PERFORMANCE:  return 3.0f;
        default:                                      return 1.7f;
    }
}

} /* namespace */

extern "C" {

XESS_EXPORT xess_result_t xessGetVersion(xess_version_t* pVersion) {
    if (!pVersion) return XESS_RESULT_ERROR_INVALID_ARGUMENT;
    pVersion->major = 3;
    pVersion->minor = 0;
    pVersion->patch = 0;
    pVersion->reserved = 0;
    return XESS_RESULT_SUCCESS;
}

XESS_EXPORT xess_result_t xessD3D12CreateContext(void* pDevice, xess_context_handle_t* phContext) {
    if (!pDevice || !phContext) return XESS_RESULT_ERROR_INVALID_ARGUMENT;
    auto* ctx = new _xess_context_handle_t();
    ctx->device = pDevice;
    *phContext = ctx;
    return XESS_RESULT_SUCCESS;
}

XESS_EXPORT xess_result_t xessDestroyContext(xess_context_handle_t hContext) {
    if (!hContext) return XESS_RESULT_ERROR_INVALID_CONTEXT;
    const UnifiedBackendOps* backend = unified_get_backend();
    if (backend && backend->destroyUpscaler && hContext->backendCtx) {
        backend->destroyUpscaler(hContext->backendCtx);
    }
    delete hContext;
    return XESS_RESULT_SUCCESS;
}

XESS_EXPORT xess_result_t xessD3D12BuildPipelines(
    xess_context_handle_t hContext,
    void* pPipelineLibrary,
    bool blocking,
    uint32_t initFlags
) {
    (void)pPipelineLibrary;
    (void)blocking;
    (void)initFlags;
    if (!hContext) return XESS_RESULT_ERROR_INVALID_CONTEXT;
    return XESS_RESULT_SUCCESS;
}

XESS_EXPORT xess_result_t xessGetPipelineBuildStatus(xess_context_handle_t hContext) {
    if (!hContext) return XESS_RESULT_ERROR_INVALID_CONTEXT;
    return XESS_RESULT_SUCCESS;
}

XESS_EXPORT xess_result_t xessGetInputResolution(
    xess_context_handle_t hContext,
    const xess_2d_t* pOutputResolution,
    xess_quality_settings_t qualitySettings,
    xess_2d_t* pInputResolution
) {
    if (!hContext) return XESS_RESULT_ERROR_INVALID_CONTEXT;
    if (!pOutputResolution || !pInputResolution) return XESS_RESULT_ERROR_INVALID_ARGUMENT;

    const float scale = quality_to_scale(qualitySettings);
    unified_calc_render_resolution(
        pOutputResolution->x,
        pOutputResolution->y,
        scale,
        &pInputResolution->x,
        &pInputResolution->y
    );
    return XESS_RESULT_SUCCESS;
}

XESS_EXPORT xess_result_t xessD3D12Init(
    xess_context_handle_t hContext,
    const xess_d3d12_init_params_t* pInitParams
) {
    if (!hContext) return XESS_RESULT_ERROR_INVALID_CONTEXT;
    if (!pInitParams || pInitParams->outputResolution.x == 0 || pInitParams->outputResolution.y == 0) {
        return XESS_RESULT_ERROR_INVALID_ARGUMENT;
    }

    hContext->outputWidth = pInitParams->outputResolution.x;
    hContext->outputHeight = pInitParams->outputResolution.y;
    hContext->initFlags = pInitParams->initFlags;

    const float scale = quality_to_scale(pInitParams->qualitySetting);
    unified_calc_render_resolution(
        hContext->outputWidth,
        hContext->outputHeight,
        scale,
        &hContext->maxInputWidth,
        &hContext->maxInputHeight
    );

    const UnifiedBackendOps* backend = unified_get_backend();
    if (backend && backend->createUpscaler) {
        if (hContext->backendCtx && backend->destroyUpscaler) {
            backend->destroyUpscaler(hContext->backendCtx);
            hContext->backendCtx = nullptr;
        }

        UnifiedUpscaleInitDesc desc{};
        desc.deviceHandle      = hContext->device;
        desc.maxInputWidth     = hContext->maxInputWidth;
        desc.maxInputHeight    = hContext->maxInputHeight;
        desc.outputWidth       = hContext->outputWidth;
        desc.outputHeight      = hContext->outputHeight;
        desc.colorFormat       = (pInitParams->initFlags & XESS_INIT_FLAG_LDR_INPUT_COLOR)
                                     ? UNIFIED_FORMAT_RGBA8_UNORM
                                     : UNIFIED_FORMAT_RGBA16_FLOAT;
        desc.depthFormat       = UNIFIED_FORMAT_R32_FLOAT;
        desc.motionFormat      = UNIFIED_FORMAT_RG16_FLOAT;
        desc.outputFormat      = desc.colorFormat;
        desc.depthReversed     = (pInitParams->initFlags & XESS_INIT_FLAG_INVERTED_DEPTH) != 0;
        desc.autoExposure      = (pInitParams->initFlags & XESS_INIT_FLAG_ENABLE_AUTOEXPOSURE) != 0;
        desc.dynamicResolution = true;
        desc.minScaleFactor    = 1.0f;
        desc.maxScaleFactor    = 3.0f;

        hContext->backendCtx = backend->createUpscaler(&desc);
        if (!hContext->backendCtx) {
            return XESS_RESULT_ERROR_UNSUPPORTED_DEVICE;
        }
    }

    hContext->initialized = true;
    return XESS_RESULT_SUCCESS;
}

XESS_EXPORT xess_result_t xessSetVelocityScale(xess_context_handle_t hContext, float x, float y) {
    if (!hContext) return XESS_RESULT_ERROR_INVALID_CONTEXT;
    hContext->velocityScaleX = x;
    hContext->velocityScaleY = y;
    return XESS_RESULT_SUCCESS;
}

XESS_EXPORT xess_result_t xessSetJitterScale(xess_context_handle_t hContext, float x, float y) {
    if (!hContext) return XESS_RESULT_ERROR_INVALID_CONTEXT;
    hContext->jitterScaleX = x;
    hContext->jitterScaleY = y;
    return XESS_RESULT_SUCCESS;
}

XESS_EXPORT xess_result_t xessSetExposureMultiplier(xess_context_handle_t hContext, float scale) {
    if (!hContext) return XESS_RESULT_ERROR_INVALID_CONTEXT;
    hContext->exposureMultiplier = scale;
    return XESS_RESULT_SUCCESS;
}

XESS_EXPORT xess_result_t xessD3D12Execute(
    xess_context_handle_t hContext,
    void* pCommandList,
    const xess_d3d12_execute_params_t* pExecParams
) {
    if (!hContext || !hContext->initialized) return XESS_RESULT_ERROR_INVALID_CONTEXT;
    if (!pExecParams || !pExecParams->pColorTexture || !pExecParams->pOutputTexture) {
        return XESS_RESULT_ERROR_INVALID_ARGUMENT;
    }

    UnifiedUpscaleDispatchDesc dispatch{};
    dispatch.commandBufferHandle = pCommandList;
    dispatch.colorTexture        = pExecParams->pColorTexture;
    dispatch.depthTexture        = pExecParams->pDepthTexture;
    dispatch.motionTexture       = pExecParams->pVelocityTexture;
    dispatch.exposureTexture     = pExecParams->pExposureScaleTexture;
    dispatch.outputTexture       = pExecParams->pOutputTexture;
    dispatch.depthReversed       = (hContext->initFlags & XESS_INIT_FLAG_INVERTED_DEPTH) != 0;
    dispatch.resetHistory        = (pExecParams->resetHistory != 0);

    unified_clamp_subrect(
        pExecParams->inputWidth,
        pExecParams->inputHeight,
        hContext->maxInputWidth,
        hContext->maxInputHeight,
        &dispatch.inputContentWidth,
        &dispatch.inputContentHeight
    );

    dispatch.jitterOffsetX = pExecParams->jitterOffsetX * hContext->jitterScaleX;
    dispatch.jitterOffsetY = pExecParams->jitterOffsetY * hContext->jitterScaleY;

    const bool highResMv = (hContext->initFlags & XESS_INIT_FLAG_HIGH_RES_MV) != 0;
    const uint32_t mvRefW = highResMv ? hContext->outputWidth : dispatch.inputContentWidth;
    const uint32_t mvRefH = highResMv ? hContext->outputHeight : dispatch.inputContentHeight;

    unified_compute_mv_scale(
        (hContext->initFlags & XESS_INIT_FLAG_USE_NDC_VELOCITY) != 0,
        false,
        mvRefW,
        mvRefH,
        hContext->velocityScaleX,
        hContext->velocityScaleY,
        &dispatch.motionVectorScaleX,
        &dispatch.motionVectorScaleY
    );

    const UnifiedBackendOps* backend = unified_get_backend();
    if (backend && backend->dispatchUpscaler && hContext->backendCtx) {
        if (!backend->dispatchUpscaler(hContext->backendCtx, &dispatch)) {
            return XESS_RESULT_ERROR_UNKNOWN;
        }
    }

    return XESS_RESULT_SUCCESS;
}

} /* extern "C" */
