# xess3-to-metal4

A lightweight C/C++/Objective-C++ translation layer that intercepts **Intel XeSS 3** Super Resolution (`libxess.dll`) and Frame Generation (`libxess_fg.dll`) calls and routes them to Apple **Metal 4 / MetalFX** (`MTL4FXTemporalScaler` & `MTL4FXFrameInterpolator`).

Built around the same shared `unified_upscaler.h` abstraction used by `dlss5-to-metal4` and `fsr4-to-metal4`, so all three upscaler frontends share one Metal 4 backend.

## Translation Mapping

| Intel XeSS 3 Feature | Intercepted Entry Points | Apple Metal 4 Counterpart |
| :--- | :--- | :--- |
| **XeSS-SR (Super Resolution)** | `xessD3D12CreateContext`, `xessD3D12Init`, `xessD3D12Execute` | `MTL4FXTemporalScaler` |
| **XeSS-FG (Frame Generation)** | `xefgSwapChainD3D12*`, `xefgSwapChainTagFrameConstants` | `MTL4FXFrameInterpolator` |
| **XeSS 3 Multi-Frame Gen (3x/4x)** | `maxInterpolatedFrames > 1` | Clamped to `1` interpolated frame (2x) to match MetalFX |
| **NDC Velocity / Inverted Depth** | `XESS_INIT_FLAG_USE_NDC_VELOCITY`, `XESS_INIT_FLAG_INVERTED_DEPTH` | Normalized via `normalizer.cpp` & `normalize_mv.metal` |

## What CI Verifies Automatically
Every push runs `.github/workflows/ci.yml` across three environments:
1. **Linux (`ubuntu-latest`)**: Compiles with `-Wall -Wextra -Werror` and runs all translation math, preset, subrectangle, and frame-gen clamping unit tests.
2. **Windows (`windows-latest`)**: Compiles `libxess.dll` and `libxess_fg.dll` with MSVC and inspects the DLL export tables via `dumpbin /EXPORTS`.
3. **macOS (`macos-26`)**: Compiles `libmetal4_upscaler.dylib` against Apple's real macOS 26 Metal 4 & MetalFX SDKs and compiles `normalize_mv.metal` into `normalize_mv.metallib`.

## Local Build (macOS 26+ / Apple Silicon)
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
