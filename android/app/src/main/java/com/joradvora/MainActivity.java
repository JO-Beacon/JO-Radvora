package com.joradvora;

import android.app.Activity;
import android.os.Bundle;
import android.view.WindowManager;

/**
 * JO-Radvora 主 Activity
 * 
 * raylib Android 后端需要这个 Activity 作为入口点。
 * Native 库 (libJO-Radvora.so) 由 System.loadLibrary 自动加载。
 */
public class MainActivity extends Activity {

    // 加载 native 库
    static {
        System.loadLibrary("JO-Radvora");
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        
        // 全屏 + 保持屏幕常亮
        getWindow().setFlags(
            WindowManager.LayoutParams.FLAG_FULLSCREEN |
            WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON,
            WindowManager.LayoutParams.FLAG_FULLSCREEN |
            WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON
        );
        
        // 隐藏导航栏（沉浸式）
        getWindow().getDecorView().setSystemUiVisibility(
            android.view.View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            android.view.View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
            android.view.View.SYSTEM_UI_FLAG_FULLSCREEN
        );
        
        // 调用 native 初始化（raylib Android 后端会接管窗口）
        nativeInit();
    }

    @Override
    protected void onResume() {
        super.onResume();
        nativeResume();
    }

    @Override
    protected void onPause() {
        super.onPause();
        nativePause();
    }

    @Override
    protected void onDestroy() {
        super.onDestroy();
        nativeDestroy();
    }

    // Native 方法声明（由 raylib Android 后端实现）
    private native void nativeInit();
    private native void nativeResume();
    private native void nativePause();
    private native void nativeDestroy();
}