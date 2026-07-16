cmake_minimum_required(VERSION 3.16)
project(JO-Radvora LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ── CRT 链接策略：/MD（动态 CRT）+ 安装包内置 VCRedist ──
# 历史决策：曾尝试 /MT（静态 CRT）实现零依赖 exe，但因内置 raylib.lib 是 /MD 编译，
# 触发 LNK2019（raylib 的 __imp_ CRT 导入符号无法在静态 libucrt 中解析），
# 需重新用 /MT 编译 raylib 才能解决（见 plans/白屏闪退诊断与修复.md）。
# 权衡后选择 /MD + VCRedist 安装包方案：对方电脑装一次 VCRedist 永久解决，
# 体验等同零依赖，且不引入 raylib 版本风险。
# 若后续内置 raylib 改为源码编译（可自由指定 /MT），可重新启用下方静态链接：
# if(MSVC)
#     set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# endif()

# ── raylib ──
# 混合方案：优先读环境变量 RAYLIB_DIR，未设置则回退到工作区内置 third_party/raylib
# 本机零配置（工作区已内置）；换机器/换目录时设置 RAYLIB_DIR 可覆盖，无需改本文件
if(DEFINED ENV{RAYLIB_DIR})
    set(RAYLIB_INCLUDE_DIR "$ENV{RAYLIB_DIR}/include")
    set(RAYLIB_LIB_DIR "$ENV{RAYLIB_DIR}/lib")
else()
    set(RAYLIB_INCLUDE_DIR "${CMAKE_SOURCE_DIR}/third_party/raylib/include")
    set(RAYLIB_LIB_DIR "${CMAKE_SOURCE_DIR}/third_party/raylib/lib")
endif()

# 源文件
set(SOURCES
    src/main.cpp
    src/core/GameLoop.cpp
    src/core/GameState.cpp
    src/math/SinTable.cpp
    src/physics/Collision.cpp
)

add_executable(${PROJECT_NAME} ${SOURCES})

# Include 路径
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${RAYLIB_INCLUDE_DIR}
    ${CMAKE_SOURCE_DIR}/third_party/flatbuffers-src/include
)

# 链接 raylib（静态库）
target_link_libraries(${PROJECT_NAME} PRIVATE
    ${RAYLIB_LIB_DIR}/raylib.lib
)

# Windows 系统库（raylib 静态链接依赖）
if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        winmm
        gdi32
        opengl32
    )
endif()

# 编译选项
if(MSVC)
    target_compile_options(${PROJECT_NAME} PRIVATE /W3 /fp:strict /utf-8 /D_CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra)
endif()

# ── 资源部署 ──
# 每次构建后自动把关卡等资源拷贝到 exe 旁与 dist/，
# 开发期与发布期合一：build 完即可双击 exe 或打 zip 分享。
# 覆盖式更新（不堆历史），毫秒级开销。

# 1) build 目录镜像：让 build/Release/ 下自带 levels，双击 exe 即可跑
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:${PROJECT_NAME}>/levels"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/levels"
            "$<TARGET_FILE_DIR:${PROJECT_NAME}>/levels"
    COMMENT "Syncing levels/ -> build exe dir (dev mirror)"
)

# 2) dist 持续可分享目录：每次 build 同步 exe + levels 到 dist/JO-Radvora/
#    dist 文件夹 = 绿色版（exe + 资源一处），Compress-Archive 即可分享
set(DIST_DIR "${CMAKE_SOURCE_DIR}/dist/JO-Radvora")
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${DIST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${DIST_DIR}/levels"
    COMMAND ${CMAKE_COMMAND} -E copy
            "$<TARGET_FILE:${PROJECT_NAME}>"
            "${DIST_DIR}/$<TARGET_FILE_NAME:${PROJECT_NAME}>"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/levels"
            "${DIST_DIR}/levels"
    COMMENT "Syncing exe + levels/ -> dist/JO-Radvora/ (portable build)"
)
