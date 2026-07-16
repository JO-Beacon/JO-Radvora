# 引擎功能扩展：自机武器升级 + 僚机 + 新弹幕 + Boss战

> 本文档规划四大功能模块的实现架构。每个模块独立可测试，按依赖顺序实施。

---

## 一、现状分析

### 当前自机武器
- [`ProcessInput()`](../src/main.cpp:88-101)：Z/空格射击，固定两列直射（spriteId=0，isEnemy=false），fireRate=4帧
- **无武器等级**、**无伤害递增**、**无僚机**

### 当前弹幕类型
- [`PatternLibrary.h`](../src/render/PatternLibrary.h)：Fan / Ring / Aimed / Missile 四类
- [`BulletPool.h`](../src/ecs/BulletPool.h)：SpawnFixed + SpawnTracking（追踪弹），无激光/螺旋

### 当前敌机
- [`EnemyPool.h`](../src/ecs/EnemyPool.h)：GRUNT / SPINNER / SNIPER / CARRIER 四种，无 Boss 类型
- 敌机被击杀后直接 SwapBack，无阶段切换逻辑

### 关卡数据
- [`level_schema.fbs`](../levels/level_schema.fbs)：TimelineEvent 按帧号触发 SpawnEnemy / FirePattern
- 无 Boss 战事件、无阶段切换

---

## 二、四大功能模块架构

```mermaid
graph TD
    A[自机武器升级] --> B[僚机系统]
    A --> C[新弹幕类型]
    D[Boss战系统] --> C
    D --> E[关卡阶段切换]
    
    subgraph 数据层
        F[PlayerState 扩展]
        G[BulletPool 扩展]
        H[EnemyPool 扩展]
        I[level_schema.fbs 扩展]
    end
    
    A --> F
    B --> F
    C --> G
    D --> H
    D --> I
```

---

## 三、模块 1：自机武器升级（power level）

### 设计思路
自机有 `powerLevel`（0~4），拾取道具升级。每个等级改变射击弹幕形态：

| powerLevel | 射击形态 | 弹数 | 弹型 |
|------------|----------|------|------|
| 0 | 双列直射 | 2 | 直线向上 |
| 1 | 三列直射 | 3 | 中间+左右各一 |
| 2 | 四列+微量扇形 | 4 | 两侧各一发微偏 |
| 3 | 五列+斜射 | 5 | 两翼斜上45° |
| 4 | 七列+跟踪导弹 | 7 | 含2发低速跟踪弹 |

### 实现变更

**[`PlayerState.h`](../src/ecs/PlayerState.h) 扩展**：
```cpp
int32_t powerLevel;     // 武器等级 0~4
int32_t bombCount;      // 炸弹数（X键释放）
// Init() 中初始化 powerLevel=0, bombCount=3
```

**[`ProcessInput()`](../src/main.cpp:88) 射击逻辑重构**：
- 抽取为 `FirePlayerWeapon()` 函数，根据 `powerLevel` 派发不同弹幕
- 每个等级硬编码弹幕形态（不通过 FlatBuffers，因为自机弹是固定玩法不是关卡数据）

### 炸弹系统
- **X 键释放炸弹**：清屏所有敌弹 + 对全屏敌机造成大量伤害
- 炸弹释放时给所有敌弹标记 `BF_DEAD`，敌机 hp -= 50
- 视觉效果：全屏白闪 + 扩散波纹粒子

---

## 三-A、道具掉落系统（模块1前置依赖）

### 设计思路
击杀敌机有概率掉落道具，道具在场上缓慢飘落，自机接触拾取。

### 道具类型

| 道具 | spriteId | 效果 | 掉落概率 |
|------|----------|------|----------|
| 红P（Power） | 10 | powerLevel+1（满级变为分数） | 15% |
| 蓝B（Bomb） | 11 | bombCount+1 | 5% |
| 绿L（Life） | 12 | lives+1（稀有） | 1% |
| 黄S（Score） | 13 | 加分 | 10% |

### 实现方案

**新增 [`ItemPool.h`](../src/ecs/ItemPool.h)**：
```cpp
enum ItemType : uint8_t {
    ITEM_POWER = 0,   // 红P
    ITEM_BOMB = 1,    // 蓝B
    ITEM_LIFE = 2,    // 绿L
    ITEM_SCORE = 3,   // 黄S
};

struct ItemPool {
    Fixed posX[MAX_ITEMS];
    Fixed posY[MAX_ITEMS];
    Fixed velY[MAX_ITEMS];    // 缓慢下落速度
    ItemType type[MAX_ITEMS];
    uint32_t flags[MAX_ITEMS]; // ACTIVE/DEAD
    int activeCount;
    
    void Spawn(Fixed x, Fixed y, ItemType t);
    void Update();  // 下落 + 出界删除
};
```

### 掉落逻辑
在 [`UpdateEnemies()`](../src/main.cpp:108) 中，敌机被击杀（EF_DEAD 标记前）：
```cpp
// 击杀时掷骰决定是否掉落
if (random < 0.15f) {
    ItemType t = ITEM_POWER;  // 15%红P
    if (random < 0.05f) t = ITEM_BOMB;      // 5%蓝B
    else if (random < 0.01f) t = ITEM_LIFE;  // 1%绿L
    else if (random < 0.10f) t = ITEM_SCORE; // 10%黄S
    g_items.Spawn(enemyX, enemyY, t);
}
```

### 拾取检测
- 自机半径 + 道具半径做圆碰撞（复用碰撞网格或直接暴力遍历）
- 拾取时播放粒子特效（小型爆发）
- 道具池容量 `MAX_ITEMS = 128`（足够）

### 确定性考虑
- `random` 用引擎内置确定性 PRNG（不能用 `rand()`），见 [`SinTable.h`](../src/math/SinTable.h) 的确定性约定
- 多人联机时掉落结果由主机生成并同步

---

## 四、模块 2：僚机系统

### 设计思路
- 自机配 **2 架僚机**（左右各一），跟随自机移动，有轻微延迟和偏移
- 僚机自动射击（不需按键），独立 fireCooldown
- 僚机自身无敌（简化设计），但自机被弹时僚机强制收回一段时间

### 僚机运动模型
僚机位置 = 自机位置 + 偏移，偏移随 `focused` 状态变化：

| 状态 | 左僚机偏移 | 右僚机偏移 |
|------|-----------|-----------|
| 非集中 (focused=false) | (-120, -60) | (+120, -60) |
| 集中 (focused=true) | (-40, -80) | (+40, -80) |

僚机用 lerp 跟随目标位置（不是瞬移），有惯性感。

### 实现变更

**新增 [`Wingman.h`](../src/ecs/Wingman.h)**：
```cpp
struct Wingman {
    Fixed posX, posY;
    Fixed prevPosX, prevPosY;
    int32_t fireCooldown;
    int32_t fireRate;      // 比自机慢，如 8 帧
    bool active;           // 被弹后短暂收回
    int32_t reviveTimer;   // 收回倒计时
    
    void Init();           // 初始化到自机两侧
    void Update(PlayerState& owner, BulletPool& bullets, bool focused);
};
```

- 僚机数据**不用 SoA 池**（固定 2 架，单体结构体数组即可）
- 僚机射击产生 `isEnemy=false` 的自机弹，伤害=5（低于自机主炮 10）

### 碰撞处理
- 僚机**不参与碰撞检测**（无敌），简化设计
- 自机被弹时，僚机 `active=false`，120帧后自动复活

---

## 五、模块 3：新弹幕类型

### 3.1 激光 Laser

**特性**：瞬时直线伤害区域，持续数帧，宽度固定（如 40 逻辑像素）
**双方都能用**：自机高 powerLevel 解锁激光，Boss 也能发射激光攻击自机。

**实现方案**：
- 不用 BulletPool 存储（激光不是弹丸，是区域）
- 新增 `LaserPool`：存储起点、方向、宽度、持续帧数、伤害、`isEnemy` 标记
- 碰撞检测：
  - 敌方激光（isEnemy=true）→ 检测是否命中自机
  - 自方激光（isEnemy=false）→ 检测是否命中敌机
  - 判定：点到直线的距离 < width/2
- 视觉：半透明矩形 + 端点光晕（敌方红色，自方蓝绿色）

**新增 [`LaserPool.h`](../src/ecs/LaserPool.h)**：
```cpp
enum LaserFlags : uint32_t {
    LF_ACTIVE  = 1 << 0,
    LF_ENEMY   = 1 << 1,   // 敌方激光 vs 自方激光
};

struct LaserPool {
    Fixed originX[MAX_LASERS];    // 发射点
    Fixed originY[MAX_LASERS];
    Angle16 angle[MAX_LASERS];     // 方向
    Fixed width[MAX_LASERS];       // 宽度
    Fixed length[MAX_LASERS];      // 长度（覆盖屏幕则填满）
    int32_t lifetime[MAX_LASERS];  // 剩余帧
    int32_t damage[MAX_LASERS];    // 每帧持续伤害
    uint32_t flags[MAX_LASERS];    // ACTIVE/ENEMY
    int activeCount;
};
```

### 3.2 螺旋弹 Spiral

**特性**：从一点持续旋转发射，角度每帧递增，形成螺旋图案

**实现方案**：
- 不需要新 Pool，复用 BulletPool 的 SpawnFixed
- 新增 `PatternType::Spiral`：发射时记录起始角，后续帧（由 ScriptTimeline 驱动）持续偏移角度发射
- 关卡数据中用一个 TimelineEvent 触发螺旋发射器，持续 N 帧

**[`PatternLibrary.h`](../src/render/PatternLibrary.h) 新增**：
```cpp
inline void FireSpiral(BulletPool& pool, Fixed x, Fixed y, 
                       const PatternParams& p, int32_t tick) {
    // tick 驱动旋转：每帧角度 += spread
    Angle16 a = p.baseAngle + static_cast<Angle16>(tick * p.spread);
    pool.SpawnFixed(x, y, a, p.speed, p.radius,
                    p.lifetime, p.damage, p.spriteId, p.isEnemy);
}
```

### Schema 扩展
```fbs
enum PatternType : byte {
    Fan = 0,
    Ring = 1,
    Aimed = 2,
    Missile = 3,
    Spiral = 4,    // 新增：螺旋弹
}
```

---

## 六、模块 4：Boss 战系统

### 设计思路
Boss 是**特殊敌机**，有多个攻击阶段，HP 降到阈值切换阶段：

| 阶段 | HP 范围 | 攻击模式 |
|------|---------|----------|
| 1 | 100%~66% | 螺旋弹 + 定时自机狙 |
| 2 | 66%~33% | 激光扫射 + 扇形弹幕 |
| 3 | 33%~0% | 狂暴：全模式混合 + 召唤杂兵 |

### 实现变更

**[`EnemyPool.h`](../src/ecs/EnemyPool.h) 扩展**：
```cpp
enum EnemyType : uint8_t {
    ENEMY_GRUNT = 0,
    ENEMY_SPINNER,
    ENEMY_SNIPER,
    ENEMY_CARRIER,
    ENEMY_BOSS,        // 新增 Boss 类型
    ENEMY_TYPE_COUNT
};

// Boss 专属字段（旁路数组，仅 BOSS 访问）
int32_t  bossPhase[MAX_ENEMIES];        // 当前阶段 0/1/2
int32_t  bossPhaseHpThreshold[MAX_ENEMIES]; // 阶段切换 HP 阈值
int32_t  bossPhaseTimer[MAX_ENEMIES];   // 阶段内计时器（驱动攻击轮换）
```

**[`UpdateEnemies()`](../src/main.cpp:108) 新增 Boss AI 分支**：
- Boss 不出界删除（移动限制在屏幕上半区）
- 按 `bossPhase` 和 `bossPhaseTimer` 轮换攻击模式
- HP 降到阈值时切换阶段，触发全屏闪烁特效

**[`level_schema.fbs`](../levels/level_schema.fbs) 扩展**：
```fbs
table EnemySpawn {
    // ... 现有字段 ...
    is_boss:       bool  = false;     // 是否为 Boss
    boss_max_hp:   int   = 1000;      // Boss 总 HP
}
```

### Boss 渲染
- Boss 体型大（半径 200+），多色分段绘制
- HP 条显示在屏幕顶部
- 阶段切换时闪烁 + 粒子爆发

---

## 七、实施顺序与依赖

```mermaid
graph LR
    M0[模块0 道具掉落] --> M1[模块1 自机武器升级]
    M1 --> M2[模块2 僚机]
    M1 --> M3[模块3 新弹幕]
    M3 --> M4[模块4 Boss战]
    
    M0 --> T0[测试: 道具掉落拾取]
    M1 --> T1[测试: 武器升级手感]
    M2 --> T2[测试: 僚机跟随射击]
    M3 --> T3[测试: 激光/螺旋视觉效果]
    M4 --> T4[测试: Boss 三阶段战斗]
```

### 实施步骤

#### 步骤 0：道具掉落系统（基础设施）
1. 新增 [`ItemPool.h`](../src/ecs/ItemPool.h) 结构体 + Spawn/Update/SwapBack
2. World.h 增加 `MAX_ITEMS = 128`
3. main.cpp 全局声明 `g_items`，FixedUpdate 调用 Update
4. UpdateEnemies 敌机击杀时掷骰掉落（红P 15% / 蓝B 5% / 绿L 1% / 黄S 10%）
5. 碰撞检测增加自机-道具拾取逻辑
6. 渲染道具（程序绘制不同颜色方块）

#### 步骤 1：自机武器升级
1. `PlayerState.h` 增加 powerLevel、bombCount
2. main.cpp 抽取 `FirePlayerWeapon()` 函数，实现 5 级弹幕形态
3. 道具拾取时更新 powerLevel（满级改为加分）/ bombCount / lives
4. 实现 X 键炸弹（清屏敌弹 + AOE 伤害 + 全屏白闪特效）
5. 修改 `StartLevel()` 重置 powerLevel、bombCount

#### 步骤 2：僚机系统
1. 新增 `Wingman.h` 结构体 + Init/Update 方法
2. main.cpp 全局声明 2 架僚机，FixedUpdate 中调用 Update
3. 僚机射击产生自机弹（伤害=5，fireRate=8帧）
4. 僚机位置随 focused 状态变化（集中时收拢）
5. 自机被弹时收回僚机（active=false，120帧后复活）

#### 步骤 3：新弹幕类型
1. Schema 增加 `PatternType::Spiral`
2. 重新生成 `level_schema_generated.h`（flatc）
3. PatternLibrary 增加 FireSpiral + DispatchPattern 分支
4. 新增 `LaserPool.h`（激光数据结构 + isEnemy标记 + 碰撞 + 渲染）
5. 自机 powerLevel≥3 时解锁前方窄激光（持续伤害）
6. main.cpp FixedUpdate 集成激光更新和双向碰撞

#### 步骤 4：Boss 战（放在 level1 末尾）
1. EnemyPool 增加 ENEMY_BOSS 类型 + Boss 专属旁路数组
2. Schema 增加 is_boss / boss_max_hp 字段
3. UpdateEnemies 增加 Boss AI（三阶段：螺旋弹→激光扫射→狂暴混合）
4. 渲染 Boss（大体型 + 顶部HP条 + 阶段切换闪烁）
5. level1.json 末尾增加 Boss 生成事件
6. 重新序列化 level1.bin

#### 步骤 5：整合测试
1. 完整游戏流程：击杀杂兵 → 掉落道具 → 武器升级 → 僚机射击 → Boss 战
2. 验证所有弹幕类型（扇形/环形/自机狙/导弹/螺旋/激光）
3. 验证 Boss 三阶段切换 + HP 条
4. 性能验证：20000 弹 + 激光 + Boss + 道具同时运行
5. 重新序列化 level1.bin + 编译验证

---

## 八、已确认的设计决策

1. ✅ **武器升级道具**：击杀敌机随机掉落（需实现 ItemPool 道具系统）
2. ✅ **激光双方都能用**：自机高 powerLevel 解锁，Boss 也能发射，用 isEnemy 标记区分
3. ✅ **Boss 战位置**：放在 level1 末尾，杂兵波次打完后出现 Boss，单关卡
