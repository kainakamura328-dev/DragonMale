cmake_minimum_required(VERSION 3.24)
project(DragonMale_Translate VERSION 0.14.0 LANGUAGES CXX)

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
    src/adapters/whispercpp/WhisperCppStt.cpp
    src/adapters/whispercpp/WhisperCppStt.h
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

message(STATUS "DragonMale local STT backend: whisper.cpp CPU (large-v3-turbo Q5_0)")

if(MSVC)
    target_compile_options(DragonMale_Translate PRIVATE /W4 /permissive-)
else()
    target_compile_options(DragonMale_Translate PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Whisper.cpp is NOT downloaded or linked during CI compilation.
# The app launches the locally installed whisper-cli.exe after first-run setup.
