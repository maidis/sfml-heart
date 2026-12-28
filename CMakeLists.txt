cmake_minimum_required(VERSION 3.16)
project(sfml-heart VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Help CMake find Homebrew SFML on Apple Silicon / Intel macOS
list(APPEND CMAKE_PREFIX_PATH
    "/opt/homebrew"
    "/opt/homebrew/opt/sfml"
    "/usr/local"
    "/usr/local/opt/sfml"
)

find_package(SFML 3 REQUIRED COMPONENTS Graphics Window System Audio)

add_executable(${PROJECT_NAME}
    main.cpp
    src/SoundManager.cpp
    src/Renderer.cpp
    src/Game.cpp
)

target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(${PROJECT_NAME} PRIVATE
    SFML::Graphics
    SFML::Window
    SFML::System
    SFML::Audio
)

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()
