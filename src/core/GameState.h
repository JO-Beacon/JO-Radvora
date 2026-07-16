#pragma once
// JO-Radvora 引擎 - 游戏状态机
// 见 plans/引擎细化-帧率状态机横竖屏切换.md §2
// 状态机运转方案见 plans/引擎细化-状态机运转.md

namespace jo {

enum class GameState {
    BOOT,        // 引擎初始化
    MAIN_MENU,   // 主菜单
    LOADING,     // 资源/关卡加载
    INGAME,      // 战斗中
    PAUSED,      // 暂停（单机 or 主机全局暂停）
    RESULT       // 结算画面
};

// 结算类型：决定 RESULT 画面显示「GAME OVER」还是「STAGE CLEAR」
enum class ResultType {
    GAME_OVER,   // 败北：生命耗尽
    CLEARED      // 通关：剧本播完 + 敌机清空
};

// 全局状态
inline GameState g_gameState = GameState::BOOT;
inline ResultType g_resultType = ResultType::GAME_OVER;

// 切换状态（各状态的清理逻辑在 GameState.cpp 实现）
void TransitionTo(GameState newState);

} // namespace jo
