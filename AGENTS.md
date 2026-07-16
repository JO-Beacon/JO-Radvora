# JO-Radvora 引擎 — 构建环境与注意事项

> 本文件供 AI Agent 和人类开发者快速了解项目构建环境、常见坑点与标准操作流程。

---

## 项目概况

JO-Radvora 是一个竖屏弹幕射击（STG）游戏引擎，使用 C++17 + raylib 构建。
当前阶段：引擎骨架 + 冒烟测试（程序绘制图形，无外部美术资源）。

---

## 工具链环境

| 组件 | 版本/路径 | 备注 |
|------|-----------|------|
| 操作系统 | Windows 11 | |
| IDE | Visual Studio 2026 (VS18) | Community 版 |
| 编译器 | MSVC (随 VS2026) | C++17 标准 |
| 构建系统 | CMake 4.2.3 | VS 自带，已加入用户 PATH |
| 图形库 | raylib | 静态库，内置工作区 `third_party/raylib` |

### raylib 安装位置（工作区内置 + 环境变量覆盖）

- 头文件：[`third_party/raylib/include/`](third_party/raylib/include/)
- 静态库：[`third_party/raylib/lib/raylib.lib`](third_party/raylib/lib/raylib.lib)（5MB，静态链接版）
- 动态库（同包附赠，未使用）：`raylib.dll` + `raylibdll.lib`

> [`CMakeLists.txt`](CMakeLists.txt) 和 [`build.bat`](build.bat) 均采用混合方案：
> 优先读环境变量 `RAYLIB_DIR`，未设置则回退到工作区内置 `third_party/raylib`。
>
> - **本机/换机器**：工作区已内置 raylib，`git clone` 后直接编译，无需设任何环境变量。
> - **换 raylib 版本**：设置环境变量 `RAYLIB_DIR` 指向新 raylib 根目录（含 `include/` 和 `lib/` 子目录），
>   无需修改任何项目文件。

---

## 标准构建流程

```powershell
# 进入项目目录
cd C:\Users\27548\Desktop\JO-Radvora

# 1. 生成工程（仅首次执行，或修改 CMakeLists.txt 后执行）
cmake -B build -G "Visual Studio 18 2026"

# 2. 编译（修改源码后只需执行这一条，CMake 会增量编译）
cmake --build build --config Release

# 3. 运行
.\build\Release\JO-Radvora.exe
```

### 快速重建（从头开始）

```powershell
Remove-Item -Recurse -Force build
cmake -B build -G "Visual Studio 18 2026"
cmake --build build --config Release
```

---

## 已知编译坑点与规避

### 1. C99 复合字面量在 MSVC C++ 模式不可用

**问题**：`(Color){255,0,0,255}` 这种 C99 语法在 MSVC C++ 模式下报 C4576 错误。

**规避**：始终使用 C++ 花括号初始化：
```cpp
// ❌ 错误
DrawCircle(x, y, r, (Color){255, 0, 0, 255});

// ✅ 正确
Color c = {255, 0, 0, 255};
DrawCircle(x, y, r, c);
```

### 2. GCC 内建函数不可用

**问题**：`__builtin_sin` 等 GCC 内建函数在 MSVC 上不存在。

**规避**：使用 `<cmath>` 中的标准函数（`std::sin`、`std::cos` 等）。

### 3. CMake Generator 名称

**问题**：VS2026 的 CMake Generator 名称是 `"Visual Studio 18 2026"`，不是 `"18 2025"`。

**排查方法**：如果不确定 generator 名称，运行 `cmake --help` 查看"Available Generators"列表。

### 4. UTF-8 源文件编码（C4819 警告）

**问题**：我有一个疑问，源文件含中文注释，MSVC 默认按系统代码页（936/GBK）解析，UTF-8 无 BOM 文件会报大量 C4819 警告。

**规避**：CMakeLists.txt 和 build.bat 中已加 `/utf-8` 编译选项，告诉 MSVC 源文件是 UTF-8 编码：
```cmake
target_compile_options(${PROJECT_NAME} PRIVATE /W3 /fp:strict /utf-8)
```

### 5. 修改 PATH 后必须重启终端

**问题**：修改环境变量后，已打开的终端/VS Code 不会自动刷新 PATH。

**规避**：修改 PATH 后关闭所有终端窗口和 VS Code，重新打开。

### 6. raylib `DrawTexturePro` 负 srcRec.height + rotation 组合有 bug

**问题**：竖屏用 `DrawTexturePro` 配 `srcRec.height = -H_LOG` 修正 FBO Y 翻转，可用。
但横屏旋转时再用负 `srcRec.height` 叠加 `rotation` 参数，会导致画面错位/全黑/反向，反复调符号都修不好。

**规避**：横屏旋转不用 `DrawTexturePro` 的 rotation 参数，改用 [`rlgl`](../src/main.cpp) 手动四边形（`rlBegin(RL_QUADS)` + `rlTexCoord2f` + `rlVertex2f`），手动排 4 顶点 UV 实现旋转。
详见 [`plans/引擎细化-坐标系与渲染管线.md`](plans/引擎细化-坐标系与渲染管线.md) §4.2。UV 排列是该方案唯一"魔法常数"，已验证通过。

### 7. 横竖屏模式由窗口比例自动决定，无手动切换键

**约定**：窗口 `w > h` 自动横屏，否则竖屏。由 [`UpdateScreenMode()`](src/core/ScreenMode.h) 检测，
不要写手动按 V 切换的逻辑（早期冒烟测试有手动切换，已移除）。模式只影响渲染投影与输入重映射，逻辑层零变更。

### 8. 自机输入用累加式赋值才能对向抵消

**问题**：方向键赋值若写成 `moveX = spd`（覆盖式），先按左再按右时右会覆盖左，自机向右飞，无法抵消。

**规避**：用 `moveX = moveX + spd` / `moveX = moveX - spd`（累加式），对向键同时按住自然归零。

### 9. Win32 API 与 raylib 符号冲突（CloseWindow / ShowCursor）

**问题**：`#include <windows.h>` 与 raylib.h 同时引入会因 `CloseWindow` / `ShowCursor` 重定义报 C2733。

**规避**：当前冒烟测试用 raylib `MaximizeWindow()` 代替 Win32 API 获取工作区，无需引入 windows.h。
若后续确需 Win32 API，隔离到独立 .cpp（只含 windows.h 不含 raylib.h）并通过头文件暴露纯 C++ 接口。

---

## 项目结构

```
JO-Radvora/
├── AGENTS.md                      ← 本文件
├── CMakeLists.txt                 ← CMake 构建配置
├── build.bat                      ← 备用直接编译脚本（需 Developer Command Prompt）
├── JO-Radvora 引擎技术核心草稿.md  ← 原始设计文档
├── 补丁.md                        ← 设计补丁
├── plans/                         ← 细化架构文档
│   ├── 引擎细化-坐标系与渲染管线.md
│   ├── 引擎细化-SoA与物理网格.md
│   ├── 引擎细化-网络同步.md
│   ├── 引擎细化-帧率状态机横竖屏切换.md
│   └── 引擎细化-资源管理与代码结构.md
├── src/                           ← 源代码
│   ├── main.cpp                   ← 入口 + 冒烟测试
│   ├── core/                      ← 核心系统
│   │   ├── World.h                ← 全局常量
│   │   ├── ScreenMode.h           ← 横竖屏模式
│   │   ├── GameState.h/cpp        ← 状态机
│   │   └── GameLoop.h/cpp         ← 累加器主循环
│   ├── math/                      ← 数学库
│   │   ├── FixedPoint.h           ← Q16.16 定点数
│   │   ├── SinTable.h/cpp         ← 65536 正弦查表
│   │   └── Coord.h                ← 坐标变换
│   ├── ecs/                       ← 实体组件
│   │   ├── BulletPool.h           ← 子弹 SoA 池
│   │   ├── EnemyPool.h            ← 敌机 SoA 池
│   │   ├── ParticlePool.h         ← 粒子池
│   │   └── PlayerState.h          ← 玩家状态
│   └── physics/                   ← 物理
│       ├── Collision.h            ← 碰撞网格定义
│       └── Collision.cpp          ← 碰撞检测实现
└── build/                         ← 构建产物（gitignore）
```

---

## 架构关键决策

1. **坐标系**：底左原点，X→右，Y→上（前方），逻辑画布 2160×3840 竖屏
2. **网络**：客户端权威架构（非竞技，合作 PvE）
3. **导弹**：判归宿主、追归目标玩家（本地最高精度追踪）
4. **确定性**：Q16.16 定点数 + 65536 正弦查表（跨设备联机要求）
5. **自机**：零惯性，输入直接映射位置增量，无需速度插值
6. **帧率**：固定 60Hz 逻辑 + 累加器 + alpha 插值渲染

---

## 构建产物与发布打包

### 开发期构建产物（`build/Release/`）

编译后生成：
- `JO-Radvora.exe` — 主程序
- `levels/` — 镜像自根目录 `levels/`（CMake POST_BUILD 自动同步）

**运行方式（开发调试）**：
```powershell
cd C:\Users\27548\Desktop\JO-Radvora
.\build\Release\JO-Radvora.exe
```

> ⚠️ **工作目录必须是项目根**，因为 exe 内 `fopen("levels/level1.bin")` 等相对路径依赖 cwd。

### 发布产物（`dist/JO-Radvora/`）

**完整可移植包**，包含：
- `JO-Radvora.exe` — 主程序
- `levels/` — 关卡数据（`.fbs`、`.json`、`.bin`）

**生成方式**：CMake POST_BUILD 自动将 `build/Release/` 的 exe 和 `levels/` 镜像到 `dist/JO-Radvora/`（覆盖更新）。

**运行方式（分享/测试）**：
```powershell
cd dist/JO-Radvora
.\JO-Radvora.exe
```

> 📦 **dist 可直接压缩分享**，接收方解压后在该目录运行即可（无需安装、无外部依赖，静态链接 raylib）。

**为何需要 dist？**
- **开发期镜像**：每次编译自动同步，随时可分享当前进度（无需手动拷贝）
- **最终打包基础**：后续加入 installer、图标、README 时，直接在 `dist/` 基础上扩展

### Windows 安装程序（Inno Setup）

生成带安装向导、开始菜单、卸载功能的 `JO-Radvora-Setup.exe`：

**前置**：
- Inno Setup 7 已安装（`C:\Program Files\Inno Setup 7\ISCC.exe`）
- 脚本 [`installer/JO-Radvora.iss`](installer/JO-Radvora.iss)
- **VC++ 运行库** [`installer/vc_redist.x64.exe`](installer/vc_redist.x64.exe)（已下载，24.4MB）

> ⚠️ **CRT 链接策略说明**：本项目使用 `/MD`（动态 CRT），因为内置 raylib.lib 是 `/MD` 编译。
> 尝试 `/MT`（静态 CRT）会触发 LNK2019（raylib 的 `__imp_` CRT 导入符号无法解析），
> 需重新用 `/MT` 编译 raylib 才能解决（工作量大，且引入版本风险）。
> 最终选择 `/MD` + 安装包内置 VCRedist：对方电脑装一次 VCRedist 永久解决，
> 体验等同零依赖。详见 [`plans/白屏闪退诊断与修复.md`](plans/白屏闪退诊断与修复.md) §五。

**打包流程**：
```powershell
# 1. 先编译游戏（更新 dist/JO-Radvora/）
cmake --build build --config Release

# 2. 编译安装程序（从项目根运行）
& "C:\Program Files\Inno Setup 7\ISCC.exe" installer\JO-Radvora.iss
```

产物：[`installer/release/JO-Radvora-Setup.exe`](installer/release/JO-Radvora-Setup.exe)（直接可分发）

**脚本说明**：
- 安装到 `{autopf}\JO-Radvora`（Program Files，按用户权限自动选 32/64 位）
- 含开始菜单快捷方式 + 可选桌面/快速启动图标
- **自动检测并安装 VC++ 2015-2022 x64 运行库**（如果对方电脑未安装）
- 卸载时清理整个安装目录
- LZMA2 ultra64 压缩（exe 体积小）
- 当前仅英文界面（Inno Setup 7.0.1-beta 未内置简体中文 .isl）

> 💡 **后续增强**：提供 `icon.ico` 后在 .iss 取消 `SetupIconFile` 注释；提供 `LICENSE`/`README.md` 后取消对应注释；下载 `ChineseSimplified.isl` 到 Inno Setup Languages 目录后取消 `[Languages]` 中文行注释。

---

## Android 构建（arm64-v8a APK）

### 工具链

| 组件 | 版本/路径 | 备注 |
|------|-----------|------|
| Android SDK | `%LOCALAPPDATA%\Android\Sdk` | API 36 |
| NDK | r25c (`25.2.9519653`) | raylib 6.0 官方 CMake 兼容 |
| CMake | 4.1.2（SDK 自带） | AGP externalNativeBuild |
| Gradle | 8.12（本地缓存） | 避开 SSL 下载，用 FlatBuffers 自带 wrapper |
| AGP | 8.7.0 | Android Gradle Plugin |
| raylib 源码 | `参考文件/raylib-6.0源码/` | 通过 junction 链接到 `android/raylib-src` |

### 构建流程

```powershell
cd C:\Users\27548\Desktop\JO-Radvora\android

# Debug APK（调试用，1.3 MB）
.\gradlew.bat assembleDebug
# → app\build\outputs\apk\debug\app-debug.apk

# Release APK（发布用，已签名，807 KB）
.\gradlew.bat assembleRelease
# → app\build\outputs\apk\release\app-release.apk
```

### 架构关键决策

1. **raylib 官方 CMake**：[`android/app/CMakeLists.txt`](android/app/CMakeLists.txt) 使用 `add_subdirectory` 引入 raylib 源码，
   设置 `PLATFORM=Android`，让 raylib 自己的构建系统处理平台宏、链接库、native_app_glue 集成。
   这解决了之前手写编译配置导致的 `KHRONOS_APIENTRY` 宏冲突。

2. **中文路径 Junction**：raylib 源码在 `参考文件/raylib-6.0源码/`（中文路径），
   CMake + NDK ninja 不支持中文路径。通过 `mklink /J android\raylib-src 参考文件\raylib-6.0源码`
   创建英文 junction 链接绕过。

3. **fopen 自动重定向**：raylib 官方 CMake 在 Android 平台自动设置 `-Wl,--wrap=fopen`，
   将所有 `fopen()` 调用重定向到 APK assets 加载。游戏代码无需修改，`fopen("levels/level1.bin")`
   直接读取 APK 内 `assets/levels/level1.bin`。

4. **关卡资源打包**：`android/app/src/main/assets/levels/` 中的 `.bin`/`.json`/`.fbs`
   由 CMake POST_BUILD 自动从项目根 `levels/` 同步。

### APK 结构

```
app-debug.apk (~1.3 MB)
├── lib/arm64-v8a/libJO-Radvora.so  (1.3 MB，raylib 静态链接)
└── assets/levels/
    ├── level1.bin
    ├── level1.json
    └── level_schema.fbs
```

### Release 签名密钥（Keystore）

Keystore 已生成，有效期 10,000 天（约 27 年），可一直复用：

- **文件**：`android/joradvora.keystore`（已被 .gitignore 排除）
- **配置**：[`android/gradle.properties`](android/gradle.properties)（含密码，已被 .gitignore 排除）
- **签名方案**：APK Signature Scheme v2（apksigner 验证通过）

**验证签名**：
```powershell
cd android
"C:\Users\27548\AppData\Local\Android\Sdk\build-tools\36.1.0\apksigner.bat" verify --verbose ^
    "app\build\outputs\apk\release\app-release.apk"
```

> ⚠️ **待后续处理**：真机测试、触摸输入适配、横竖屏配置

---

## 数据驱动关卡编辑流程（FlatBuffers）

### 工具链

| 工具 | 位置 | 用途 |
|------|------|------|
| flatc | `tools/flatc.exe` | FlatBuffers 编译器（schema → C++ / JSON → binary） |
| Schema | `levels/level_schema.fbs` | 关卡数据结构定义 |
| JSON 源 | `levels/level1.json` | 人类可读的关卡脚本 |
| 二进制 | `levels/level1.bin` | 引擎加载的零拷贝格式 |

### 编辑关卡流程

1. **修改关卡脚本**：编辑 `levels/level1.json`（添加敌机、弹幕、导弹事件等）
2. **重新序列化**：
   ```powershell
   .\tools\flatc.exe --binary -o levels levels\level_schema.fbs levels\level1.json
   ```
   生成 `levels/level1.bin`（覆盖旧版）
3. **重新编译**：
   ```powershell
   cmake --build build --config Release
   ```
   CMake POST_BUILD 自动同步 `levels/` → `build/Release/` + `dist/JO-Radvora/`
4. **运行验证**：
   ```powershell
   cd dist/JO-Radvora
   .\JO-Radvora.exe
   ```

### 修改 Schema 流程（新增字段/类型）

1. **编辑 Schema**：修改 `levels/level_schema.fbs`（如新增 `PatternType::Laser`）
2. **重新生成 C++ 头**：
   ```powershell
   .\tools\flatc.exe --cpp -o src/flatbuf levels\level_schema.fbs
   ```
   覆盖 `src/flatbuf/level_schema_generated.h`
3. **修改代码**：在 `PatternLibrary.h`/`ScriptTimeline.h` 中适配新类型
4. **修改 JSON**：更新 `levels/level1.json` 使用新字段
5. **重新序列化 + 编译**（同上）

### 常见弹幕类型参数（`levels/level1.json` 示例）

```json
// Fan 扇形散射
{pattern_type:"Fan", bullet_count:8, base_angle:0, angle_spread:8192, speed:262144, ...}

// Ring 圆环
{pattern_type:"Ring", bullet_count:16, base_angle:0, speed:262144, ...}

// Aimed 自机狙
{pattern_type:"Aimed", base_angle:0, speed:327680, ...}

// Missile 追踪导弹
{pattern_type:"Missile", base_angle:32768, speed:229376, turn_rate:400, target_id:0, ...}
```

> 💡 **Q16.16 定点数转换**：浮点 `x` → `int(x * 65536)`
> 例：速度 3.5 → `229376`；角度用 Angle16（65536 = 360°），如 180° → `32768`

---

## 运行时控制

> 横竖屏切换由窗口比例自动检测（w>h 横屏，否则竖屏），无手动键。

| 按键 | 状态 | 功能 |
|------|------|------|
| 方向键/WASD | INGAME | 移动自机 |
| Shift | INGAME | 低速模式（精确移动） |
| Z / Space | INGAME | 射击 |
| **P** | INGAME ↔ PAUSED | 暂停 / 继续 |
| **R** | RESULT | 重开关卡（败北/通关后） |
| **ESC** | PAUSED | 继续游戏 |
| **ESC** | RESULT | 退出 |
| ESC | 其他 | 无效（已 `SetExitKey(0)` 禁用默认关窗，ESC 完全由状态机控制） |

### 状态机流程

`BOOT → LOADING → INGAME → (PAUSED / RESULT) → 重开(StartLevel) → INGAME`

- **INGAME**：唯一跑逻辑（FixedUpdate）的状态，其余状态冻结逻辑更新
- **PAUSED**：半透明遮罩 + "PAUSED" 文字，战场冻结
- **RESULT**：败北（GAME OVER，生命耗尽）/ 通关（STAGE CLEAR，剧本播完+敌机清空）
- 终局检测双条件见 [`plans/引擎细化-状态机运转.md`](plans/引擎细化-状态机运转.md) §2 接入点C
