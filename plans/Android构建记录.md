# Android 构建记录

## 状态：✅ Debug + Release APK 构建均成功

```
Debug:   android/app/build/outputs/apk/debug/app-debug.apk     (1.3 MB)
Release: android/app/build/outputs/apk/release/app-release.apk (807 KB，已签名)
ABI: arm64-v8a (仅 64 位)
Native: libJO-Radvora.so (raylib 静态链接)
Assets: levels/level1.bin, level1.json, level_schema.fbs
签名: APK Signature Scheme v2 (已验证通过)
```

## 已完成

- ✅ Android 项目骨架（`android/` 目录）：Gradle + CMakeLists + MainActivity + AndroidManifest
- ✅ Gradle wrapper 就位（复用 FlatBuffers 自带的 jar，绕过 SSL 下载失败）
- ✅ Gradle 配置用本地缓存的 gradle-8.12-all
- ✅ NDK r25c 生效（`ndkVersion '25.2.9519653'` 写在 app/build.gradle）
- ✅ android_native_app_glue 集成（raylib 官方 CMake 自动处理）
- ✅ 关卡 assets 自动复制（levels/*.bin/*.json/*.fbs → APK assets/）
- ✅ 应用图标缺失问题修复（移除 mipmap 引用）
- ✅ Gradle→AGP→NDK→CMake→ninja 全链路打通
- ✅ raylib 官方 CMake 构建系统接入（解决了 EGL 宏冲突）
- ✅ 游戏源码（main.cpp 等）在 Android NDK 下编译通过
- ✅ APK 打包成功

## 关键技术决策

### 1. 使用 raylib 官方 CMake（而非手写编译配置）

之前手写 raylib 编译配置，导致 `KHRONOS_APIENTRY` 宏冲突（glad.h vs NDK egl.h）。

改用 raylib 官方 [`add_subdirectory()`](android/app/CMakeLists.txt:23)，设置 `PLATFORM=Android`，让 raylib 自己的构建系统处理：
- 平台宏定义（`PLATFORM_ANDROID`、`GRAPHICS_API_OPENGL_ES2`）
- android_native_app_glue 集成
- Android 链接库（`log android EGL GLESv2 OpenSLES atomic c`）
- 链接器 flags（`-Wl,--wrap=fopen` 自动重定向 fopen 到 AAssetManager）

### 2. 中文路径问题（Junction 绕过）

raylib 源码在 `参考文件/raylib-6.0源码/`（中文路径），CMake + NDK ninja 工具链无法处理中文路径。

解决方案：创建英文 junction 链接：
```cmd
mklink /J "android\raylib-src" "参考文件\raylib-6.0源码"
```

CMakeLists.txt 引用 `${CMAKE_CURRENT_SOURCE_DIR}/../raylib-src`。

### 3. FlatBuffers 仅需头文件

FlatBuffers 运行时是 header-only，不需要编译 `.cpp` 文件，只需添加 include 路径。

## 构建流程

```powershell
cd C:\Users\27548\Desktop\JO-Radvora\android

# Debug APK（调试用，含调试符号）
.\gradlew.bat assembleDebug
# → app\build\outputs\apk\debug\app-debug.apk (1.3 MB)

# Release APK（正式发布用，已签名 + strip 调试符号）
.\gradlew.bat assembleRelease
# → app\build\outputs\apk\release\app-release.apk (807 KB)
```

### Release 签名验证

```powershell
cd C:\Users\27548\Desktop\JO-Radvora\android
"C:\Users\27548\AppData\Local\Android\Sdk\build-tools\36.1.0\apksigner.bat" verify --verbose ^
    "app\build\outputs\apk\release\app-release.apk"
```

输出应包含 `Verifies` 和 `Verified using v2 scheme: true`。

## 签名密钥（Keystore）

### 首次生成（已完成）

```powershell
cd C:\Users\27548\Desktop\JO-Radvora\android
keytool -genkeypair -v -keystore joradvora.keystore -alias joradvora ^
    -keyalg RSA -keysize 2048 -validity 10000 ^
    -storepass joradvora123 -keypass joradvora123 ^
    -dname "CN=JO-Radvora, OU=Game, O=JO-Radvora Team, L=Shanghai, ST=Shanghai, C=CN"
```

- **文件**：`android/joradvora.keystore`（有效期 10,000 天 ≈ 27 年，可一直用）
- **配置**：[`android/gradle.properties`](android/gradle.properties)（密码在此文件，已被 gitignore）
- **签名方案**：APK Signature Scheme v2

> ⚠️ **keystore 和 gradle.properties 已被 .gitignore 排除**，不会进版本库。
> 如果换机器开发，需要重新生成 keystore 或从旧机器拷贝。

## 待后续处理

1. **真机测试**：需要连接 Android 设备验证运行
2. **触摸输入适配**：当前游戏用键盘，Android 需要触摸控制
3. **横竖屏适配**：raylib Android 默认横屏，竖屏弹幕需要配置
