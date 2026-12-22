cmake_minimum_required(VERSION 3.20)
project(xess3_to_metal4 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    add_compile_options(/W4 /WX)
else()
    add_compile_options(-Wall -Wextra -Werror)
endif()

# 1. Shared normalization core
add_library(unified_core STATIC
    src/core/normalizer.cpp
)
target_include_directories(unified_core PUBLIC include)

# 2. XeSS 3 Super Resolution proxy library (libxess.dll on Windows)
add_library(xess_sr_shim SHARED
    src/frontends/xess_sr_shim.cpp
)
target_link_libraries(xess_sr_shim PRIVATE unified_core)
set_target_properties(xess_sr_shim PROPERTIES
    OUTPUT_NAME "libxess"
    PREFIX ""
)

# 3. XeSS 3 Frame Generation proxy library (libxess_fg.dll on Windows)
add_library(xess_fg_shim SHARED
    src/frontends/xess_fg_shim.cpp
)
target_link_libraries(xess_fg_shim PRIVATE unified_core)
set_target_properties(xess_fg_shim PROPERTIES
    OUTPUT_NAME "libxess_fg"
    PREFIX ""
)

# 4. macOS Metal 4 / MetalFX Backend
if(APPLE)
    enable_language(OBJCXX)
    add_library(metal4_upscaler SHARED
        src/backend/metal4_backend.mm
    )
    target_link_libraries(metal4_upscaler PRIVATE
        unified_core
        "-framework Foundation"
        "-framework Metal"
        "-framework MetalFX"
    )
    target_compile_options(metal4_upscaler PRIVATE -fobjc-arc)
endif()

# 5. Unit tests (runs on Linux, Windows, and macOS)
enable_testing()
add_executable(test_xess_translation
    tests/test_xess_translation.cpp
    src/frontends/xess_sr_shim.cpp
    src/frontends/xess_fg_shim.cpp
)
target_link_libraries(test_xess_translation PRIVATE unified_core)
add_test(NAME xess3_translation_suite COMMAND test_xess_translation)
