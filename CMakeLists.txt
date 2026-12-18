cmake_minimum_required(VERSION 3.24)
project(DragonMale_Translate VERSION 0.12.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Multimedia Network)

add_executable(DragonMale_Translate
    src/main.cpp
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
    src/core/AppController.cpp
    src/core/AppController.h
    src/core/SettingsStore.cpp
    src/core/SemanticChunker.h
    src/adapters/sherpa/SherpaOnnxStreamingStt.cpp
    src/adapters/sherpa/SherpaOnnxStreamingStt.h
    src/core/SettingsStore.h
    src/audio/AudioEngine.h
    src/audio/WasapiLoopbackCapture.cpp
    src/audio/WasapiLoopbackCapture.h
    src/adapters/telegram/TelegramAdapter.h
)

target_link_libraries(DragonMale_Translate PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::Network)
if(WIN32)
    target_link_libraries(DragonMale_Translate PRIVATE ole32 uuid crypt32)
endif()
target_include_directories(DragonMale_Translate PRIVATE src)

# Select the local Sherpa-ONNX execution provider. CPU is the portable default.
set(DMT_STT_PROVIDER "CPU" CACHE STRING "Local STT provider: CPU or CUDA")
set_property(CACHE DMT_STT_PROVIDER PROPERTY STRINGS CPU CUDA)
string(TOUPPER "${DMT_STT_PROVIDER}" DMT_STT_PROVIDER_UPPER)
if(NOT DMT_STT_PROVIDER_UPPER STREQUAL "CPU" AND NOT DMT_STT_PROVIDER_UPPER STREQUAL "CUDA")
    message(FATAL_ERROR "DMT_STT_PROVIDER must be CPU or CUDA")
endif()
if(DMT_STT_PROVIDER_UPPER STREQUAL "CUDA")
    target_compile_definitions(DragonMale_Translate PRIVATE DMT_STT_PROVIDER_CUDA=1 DMT_STT_ALLOW_CPU_FALLBACK=1)
    message(STATUS "DragonMale local STT provider: CUDA (CPU fallback enabled)")
else()
    target_compile_definitions(DragonMale_Translate PRIVATE DMT_STT_PROVIDER_CPU=1)
    message(STATUS "DragonMale local STT provider: CPU")
endif()

if(MSVC)
    target_compile_options(DragonMale_Translate PRIVATE /W4 /permissive-)
else()
    target_compile_options(DragonMale_Translate PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Optional Sherpa-ONNX native runtime. Set SHERPA_ONNX_ROOT to a folder
# containing include/sherpa-onnx/c-api/c-api.h and the import library.
set(SHERPA_ONNX_ROOT "" CACHE PATH "Sherpa-ONNX SDK root")
if(SHERPA_ONNX_ROOT)
    find_path(SHERPA_ONNX_INCLUDE_DIR sherpa-onnx/c-api/c-api.h
        PATHS "${SHERPA_ONNX_ROOT}/include" NO_DEFAULT_PATH)
    find_library(SHERPA_ONNX_LIBRARY NAMES sherpa-onnx sherpa-onnx-c-api
        PATHS "${SHERPA_ONNX_ROOT}/lib" "${SHERPA_ONNX_ROOT}/lib64" NO_DEFAULT_PATH)
    if(NOT SHERPA_ONNX_INCLUDE_DIR OR NOT SHERPA_ONNX_LIBRARY)
        message(FATAL_ERROR "SHERPA_ONNX_ROOT must contain the Sherpa-ONNX C API header and library")
    endif()
    target_include_directories(DragonMale_Translate PRIVATE "${SHERPA_ONNX_INCLUDE_DIR}")
    target_link_libraries(DragonMale_Translate PRIVATE "${SHERPA_ONNX_LIBRARY}")
    target_compile_definitions(DragonMale_Translate PRIVATE DMT_WITH_SHERPA_ONNX=1)
else()
    message(WARNING "Sherpa-ONNX SDK not configured: local STT will be disabled; local STT is unavailable and recording will be blocked until the Sherpa SDK is configured.")
endif()
