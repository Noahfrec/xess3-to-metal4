#include "unified_upscaler.h"
#include "xess_abi.h"

struct _xefg_swapchain_handle_t {
    void* device = nullptr;
    void* backendCtx = nullptr;
    uint32_t inputWidth = 0;
    uint32_t inputHeight = 0;
    uint32_t outputWidth = 0;
    uint32_t outputHeight = 0;
    uint32_t effectiveInterpolatedFrames = 1;
    bool enabled = false;
    bool initialized = false;

    void* currentColor = nullptr;
    void* prevColor = nullptr;
    void* depthTex = nullptr;
    void* motionTex = nullptr;
    void* uiTex = nullptr;

    xefg_swapchain_frame_constant_data_t constants{};
    uint32_t lastPresentId = 0;
};

extern "C" {

XESS_EXPORT xefg_swapchain_result_t xefgSwapChainD3D12CreateContext(
    void* pDevice,
    xefg_swapchain_handle_t* phSwapChain
) {
    if (!pDevice || !phSwapChain) return XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_ARGUMENT;
    auto* ctx = new _xefg_swapchain_handle_t();
    ctx->device = pDevice;
    *phSwapChain = ctx;
    return XEFG_SWAPCHAIN_RESULT_SUCCESS;
}

XESS_EXPORT xefg_swapchain_result_t xefgSwapChainDestroy(xefg_swapchain_handle_t hSwapChain) {
    if (!hSwapChain) return XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_CONTEXT;
    const UnifiedBackendOps* backend = unified_get_backend();
    if (backend && backend->destroyFrameGen && hSwapChain->backendCtx) {
        backend->destroyFrameGen(hSwapChain->backendCtx);
    }
    delete hSwapChain;
    return XEFG_SWAPCHAIN_RESULT_SUCCESS;
}

XESS_EXPORT xefg_swapchain_result_t xefgSwapChainD3D12InitFromSwapChain(
    xefg_swapchain_handle_t hSwapChain,
    void* pCmdQueue,
    const xefg_swapchain_d3d12_init_params_t* pInitParams
) {
    (void)pCmdQueue;
    if (!hSwapChain) return XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_CONTEXT;
    if (!pInitParams || pInitParams->outputWidth == 0 || pInitParams->outputHeight == 0) {
        return XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_ARGUMENT;
    }

    hSwapChain->inputWidth  = pInitParams->inputWidth ? pInitParams->inputWidth : pInitParams->outputWidth;
    hSwapChain->inputHeight = pInitParams->inputHeight ? pInitParams->inputHeight : pInitParams->outputHeight;
    hSwapChain->outputWidth = pInitParams->outputWidth;
    hSwapChain->outputHeight = pInitParams->outputHeight;
    hSwapChain->effectiveInterpolatedFrames =
        unified_clamp_fg_interpolated_frames(pInitParams->maxInterpolatedFrames);

    const UnifiedBackendOps* backend = unified_get_backend();
    if (backend && backend->createFrameGen) {
        UnifiedFrameGenInitDesc desc{};
        desc.deviceHandle                = hSwapChain->device;
        desc.linkedUpscalerContext       = nullptr;
        desc.inputWidth                  = hSwapChain->inputWidth;
        desc.inputHeight                 = hSwapChain->inputHeight;
        desc.outputWidth                 = hSwapChain->outputWidth;
        desc.outputHeight                = hSwapChain->outputHeight;
        desc.colorFormat                 = UNIFIED_FORMAT_RGBA16_FLOAT;
        desc.depthFormat                 = UNIFIED_FORMAT_R32_FLOAT;
        desc.motionFormat                = UNIFIED_FORMAT_RG16_FLOAT;
        desc.outputFormat                = UNIFIED_FORMAT_RGBA16_FLOAT;
        desc.uiFormat                    = UNIFIED_FORMAT_RGBA8_UNORM;
        desc.requestedInterpolatedFrames = pInitParams->maxInterpolatedFrames;
        desc.effectiveInterpolatedFrames = hSwapChain->effectiveInterpolatedFrames;

        hSwapChain->backendCtx = backend->createFrameGen(&desc);
    }

    hSwapChain->initialized = true;
    return XEFG_SWAPCHAIN_RESULT_SUCCESS;
}

XESS_EXPORT xefg_swapchain_result_t xefgSwapChainSetEnabled(
    xefg_swapchain_handle_t hSwapChain,
    uint32_t enable
) {
    if (!hSwapChain) return XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_CONTEXT;
    hSwapChain->enabled = (enable != 0);
    return XEFG_SWAPCHAIN_RESULT_SUCCESS;
}

XESS_EXPORT xefg_swapchain_result_t xefgSwapChainD3D12TagFrameResource(
    xefg_swapchain_handle_t hSwapChain,
    void* pCmdList,
    uint32_t frameId,
    xefg_swapchain_resource_type_t type,
    void* pResource
) {
    (void)pCmdList;
    (void)frameId;
    if (!hSwapChain) return XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_CONTEXT;

    switch (type) {
        case XEFG_SWAPCHAIN_RES_HUDLESS_COLOR:
        case XEFG_SWAPCHAIN_RES_BACKBUFFER:
            hSwapChain->prevColor = hSwapChain->currentColor;
            hSwapChain->currentColor = pResource;
            break;
        case XEFG_SWAPCHAIN_RES_DEPTH:
            hSwapChain->depthTex = pResource;
            break;
        case XEFG_SWAPCHAIN_RES_MOTION_VECTOR:
            hSwapChain->motionTex = pResource;
            break;
        case XEFG_SWAPCHAIN_RES_UI:
            hSwapChain->uiTex = pResource;
            break;
        default:
            return XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_ARGUMENT;
    }
    return XEFG_SWAPCHAIN_RESULT_SUCCESS;
}

XESS_EXPORT xefg_swapchain_result_t xefgSwapChainTagFrameConstants(
    xefg_swapchain_handle_t hSwapChain,
    uint32_t frameId,
    const xefg_swapchain_frame_constant_data_t* pConstants
) {
    (void)frameId;
    if (!hSwapChain) return XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_CONTEXT;
    if (!pConstants) return XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_ARGUMENT;
    hSwapChain->constants = *pConstants;
    return XEFG_SWAPCHAIN_RESULT_SUCCESS;
}

XESS_EXPORT xefg_swapchain_result_t xefgSwapChainSetPresentId(
    xefg_swapchain_handle_t hSwapChain,
    uint32_t presentId
) {
    if (!hSwapChain) return XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_CONTEXT;
    hSwapChain->lastPresentId = presentId;
    return XEFG_SWAPCHAIN_RESULT_SUCCESS;
}

XESS_EXPORT xefg_swapchain_result_t xefgSwapChainDispatchPresent(
    xefg_swapchain_handle_t hSwapChain,
    void* pCommandBuffer,
    void* pOutputTexture
) {
    if (!hSwapChain || !hSwapChain->initialized) return XEFG_SWAPCHAIN_RESULT_ERROR_NOT_INITIALIZED;
    if (!hSwapChain->enabled || !pOutputTexture) return XEFG_SWAPCHAIN_RESULT_SUCCESS;

    UnifiedFrameGenDispatchDesc dispatch{};
    dispatch.commandBufferHandle = pCommandBuffer;
    dispatch.colorTexture        = hSwapChain->currentColor;
    dispatch.prevColorTexture    = hSwapChain->prevColor;
    dispatch.depthTexture        = hSwapChain->depthTex;
    dispatch.motionTexture       = hSwapChain->motionTex;
    dispatch.uiTexture           = hSwapChain->uiTex;
    dispatch.outputTexture       = pOutputTexture;
    dispatch.jitterOffsetX       = hSwapChain->constants.jitterOffsetX;
    dispatch.jitterOffsetY       = hSwapChain->constants.jitterOffsetY;
    dispatch.depthReversed       = hSwapChain->constants.invertedDepth;
    dispatch.shouldResetHistory  = hSwapChain->constants.resetHistory || (hSwapChain->prevColor == nullptr);

    const float scaleX = (hSwapChain->constants.motionVectorScaleX == 0.0f) ? 1.0f : hSwapChain->constants.motionVectorScaleX;
    const float scaleY = (hSwapChain->constants.motionVectorScaleY == 0.0f) ? 1.0f : hSwapChain->constants.motionVectorScaleY;

    unified_compute_mv_scale(
        hSwapChain->constants.ndcVelocity,
        false,
        hSwapChain->inputWidth,
        hSwapChain->inputHeight,
        scaleX,
        scaleY,
        &dispatch.motionVectorScaleX,
        &dispatch.motionVectorScaleY
    );

    const UnifiedBackendOps* backend = unified_get_backend();
    if (backend && backend->dispatchFrameGen && hSwapChain->backendCtx) {
        backend->dispatchFrameGen(hSwapChain->backendCtx, &dispatch);
    }

    return XEFG_SWAPCHAIN_RESULT_SUCCESS;
}

XESS_EXPORT uint32_t xefgSwapChainGetEffectiveInterpolatedFrames(xefg_swapchain_handle_t hSwapChain) {
    if (!hSwapChain) return 0;
    return hSwapChain->effectiveInterpolatedFrames;
}

} /* extern "C" */
