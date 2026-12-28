cmake_minimum_required(VERSION 3.16)
project(sfml-heart VERSION 3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(BUILD_MACOS_BUNDLE "Build as a macOS .app bundle" OFF)
option(ENABLE_STEAMWORKS "Enable Steamworks SDK hooks" OFF)

list(APPEND CMAKE_PREFIX_PATH
    "/opt/homebrew"
    "/opt/homebrew/opt/sfml"
    "/usr/local"
    "/usr/local/opt/sfml"
)

find_package(SFML 3 REQUIRED COMPONENTS Graphics Window System Audio)

set(GAME_SOURCES
    main.cpp
    src/SaveManager.cpp
    src/SoundManager.cpp
    src/Renderer.cpp
    src/Game.cpp
)

if(APPLE AND BUILD_MACOS_BUNDLE)
    add_executable(${PROJECT_NAME} MACOSX_BUNDLE ${GAME_SOURCES})
    set_target_properties(${PROJECT_NAME} PROPERTIES
        MACOSX_BUNDLE_BUNDLE_NAME "CupidsArrow"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.maidis.cupidsarrow"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    )
else()
    add_executable(${PROJECT_NAME} ${GAME_SOURCES})
endif()

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(${PROJECT_NAME} PRIVATE
    SFML::Graphics
    SFML::Window
    SFML::System
    SFML::Audio
)

if(ENABLE_STEAMWORKS)
    target_compile_definitions(${PROJECT_NAME} PRIVATE ENABLE_STEAMWORKS)
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
elseif(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W4 /utf-8)
    target_compile_definitions(${PROJECT_NAME} PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
