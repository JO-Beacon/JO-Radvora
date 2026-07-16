# JO-Radvora Android Native Build
# 使用 raylib 官方 CMake 构建系统解决平台宏冲突

cmake_minimum_required(VERSION 3.22.1)
project(JO-Radvora C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ========== raylib 官方构建系统 ==========
set(PLATFORM Android CACHE STRING "Platform to build for")
set(OPENGL_VERSION "ES 2.0" CACHE STRING "OpenGL version")
set(BUILD_EXAMPLES OFF CACHE BOOL "Build examples")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared library")
set(CUSTOMIZE_BUILD OFF CACHE BOOL "Customize build")

# raylib 源码路径（用 junction 避开中文路径）
get_filename_component(RAYLIB_SRC
    "${CMAKE_CURRENT_SOURCE_DIR}/../raylib-src"
    ABSOLUTE)

# 引入 raylib 官方 CMake
add_subdirectory(${RAYLIB_SRC} ${CMAKE_CURRENT_BINARY_DIR}/raylib_build)

# ========== 游戏源码 ==========
get_filename_component(GAME_SRC_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../../src"
    ABSOLUTE)

set(GAME_SOURCES
    ${GAME_SRC_DIR}/main.cpp
    ${GAME_SRC_DIR}/core/GameLoop.cpp
    ${GAME_SRC_DIR}/core/GameState.cpp
    ${GAME_SRC_DIR}/math/SinTable.cpp
    ${GAME_SRC_DIR}/physics/Collision.cpp
)

# FlatBuffers 仅需头文件（header-only 运行时）
get_filename_component(FLATBUFFERS_INCLUDE
    "${CMAKE_CURRENT_SOURCE_DIR}/../../third_party/flatbuffers-src/include"
    ABSOLUTE)

# 创建游戏共享库（Native Activity 入口）
add_library(JO-Radvora SHARED ${GAME_SOURCES})

# ========== 包含路径 ==========
target_include_directories(JO-Radvora PRIVATE
    ${GAME_SRC_DIR}
    ${GAME_SRC_DIR}/flatbuf      # level_schema_generated.h
    ${GAME_SRC_DIR}/render       # PatternLibrary.h
    ${FLATBUFFERS_INCLUDE}
    ${RAYLIB_SRC}/src            # raylib.h 所在目录
)

# ========== 链接 raylib ==========
target_link_libraries(JO-Radvora PRIVATE
    raylib  # 链接官方构建的 raylib（含正确的平台宏和链接库）
)

set_target_properties(JO-Radvora PROPERTIES
    OUTPUT_NAME "JO-Radvora"
)
