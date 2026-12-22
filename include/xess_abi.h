#pragma once

#include <stdbool.h>
#include <stdint.h>

#if defined(_WIN32)
    #define XESS_EXPORT __declspec(dllexport)
#else
    #define XESS_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* =========================================================================
 * XeSS 3 Super Resolution (libxess.dll) ABI
 * ========================================================================= */

typedef struct _xess_context_handle_t* xess_context_handle_t;

typedef enum _xess_result_t {
    XESS_RESULT_SUCCESS                  = 0,
    XESS_RESULT_WARNING_NONEXISTING_FOLDER = 1,
    XESS_RESULT_ERROR_UNSUPPORTED_DEVICE = -1,
    XESS_RESULT_ERROR_INVALID_ARGUMENT   = -4,
    XESS_RESULT_ERROR_INVALID_CONTEXT    = -6,
    XESS_RESULT_ERROR_NOT_IMPLEMENTED    = -7,
    XESS_RESULT_ERROR_UNKNOWN            = -1000
} xess_result_t;

typedef enum _xess_quality_settings_t {
    XESS_QUALITY_SETTING_PERFORMANCE        = 100, /* 2.3x */
    XESS_QUALITY_SETTING_BALANCED           = 101, /* 2.0x */
    XESS_QUALITY_SETTING_QUALITY            = 102, /* 1.7x */
    XESS_QUALITY_SETTING_ULTRA_QUALITY      = 103, /* 1.5x */
    XESS_QUALITY_SETTING_ULTRA_PERFORMANCE  = 104, /* 3.0x */
    XESS_QUALITY_SETTING_ULTRA_QUALITY_PLUS = 105, /* 1.3x */
    XESS_QUALITY_SETTING_AA                 = 106  /* 1.0x */
} xess_quality_settings_t;

typedef enum _xess_init_flags_t {
    XESS_INIT_FLAG_NONE                   = 0,
    XESS_INIT_FLAG_HIGH_RES_MV            = 1 << 0,
    XESS_INIT_FLAG_INVERTED_DEPTH         = 1 << 1,
    XESS_INIT_FLAG_EXPOSURE_SCALE_TEXTURE = 1 << 2,
    XESS_INIT_FLAG_RESPONSIVE_PIXEL_MASK  = 1 << 3,
    XESS_INIT_FLAG_USE_NDC_VELOCITY       = 1 << 4,
    XESS_INIT_FLAG_LDR_INPUT_COLOR        = 1 << 6,
    XESS_INIT_FLAG_JITTERED_MV            = 1 << 7,
    XESS_INIT_FLAG_ENABLE_AUTOEXPOSURE    = 1 << 8
} xess_init_flags_t;

typedef struct _xess_version_t {
    uint16_t major;
    uint16_t minor;
    uint16_t patch;
    uint16_t reserved;
} xess_version_t;

typedef struct _xess_2d_t {
    uint32_t x;
    uint32_t y;
} xess_2d_t;

typedef struct _xess_d3d12_init_params_t {
    xess_2d_t outputResolution;
    xess_quality_settings_t qualitySetting;
    uint32_t initFlags;
    uint32_t creationNodeMask;
    uint32_t visibleNodeMask;
    void* pTempBufferHeap;
    uint64_t bufferHeapOffset;
    void* pTempTextureHeap;
    uint64_t textureHeapOffset;
    void* pPipelineLibrary;
} xess_d3d12_init_params_t;

typedef struct _xess_d3d12_execute_params_t {
    void* pColorTexture;
    void* pVelocityTexture;
    void* pDepthTexture;
    void* pExposureScaleTexture;
    void* pResponsivePixelMaskTexture;
    void* pOutputTexture;
    float jitterOffsetX;
    float jitterOffsetY;
    float exposureScale;
    uint32_t resetHistory;
    uint32_t inputWidth;
    uint32_t inputHeight;
    xess_2d_t inputColorBase;
    xess_2d_t inputMotionVectorBase;
    xess_2d_t inputDepthBase;
    xess_2d_t inputResponsiveMaskBase;
    xess_2d_t outputColorBase;
    void* pDescriptorHeap;
    uint32_t descriptorHeapOffset;
} xess_d3d12_execute_params_t;

XESS_EXPORT xess_result_t xessGetVersion(xess_version_t* pVersion);
XESS_EXPORT xess_result_t xessD3D12CreateContext(void* pDevice, xess_context_handle_t* phContext);
XESS_EXPORT xess_result_t xessDestroyContext(xess_context_handle_t hContext);
XESS_EXPORT xess_result_t xessD3D12BuildPipelines(xess_context_handle_t hContext, void* pPipelineLibrary, bool blocking, uint32_t initFlags);
XESS_EXPORT xess_result_t xessGetPipelineBuildStatus(xess_context_handle_t hContext);
XESS_EXPORT xess_result_t xessD3D12Init(xess_context_handle_t hContext, const xess_d3d12_init_params_t* pInitParams);
XESS_EXPORT xess_result_t xessD3D12Execute(xess_context_handle_t hContext, void* pCommandList, const xess_d3d12_execute_params_t* pExecParams);
XESS_EXPORT xess_result_t xessSetVelocityScale(xess_context_handle_t hContext, float x, float y);
XESS_EXPORT xess_result_t xessSetJitterScale(xess_context_handle_t hContext, float x, float y);
XESS_EXPORT xess_result_t xessSetExposureMultiplier(xess_context_handle_t hContext, float scale);
XESS_EXPORT xess_result_t xessGetInputResolution(xess_context_handle_t hContext, const xess_2d_t* pOutputResolution, xess_quality_settings_t qualitySettings, xess_2d_t* pInputResolution);

/* =========================================================================
 * XeSS 3 Frame Generation (libxess_fg.dll) ABI
 * ========================================================================= */

typedef struct _xefg_swapchain_handle_t* xefg_swapchain_handle_t;

typedef enum _xefg_swapchain_result_t {
    XEFG_SWAPCHAIN_RESULT_SUCCESS                 = 0,
    XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_ARGUMENT  = -1,
    XEFG_SWAPCHAIN_RESULT_ERROR_INVALID_CONTEXT   = -2,
    XEFG_SWAPCHAIN_RESULT_ERROR_NOT_INITIALIZED   = -3
} xefg_swapchain_result_t;

typedef enum _xefg_swapchain_resource_type_t {
    XEFG_SWAPCHAIN_RES_BACKBUFFER     = 0,
    XEFG_SWAPCHAIN_RES_HUDLESS_COLOR  = 1,
    XEFG_SWAPCHAIN_RES_UI             = 2,
    XEFG_SWAPCHAIN_RES_DEPTH          = 3,
    XEFG_SWAPCHAIN_RES_MOTION_VECTOR  = 4
} xefg_swapchain_resource_type_t;

typedef struct _xefg_swapchain_d3d12_init_params_t {
    void* pApplicationSwapChain;
    uint32_t initFlags;
    uint32_t maxInterpolatedFrames; /* XeSS 3 MFG allows up to 3; MetalFX clamps to 1 */
    uint32_t inputWidth;
    uint32_t inputHeight;
    uint32_t outputWidth;
    uint32_t outputHeight;
} xefg_swapchain_d3d12_init_params_t;

typedef struct _xefg_swapchain_frame_constant_data_t {
    float jitterOffsetX;
    float jitterOffsetY;
    float motionVectorScaleX;
    float motionVectorScaleY;
    bool resetHistory;
    bool invertedDepth;
    bool ndcVelocity;
} xefg_swapchain_frame_constant_data_t;

XESS_EXPORT xefg_swapchain_result_t xefgSwapChainD3D12CreateContext(void* pDevice, xefg_swapchain_handle_t* phSwapChain);
XESS_EXPORT xefg_swapchain_result_t xefgSwapChainDestroy(xefg_swapchain_handle_t hSwapChain);
XESS_EXPORT xefg_swapchain_result_t xefgSwapChainD3D12InitFromSwapChain(xefg_swapchain_handle_t hSwapChain, void* pCmdQueue, const xefg_swapchain_d3d12_init_params_t* pInitParams);
XESS_EXPORT xefg_swapchain_result_t xefgSwapChainSetEnabled(xefg_swapchain_handle_t hSwapChain, uint32_t enable);
XESS_EXPORT xefg_swapchain_result_t xefgSwapChainD3D12TagFrameResource(xefg_swapchain_handle_t hSwapChain, void* pCmdList, uint32_t frameId, xefg_swapchain_resource_type_t type, void* pResource);
XESS_EXPORT xefg_swapchain_result_t xefgSwapChainTagFrameConstants(xefg_swapchain_handle_t hSwapChain, uint32_t frameId, const xefg_swapchain_frame_constant_data_t* pConstants);
XESS_EXPORT xefg_swapchain_result_t xefgSwapChainSetPresentId(xefg_swapchain_handle_t hSwapChain, uint32_t presentId);
XESS_EXPORT xefg_swapchain_result_t xefgSwapChainDispatchPresent(xefg_swapchain_handle_t hSwapChain, void* pCommandBuffer, void* pOutputTexture);
XESS_EXPORT uint32_t xefgSwapChainGetEffectiveInterpolatedFrames(xefg_swapchain_handle_t hSwapChain);

#ifdef __cplusplus
}
#endif
