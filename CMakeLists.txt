cmake_minimum_required(VERSION 3.24)
project(DragonMale_Translate VERSION 0.8.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Multimedia Network)

include(FetchContent)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build static dependencies" FORCE)
set(WHISPER_BUILD_IS_DEV OFF CACHE BOOL "Use the pinned stable Whisper release" FORCE)
set(WHISPER_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WHISPER_BUILD_SERVER OFF CACHE BOOL "" FORCE)
set(WHISPER_ALL_WARNINGS OFF CACHE BOOL "" FORCE)
set(GGML_NATIVE OFF CACHE BOOL "Portable CPU build" FORCE)
set(GGML_OPENMP OFF CACHE BOOL "Avoid extra OpenMP runtime dependency" FORCE)
FetchContent_Declare(whisper_cpp
    URL https://github.com/ggml-org/whisper.cpp/archive/refs/tags/v1.7.6.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(whisper_cpp)

add_executable(DragonMale_Translate
    src/main.cpp
    src/ui/MainWindow.cpp
    src/ui/MainWindow.h
    src/core/AppController.cpp
    src/core/AppController.h
    src/core/SettingsStore.cpp
    src/core/SettingsStore.h
    src/ai/IAiProvider.h
    src/ai/WhisperTranscriber.cpp
    src/ai/WhisperTranscriber.h
    src/audio/AudioEngine.h
    src/audio/WasapiLoopbackCapture.cpp
    src/audio/WasapiLoopbackCapture.h
    src/adapters/telegram/TelegramAdapter.h
)

target_link_libraries(DragonMale_Translate PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::Network whisper)
if(WIN32)
    target_link_libraries(DragonMale_Translate PRIVATE ole32 uuid)
endif()
target_include_directories(DragonMale_Translate PRIVATE src)

if(MSVC)
    target_compile_options(DragonMale_Translate PRIVATE /W4 /permissive-)
else()
    target_compile_options(DragonMale_Translate PRIVATE -Wall -Wextra -Wpedantic)
endif()
