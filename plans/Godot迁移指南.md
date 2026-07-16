# JO-Radvora → Godot 迁移指南

本文档总结当前 C++/raylib 实现的核心架构，并提供 Godot 4.x 实现建议。

---

## 1. 当前架构概览

### 1.1 核心设计决策

| 设计点 | C++/raylib 实现 | 迁移到 Godot 的考量 |
|---|---|---|
| **坐标系** | 左下原点，Y向上（逻辑世界 2160×3840） | Godot 默认左上原点 Y向下，需适配或保持自定义 |
| **确定性数学** | Q16.16 定点数 + 65536 正弦查表 | 若不做确定性联机，可直接用 float；否则需自定义定点 |
| **实体池** | SoA（Structure of Arrays） | Godot Node 池更直观，但批量绘制需考虑性能 |
| **碰撞** | 均匀网格 + 圆心距平方 | Godot Physics2D 自带空间分割，可直接用 Area2D |
| **关卡数据** | FlatBuffers（JSON → binary） | Godot Resource/JSON 更原生，可直接用 ResourceLoader |
| **状态机** | 手写 enum + TransitionTo() | Godot 内置状态机或用 AnimationTree |
| **横竖屏** | 手动 FBO 旋转 + rlgl | Godot Viewport + 旋转节点更简单 |

### 1.2 文件结构对应

```
src/                          →  Godot 项目结构建议
├── main.cpp                  →  Main.tscn ( autoload 根节点 )
├── core/                     
│   ├── World.h               →  Constants.gd ( 全局常量 )
│   ├── GameState.h/cpp       →  GameStateMachine.gd ( autoload )
│   └── GameLoop.h/cpp        →  GameLoop.gd ( autoload, _process/_physics_process )
├── ecs/                      
│   ├── BulletPool.h          →  BulletManager.gd + Bullet.tscn
│   ├── EnemyPool.h           →  EnemyManager.gd + Enemy.tscn
│   ├── BossPool.h            →  Boss.gd + Boss.tscn
│   ├── PlayerState.h         →  Player.gd + Player.tscn
│   ├── LaserPool.h           →  Laser.gd
│   ├── PlayerMissilePool.h   →  Missile.gd
│   ├── ParticlePool.h        →  GPUParticles2D 或自定义 ParticleManager
├── physics/
│   ├── Collision.h/cpp       →  Godot Physics2D ( Area2D + signals )
├── math/
│   ├── FixedPoint.h          →  若需要确定性：CustomFixed.gd
│   ├── SinTable.h/cpp        →  若需要确定性：预生成查表
│   ├── Coord.h               →  CoordTransform.gd
├── render/
│   ├── PatternLibrary.h      →  BulletPatternLibrary.gd
├── flatbuf/
│   ├── ScriptTimeline.h      →  LevelTimeline.gd ( 解析 JSON )
│   └── level_schema.fbs      →  level_schema.json ( 直接用 JSON )
levels/
│   ├── level1.json           →  直接复用或转 Godot Resource
```

---

## 2. 核心系统迁移详解

### 2.1 坐标系统

**当前实现**：
```
逻辑世界：左下原点 (0,0)，X→右，Y→上（推进方向）
画布尺寸：W_LOG = 2160, H_LOG = 3840 (竖屏 9:16)
渲染时 Y 翻转：ty = H_LOG - Y
```

**Godot 方案 A（保持自定义坐标）**：
```gdscript
# Constants.gd
const W_LOG = 2160
const H_LOG = 3840

# 逻辑坐标 → Godot 屏幕坐标
static func to_screen(logic_x: float, logic_y: float) -> Vector2:
    return Vector2(logic_x, H_LOG - logic_y)  # Y 翻转

# Godot 屏幕坐标 → 逻辑坐标  
static func to_logic(screen_x: float, screen_y: float) -> Vector2:
    return Vector2(screen_x, H_LOG - screen_y)
```

**Godot 方案 B（适配 Godot 坐标）**：
```gdscript
# 直接使用 Godot 左上原点 Y向下
# 子弹向下飞 → Y 递减（负方向）
# 需调整所有"前进=向上"的逻辑语义
```

> 建议：方案 A 更符合 STG "前进=向上"的直觉，迁移成本较低。

### 2.2 实体池

**当前 SoA 结构**：
```cpp
struct BulletPool {
    Fixed posX[MAX_BULLETS];
    Fixed posY[MAX_BULLETS];
    Angle16 spriteAngle[MAX_BULLETS];
    uint32_t flags[MAX_BULLETS];
    int activeCount;
};
```

**Godot 方案 A（Node 池）**：
```gdscript
# BulletManager.gd ( autoload )
var bullets: Array[Bullet] = []
const MAX_BULLETS = 20000

func spawn(x: float, y: float, angle: float, speed: float) -> Bullet:
    var b = bullet_scene.instantiate()
    b.position = Vector2(x, H_LOG - y)  # Y 翻转
    b.velocity = Vector2(sin(angle), cos(angle)) * speed
    add_child(b)
    bullets.append(b)
    return b

func _physics_process(delta):
    for b in bullets:
        if not b.active:
            continue
        b.position += b.velocity * delta
        # 碰撞、出界检测...
```

**Godot 方案 B（批量绘制优化）**：
```gdscript
# 用 MultiMeshInstance2D 批量绘制子弹
# 数据仍用 SoA 数组，但渲染走 GPU 批量
var positions: PackedVector2Array
var rotations: PackedFloat32Array
var multimesh: MultiMeshInstance2D

func _physics_process(delta):
    # 更新 SoA 数据
    for i in range(active_count):
        positions[i] += velocities[i] * delta
    
    # 同步到 MultiMesh
    multimesh.multimesh.set_instance_count(active_count)
    for i in range(active_count):
        var transform = Transform2D(rotations[i], positions[i])
        multimesh.multimesh.set_instance_transform_2d(i, transform)
```

> 建议：弹幕量 < 5000 用 Node 池简单；> 5000 用 MultiMesh 批量绘制。

### 2.3 碰撞检测

**当前实现**：
- 均匀网格空间分割（cellSize = 64）
- 圆心距平方判定（避免开方）
- 分层：敌弹 vs 自机 / 自机弹 vs 敌机

**Godot 方案**：
```gdscript
# 直接用 Area2D + body_entered signal
# Bullet.tscn: Area2D + CollisionShape2D (CircleShape2D)

# Bullet.gd
signal hit_target(target, damage)

func _on_area_entered(area):
    if area.is_in_group("enemy"):
        emit_signal("hit_target", area, damage)
        queue_free()

# Enemy.gd
func _on_bullet_hit(bullet, damage):
    hp -= damage
    if hp <= 0:
        queue_free()
```

> Godot Physics2D 内含空间分割，性能对 STG 弹幕量足够。
> 若需极致性能，可手动实现均匀网格（参考 [`Collision.h`](../src/physics/Collision.h)）。

### 2.4 状态机

**当前实现**：
```cpp
enum GameState { BOOT, LOADING, INGAME, PAUSED, RESULT };
void TransitionTo(GameState newState);
```

**Godot 方案 A（简单 enum）**：
```gdscript
# GameStateMachine.gd ( autoload )
enum State { BOOT, LOADING, INGAME, PAUSED, RESULT }
var current_state: State = State.BOOT

func transition_to(new_state: State):
    current_state = new_state
    match new_state:
        State.INGAME:
            # 开始游戏逻辑
        State.PAUSED:
            # 暂停
        State.RESULT:
            # 结果画面
```

**Godot 方案 B（AnimationTree）**：
```
用 AnimationTree 的 StateMachine 节点
每状态一个 AnimationNode
过渡用条件触发
```

> 建议：STG 状态简单，方案 A 足够。

### 2.5 关卡数据驱动

**当前 FlatBuffers 流程**：
```
level_schema.fbs → flatc → level_schema_generated.h
level1.json → flatc --binary → level1.bin
运行时加载 level1.bin（零拷贝）
```

**Godot 方案（直接 JSON）**：
```gdscript
# LevelTimeline.gd
var events: Array = []

func load_level(path: String):
    var file = FileAccess.open(path, FileAccess.READ)
    var json = JSON.parse_string(file.get_as_text())
    events = json["events"]

func tick(t: int):
    for ev in events:
        if ev["tick"] == t:
            dispatch_event(ev)

func dispatch_event(ev: Dictionary):
    match ev["type"]:
        "enemy_spawn":
            EnemyManager.spawn(ev["x"], ev["y"], ev["enemy_type"])
        "bullet_pattern":
            BulletPatternLibrary.dispatch(ev["pattern"])
```

> 建议：直接用 JSON，省去 FlatBuffers 编译步骤。
> 若需二进制压缩，用 Godot Resource (.tres) 格式。

### 2.6 Boss 系统

**当前实现要点**：
- 独立 BossPool（不复用 EnemyPool）
- 三阶段 AI（HP threshold 触发）
- 入场动画（BOF_ENTERING）+ 入场期间无敌
- 激光预警（LF_WARNING 细线闪烁 → 致命激光）
- 通关条件：`g_bossSpawned && (g_boss.flags & BOF_DEAD)`

**Godot 方案**：
```gdscript
# Boss.gd ( extends Node2D )
enum Phase { PHASE_1, PHASE_2, PHASE_3 }
enum BossState { ENTERING, ACTIVE, DEAD }

var hp: int = 2000
var max_hp: int = 2000
var current_phase: Phase = Phase.PHASE_1
var state: BossState = BossState.ENTERING
var entering_timer: float = 0.0

signal phase_changed(new_phase)
signal boss_defeated

func _ready():
    state = BossState.ENTERING
    entering_timer = 3.0  # 入场动画时长

func _physics_process(delta):
    match state:
        BossState.ENTERING:
            # 入场动画（从屏幕外移动到战场位置）
            position.y -= entering_speed * delta
            entering_timer -= delta
            if entering_timer <= 0:
                state = BossState.ACTIVE
                # 入场结束，开始受击
        
        BossState.ACTIVE:
            update_phase_by_hp()
            attack_logic()
        
        BossState.DEAD:
            # 死亡特效

func update_phase_by_hp():
    var new_phase = current_phase
    if hp <= max_hp / 3:
        new_phase = Phase.PHASE_3
    elif hp <= max_hp * 2 / 3:
        new_phase = Phase.PHASE_2
    
    if new_phase != current_phase:
        current_phase = new_phase
        emit_signal("phase_changed", new_phase)

func take_damage(dmg: int):
    if state == BossState.ENTERING:
        return  # 入场无敌
    hp -= dmg
    if hp <= 0:
        state = BossState.DEAD
        emit_signal("boss_defeated")

func attack_logic():
    match current_phase:
        Phase.PHASE_1:
            # 扇形散射
            if attack_cooldown <= 0:
                BulletPatternLibrary.fan(position, 8, 0, 45, 4.0)
                attack_cooldown = 80
        Phase.PHASE_2:
            # 激光预警 → 发射
            if laser_warn_timer > 0:
                laser_warn_timer -= delta
                # 绘制预警线
            else:
                BulletPatternLibrary.laser(position, 30, H_LOG)
                laser_warn_timer = 45  # 预警时长
```

---

## 3. 渲染管线迁移

### 3.1 横竖屏自适应

**当前实现**：
- 竖屏：战场画布直投物理窗口
- 横屏：战场画布逆时针旋转 90° + rlgl 手动四边形

**Godot 方案**：
```gdscript
# Main.tscn 结构
# └── Viewport ( 战场画布 )
#     └── CanvasLayer ( UI 层 )
#     └── Node2D ( 战场根节点，旋转控制 )

# ScreenAdapter.gd
func _ready():
    adapt_to_screen_mode()

func adapt_to_screen_mode():
    var screen_size = get_viewport().get_visible_rect().size
    var is_horizontal = screen_size.x > screen_size.y
    
    if is_horizontal:
        # 横屏：战场旋转 90°
        battle_root.rotation = -PI/2  # 逆时针 90°
        battle_root.scale = Vector2(screen_size.y / W_LOG, screen_size.x / H_LOG)
    else:
        # 竖屏：无旋转
        battle_root.rotation = 0
        battle_root.scale = Vector2(screen_size.x / W_LOG, screen_size.y / H_LOG)
```

### 3.2 批量弹幕渲染

**当前实现**：
- SoA 数据 → 每子弹 DrawCircle/DrawTexturePro

**Godot 方案（MultiMesh）**：
```gdscript
# BulletRenderer.gd
@onready var multimesh: MultiMeshInstance2D = $MultiMeshInstance2D

func _physics_process(delta):
    var count = BulletManager.active_count
    multimesh.multimesh.set_instance_count(count)
    
    for i in range(count):
        var b = BulletManager.bullets[i]
        var transform = Transform2D(b.angle, b.position)
        multimesh.multimesh.set_instance_transform_2d(i, transform)
        
        # 颜色可通过 instance_color 设置
        multimesh.multimesh.set_instance_color(i, b.color)
```

---

## 4. 网络同步（可选）

**当前设计**：
- 客户端权威架构（非竞技，合作 PvE）
- 确定性：Q16.16 定点数 + 正弦查表
- 主机广播发射事件，双端本地公式推演

**Godot 方案**：
```gdscript
# 若不需要确定性联机，直接用 Godot 高级 multiplayer API
# MultiplayerSpawner/MultiplayerSynchronizer

# 若需要确定性：
# 1. 自定义定点数 FixedPoint.gd
# 2. 预生成正弦表 SinTable.gd
# 3. 所有物理计算走定点

class_name FixedPoint
var raw: int  # Q16.16

static func from_float(f: float) -> FixedPoint:
    return FixedPoint.new(int(f * 65536))

func to_float() -> float:
    return float(raw) / 65536.0

func add(b: FixedPoint) -> FixedPoint:
    return FixedPoint.new(raw + b.raw)

func mul(b: FixedPoint) -> FixedPoint:
    var temp: int = raw * b.raw
    return FixedPoint.new(temp >> 16)  # Q32.32 → Q16.16
```

---

## 5. 迁移优先级建议

### Phase 1：核心框架（1-2 周）
1. 项目结构搭建（autoloads: GameLoop, GameState, BulletManager, EnemyManager）
2. Player 实现（移动、射击、碰撞）
3. 基础 BulletPool（spawn、update、出界删除）
4. 状态机（BOOT → INGAME → PAUSED → RESULT）

### Phase 2：关卡系统（1 周）
1. JSON 关卡解析
2. Enemy spawn timeline
3. BulletPatternLibrary（扇形、圆环、自机狙）

### Phase 3：Boss 系统（1 周）
1. Boss.tscn + Boss.gd
2. 三阶段 AI
3. 入场动画 + 无敌
4. 激光预警
5. HP 血条

### Phase 4：视觉效果（可选）
1. MultiMesh 批量弹幕渲染
2. 粒子特效（GPUParticles2D）
3. 横竖屏自适应

### Phase 5：网络同步（可选）
1. MultiplayerSpawner 同步实体
2. 确定性定点数（若需要）

---

## 6. 资源迁移清单

| 资源类型 | 当前 | Godot 方案 |
|---|---|---|
| 关卡数据 | levels/*.json | 直接复用 |
| 子弹贴图 | 无（冒烟测试用几何图形） | Sprite2D 或 MultiMesh mesh |
| 敌机贴图 | 无（冒烟测试用几何图形） | Sprite2D |
| Boss 贴图 | 无（冒烟测试用几何图形） | Sprite2D |
| 音效 | 无 | AudioStreamPlayer |
| 背景音乐 | 无 | AudioStreamPlayer |

---

## 7. 参考文档

- [`plans/引擎细化-坐标系与渲染管线.md`](引擎细化-坐标系与渲染管线.md) — 坐标系统详解
- [`plans/引擎细化-SoA与物理网格.md`](引擎细化-SoA与物理网格.md) — 实体池设计
- [`src/ecs/BossPool.h`](../src/ecs/BossPool.h) — Boss 状态机
- [`src/physics/Collision.h`](../src/physics/Collision.h) — 碰撞网格
- [`levels/level1.json`](../levels/level1.json) — 关卡 JSON 格式

---

祝你在 Godot 上的开发顺利！引擎设计思路已经沉淀好了，代码迁移只是形式转换。