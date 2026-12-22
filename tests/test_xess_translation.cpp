#include "unified_upscaler.h"
#include "xess_abi.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#define ASSERT_TRUE(cond)                                                     \
    do {                                                                      \
        if (!(cond)) {                                                        \
            std::fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond); \
            std::exit(1);                                                     \
        }                                                                     \
    } while (0)

#define ASSERT_NEAR(a, b, eps) ASSERT_TRUE(std::fabs((a) - (b)) <= (eps))

namespace {

struct MockState {
    int createUpscalerCalls = 0;
    int dispatchUpscalerCalls = 0;
    int destroyUpscalerCalls = 0;
    int createFgCalls = 0;
    int dispatchFgCalls = 0;
    int destroyFgCalls = 0;

    UnifiedUpscaleInitDesc lastInit{};
    UnifiedUpscaleDispatchDesc lastDispatch{};
    UnifiedFrameGenInitDesc lastFgInit{};
    UnifiedFrameGenDispatchDesc lastFgDispatch{};
};

MockState g_mock;

void* mock_create_upscaler(const UnifiedUpscaleInitDesc* desc) {
    g_mock.createUpscalerCalls++;
    g_mock.lastInit = *desc;
    return reinterpret_cast<void*>(0x1001);
}

bool mock_dispatch_upscaler(void* ctx, const UnifiedUpscaleDispatchDesc* desc) {
    ASSERT_TRUE(ctx == reinterpret_cast<void*>(0x1001));
    g_mock.dispatchUpscalerCalls++;
    g_mock.lastDispatch = *desc;
    return true;
}

void mock_destroy_upscaler(void* ctx) {
    ASSERT_TRUE(ctx == reinterpret_cast<void*>(0x1001));
    g_mock.destroyUpscalerCalls++;
}

void* mock_create_fg(const UnifiedFrameGenInitDesc* desc) {
    g_mock.createFgCalls++;
    g_mock.lastFgInit = *desc;
    return reinterpret_cast<void*>(0x2002);
}

bool mock_dispatch_fg(void* ctx, const UnifiedFrameGenDispatchDesc* desc) {
    ASSERT_TRUE(ctx == reinterpret_cast<void*>(0x2002));
    g_mock.dispatchFgCalls++;
    g_mock.lastFgDispatch = *desc;
    return true;
}

void mock_destroy_fg(void* ctx) {
    ASSERT_TRUE(ctx == reinterpret_cast<void*>(0x2002));
    g_mock.destroyFgCalls++;
}

const UnifiedBackendOps g_mockOps = {
    &mock_create_upscaler,
    &mock_dispatch_upscaler,
    &mock_destroy_upscaler,
    &mock_create_fg,
    &mock_dispatch_fg,
    &mock_destroy_fg
};

void test_version_and_presets() {
    xess_version_t ver{};
    ASSERT_TRUE(xessGetVersion(&ver) == XESS_RESULT_SUCCESS);
    ASSERT_TRUE(ver.major == 3 && ver.minor == 0 && ver.patch == 0);

    xess_context_handle_t ctx = nullptr;
    int fakeDevice = 42;
    ASSERT_TRUE(xessD3D12CreateContext(&fakeDevice, &ctx) == XESS_RESULT_SUCCESS);

    xess_2d_t out4k{3840, 2160};
    xess_2d_t inRes{};

    ASSERT_TRUE(xessGetInputResolution(ctx, &out4k, XESS_QUALITY_SETTING_BALANCED, &inRes) == XESS_RESULT_SUCCESS);
    ASSERT_TRUE(inRes.x == 1920 && inRes.y == 1080);

    ASSERT_TRUE(xessGetInputResolution(ctx, &out4k, XESS_QUALITY_SETTING_AA, &inRes) == XESS_RESULT_SUCCESS);
    ASSERT_TRUE(inRes.x == 3840 && inRes.y == 2160);

    ASSERT_TRUE(xessGetInputResolution(ctx, &out4k, XESS_QUALITY_SETTING_ULTRA_PERFORMANCE, &inRes) == XESS_RESULT_SUCCESS);
    ASSERT_TRUE(inRes.x == 1280 && inRes.y == 720);

    ASSERT_TRUE(xessDestroyContext(ctx) == XESS_RESULT_SUCCESS);
}

void test_xess_sr_translation() {
    g_mock = MockState{};
    unified_register_backend(&g_mockOps);

    int fakeDevice = 1, fakeCmd = 2, fakeColor = 3, fakeDepth = 4, fakeMv = 5, fakeOut = 6;
    xess_context_handle_t ctx = nullptr;
    ASSERT_TRUE(xessD3D12CreateContext(&fakeDevice, &ctx) == XESS_RESULT_SUCCESS);

    xess_d3d12_init_params_t init{};
    init.outputResolution = {3840, 2160};
    init.qualitySetting   = XESS_QUALITY_SETTING_BALANCED;
    init.initFlags        = XESS_INIT_FLAG_INVERTED_DEPTH |
                            XESS_INIT_FLAG_ENABLE_AUTOEXPOSURE |
                            XESS_INIT_FLAG_USE_NDC_VELOCITY;

    ASSERT_TRUE(xessD3D12Init(ctx, &init) == XESS_RESULT_SUCCESS);
    ASSERT_TRUE(g_mock.createUpscalerCalls == 1);
    ASSERT_TRUE(g_mock.lastInit.maxInputWidth == 1920);
    ASSERT_TRUE(g_mock.lastInit.maxInputHeight == 1080);
    ASSERT_TRUE(g_mock.lastInit.depthReversed == true);
    ASSERT_TRUE(g_mock.lastInit.autoExposure == true);

    ASSERT_TRUE(xessSetVelocityScale(ctx, 1.0f, 1.0f) == XESS_RESULT_SUCCESS);
    ASSERT_TRUE(xessSetJitterScale(ctx, -1.0f, 1.0f) == XESS_RESULT_SUCCESS);

    xess_d3d12_execute_params_t exec{};
    exec.pColorTexture    = &fakeColor;
    exec.pDepthTexture    = &fakeDepth;
    exec.pVelocityTexture = &fakeMv;
    exec.pOutputTexture   = &fakeOut;
    exec.jitterOffsetX    = 0.25f;
    exec.jitterOffsetY    = -0.125f;
    exec.resetHistory     = 1;
    exec.inputWidth       = 1600; /* Dynamic resolution subrectangle */
    exec.inputHeight      = 900;

    ASSERT_TRUE(xessD3D12Execute(ctx, &fakeCmd, &exec) == XESS_RESULT_SUCCESS);
    ASSERT_TRUE(g_mock.dispatchUpscalerCalls == 1);
    ASSERT_TRUE(g_mock.lastDispatch.inputContentWidth == 1600);
    ASSERT_TRUE(g_mock.lastDispatch.inputContentHeight == 900);
    ASSERT_NEAR(g_mock.lastDispatch.jitterOffsetX, -0.25f, 1e-5f);
    ASSERT_NEAR(g_mock.lastDispatch.jitterOffsetY, -0.125f, 1e-5f);
    /* NDC velocity -> 0.5 * 1600 = 800, -0.5 * 900 = -450 */
    ASSERT_NEAR(g_mock.lastDispatch.motionVectorScaleX, 800.0f, 1e-4f);
    ASSERT_NEAR(g_mock.lastDispatch.motionVectorScaleY, -450.0f, 1e-4f);
    ASSERT_TRUE(g_mock.lastDispatch.resetHistory == true);

    ASSERT_TRUE(xessDestroyContext(ctx) == XESS_RESULT_SUCCESS);
    ASSERT_TRUE(g_mock.destroyUpscalerCalls == 1);
}

void test_xess_fg_mfg_clamping() {
    g_mock = MockState{};
    unified_register_backend(&g_mockOps);

    int fakeDevice = 1, fakeQueue = 2, fakeCmd = 3;
    int color0 = 10, color1 = 11, depth = 12, mv = 13, ui = 14, out = 15;

    xefg_swapchain_handle_t fg = nullptr;
    ASSERT_TRUE(xefgSwapChainD3D12CreateContext(&fakeDevice, &fg) == XEFG_SWAPCHAIN_RESULT_SUCCESS);

    xefg_swapchain_d3d12_init_params_t init{};
    init.maxInterpolatedFrames = 3; /* XeSS 3 4x Multi-Frame Gen request */
    init.inputWidth            = 1920;
    init.inputHeight           = 1080;
    init.outputWidth           = 3840;
    init.outputHeight          = 2160;

    ASSERT_TRUE(xefgSwapChainD3D12InitFromSwapChain(fg, &fakeQueue, &init) == XEFG_SWAPCHAIN_RESULT_SUCCESS);
    ASSERT_TRUE(xefgSwapChainGetEffectiveInterpolatedFrames(fg) == 1);
    ASSERT_TRUE(g_mock.lastFgInit.effectiveInterpolatedFrames == 1);

    ASSERT_TRUE(xefgSwapChainSetEnabled(fg, 1) == XEFG_SWAPCHAIN_RESULT_SUCCESS);

    /* Frame 0 (no previous color yet -> must force shouldResetHistory = true) */
    ASSERT_TRUE(xefgSwapChainD3D12TagFrameResource(fg, &fakeCmd, 0, XEFG_SWAPCHAIN_RES_HUDLESS_COLOR, &color0) == XEFG_SWAPCHAIN_RESULT_SUCCESS);
    ASSERT_TRUE(xefgSwapChainD3D12TagFrameResource(fg, &fakeCmd, 0, XEFG_SWAPCHAIN_RES_DEPTH, &depth) == XEFG_SWAPCHAIN_RESULT_SUCCESS);
    ASSERT_TRUE(xefgSwapChainD3D12TagFrameResource(fg, &fakeCmd, 0, XEFG_SWAPCHAIN_RES_MOTION_VECTOR, &mv) == XEFG_SWAPCHAIN_RESULT_SUCCESS);
    ASSERT_TRUE(xefgSwapChainD3D12TagFrameResource(fg, &fakeCmd, 0, XEFG_SWAPCHAIN_RES_UI, &ui) == XEFG_SWAPCHAIN_RESULT_SUCCESS);

    xefg_swapchain_frame_constant_data_t constants{};
    constants.invertedDepth = true;
    constants.resetHistory  = false;
    ASSERT_TRUE(xefgSwapChainTagFrameConstants(fg, 0, &constants) == XEFG_SWAPCHAIN_RESULT_SUCCESS);
    ASSERT_TRUE(xefgSwapChainDispatchPresent(fg, &fakeCmd, &out) == XEFG_SWAPCHAIN_RESULT_SUCCESS);
    ASSERT_TRUE(g_mock.lastFgDispatch.shouldResetHistory == true);
    ASSERT_TRUE(g_mock.lastFgDispatch.uiTexture == &ui);

    /* Frame 1 (prevColor is now color0 -> shouldResetHistory = false) */
    ASSERT_TRUE(xefgSwapChainD3D12TagFrameResource(fg, &fakeCmd, 1, XEFG_SWAPCHAIN_RES_HUDLESS_COLOR, &color1) == XEFG_SWAPCHAIN_RESULT_SUCCESS);
    ASSERT_TRUE(xefgSwapChainDispatchPresent(fg, &fakeCmd, &out) == XEFG_SWAPCHAIN_RESULT_SUCCESS);
    ASSERT_TRUE(g_mock.lastFgDispatch.shouldResetHistory == false);
    ASSERT_TRUE(g_mock.lastFgDispatch.prevColorTexture == &color0);
    ASSERT_TRUE(g_mock.lastFgDispatch.colorTexture == &color1);

    ASSERT_TRUE(xefgSwapChainDestroy(fg) == XEFG_SWAPCHAIN_RESULT_SUCCESS);
    ASSERT_TRUE(g_mock.destroyFgCalls == 1);
}

} /* namespace */

int main() {
    test_version_and_presets();
    test_xess_sr_translation();
    test_xess_fg_mfg_clamping();
    std::printf("ALL XESS 3 -> METAL 4 TRANSLATION TESTS PASSED\n");
    return 0;
}
