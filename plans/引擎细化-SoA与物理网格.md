# JO-Radvora 引擎细化补丁：SoA 数据结构与物理均匀网格

本文档承接 [`plans/引擎细化-坐标系与渲染管线.md`](引擎细化-坐标系与渲染管线.md)。
所有坐标均指**逻辑世界坐标**（左下原点，X→右，Y→上/推进方向），画布基准 `W_log × H_log = 2160 × 3840`。

---

## 1. 总体存储策略：按类型分池，子弹 SoA 独占最高密度

不同实体类型字段差异大、数量级差异大，**不**做统一大数组（统一会引入空洞、降低缓存密度）。按类型拆分独立 SoA 池：

| 池 | 实体 | 典型峰值 | 存储形态 |
|---|---|---|---|
| `BulletPool` | 所有弹幕（固定弹+追踪弹） | 1万~5万 | SoA，最高密度，Swap-Back |
| `EnemyPool` | 敌机 | 数十~数百 | SoA，Swap-Back |
| `ParticlePool` | 特效粒子 | 数千 | SoA，Swap-Back |
| `PlayerState` | 自机 | 1~2（联机） | 单体结构体，非池 |

> 设计原则：只有量级最大的池才值得为缓存密度做极致 SoA。子弹是绝对主力，`BulletPool` 做到字段最精简；追踪弹因数量少（通常 <5%），其专属字段走**旁路并行数组**，不污染主 SoA 的扫描热路径。

---

## 2. BulletPool：主 SoA 结构

所有子弹共有的热字段集中排列，保证一次线性扫描只触碰这几列，最大化 cache line 利用率。

### 2.1 主 SoA 字段表（所有子弹共有，逻辑坐标）

| 字段 | 类型 | 含义 |
|---|---|---|
| `posX[]` | float | 逻辑 X |
| `posY[]` | float | 逻辑 Y（向上递增=前进） |
| `velX[]` | float | 逻辑速度 X |
| `velY[]` | float | 逻辑速度 Y |
| `radius[]` | float | 碰撞半径（逻辑单位） |
| `spriteAngle[]` | float | **逻辑朝向**，0° = 朝向 Y 正（前进方向）；渲染时再叠加屏幕模式偏移 |
| `flags[]` | uint32 | 位域：`ACTIVE`/`DEAD`/`TRACKING`/`HOST_AUTHORITATIVE`/`ENEMY_BULLET` 等 |
| `lifetime[]` | float | 剩余存活时间，≤0 则标记 DEAD |
| `damage[]` | uint16 | 命中伤害 |
| `spriteId[]` | uint16 | 贴图资源句柄索引 |

> `flags` 是 Swap-Back 与并发安全迭代的关键：迭代期不物理删除，先置 `DEAD`，在更新循环末尾统一压缩。

### 2.2 追踪弹旁路数组（仅追踪弹访问）

追踪弹专属字段放独立并行数组，按相同 `bulletIndex` 对齐，固定弹从不触碰——固定弹扫描热路径不被拖累：

| 字段 | 类型 | 含义 |
|---|---|---|
| `track_targetId[]` | uint32 | 目标实体 ID（自机/敌机） |
| `track_turnRate[]` | float | 每帧最大转向角速度 |
| `track_curAngle[]` | float | 当前指向角（追踪弹速度方向由此角推演，而非直线 vel） |

> 访问守则：更新循环中 `if (flags[i] & TRACKING)` 才读 `track_*[]`，否则按固定弹直线公式 `posX += velX*dt` 推演。

### 2.3 固定弹 vs 追踪弹的行为区分

| 类型 | 位置推演 | 来源 | 网络权威 |
|---|---|---|---|
| **固定弹** | `pos += vel * dt`，直线/抛物线（可选加速度） | 主机发射事件一次性广播（发射源、角度、初速、时间戳），双端本地公式推演 | 不逐帧同步，仅纠偏 |
| **追踪弹** | 每帧用 `turnRate` 逼近目标方向，再 `pos += vel` | 主机判定为准，关键帧广播目标向量 | 主机权威，客户端预测+周期纠偏 |

固定弹的初速可由 `发射角度` 与 `初速度标量` 解出：
```
velX = speed * cos(angle)
velY = speed * sin(angle)     // angle=0 朝 Y 正(前进), 与 spriteAngle 定义一致
```

---

## 3. Swap-Back 与并发安全迭代

遵循核心草稿 §3.2 的尾部交换覆灭，此处细化与迭代安全：

```mermaid
flowchart LR
    A[遍历活跃区间 0..activeCount] --> B{flags i 为 DEAD}
    B -- 是 --> C[将末项 activeCount-1 拷贝到 i]
    C --> D[activeCount 减1]
    B -- 否 --> E[更新该实体]
    D --> E
    E --> A
```

要点：
1. **迭代期不立即删除**：命中/出界只置 `flags[i] |= DEAD`，保证遍历索引稳定。
2. **压缩在循环内就地做**：遇到 `DEAD` 项时，把 `activeCount-1` 处的整行（含追踪旁路数据）拷到 `i`，再 `activeCount--`。注意若 `i == activeCount-1` 自身，跳过拷贝只减计数。
3. **整行拷贝**：Swap-Back 必须同步搬移主 SoA 全部列 + 追踪旁路列，保证 `bulletIndex` 在两套数组里始终对齐。
4. **容量预分配**：池在关卡加载时一次性 `reserve(MAX_BULLETS)`，运行期禁 `new/delete`。

---

## 4. 物理均匀网格空间分割

子弹量大，两两判定不可行。采用 2D 均匀网格做碰撞裁剪。

### 4.1 cell size 规则

```
cellSize = 2 * maxCollisionRadius     // 经验取值
```
- 设最大碰撞实体半径 `maxRadius`（含敌机、自机、子弹中最大者，逻辑单位）。
- 取 2 倍半径保证：任意两实体若可能碰撞，必落入相邻或同 cell，查询只需检 `3×3` 邻域。
- 例：`maxRadius = 32` 逻辑像素 → `cellSize = 64`。

### 4.2 网格规模与内存开销预估

基准画布 `2160 × 3840`，`cellSize = 64`：

| 项 | 计算 | 结果 |
|---|---|---|
| 网格列数 cols | `ceil(2160/64)` | 34 |
| 网格行数 rows | `ceil(3840/64)` | 60 |
| 总 cell 数 | 34×60 | 2040 |
| 每 cell 存储 | 子弹 index 列表（uint16） | — |
| 峰值子弹 20000 时的索引总量 | 20000 × sizeof(uint16) | 40 KB |

> 结论：网格元数据极小。主要成本在每帧重建网格桶。采用每帧 clear+重插，对 2 万实体仍可接受；若需进一步优化可改 double-buffer 网格，但先以单网格+clear 起步。

### 4.3 碰撞分组与查询

同一物理网格，但按碰撞层分桶，避免无关层互相检查：

| 层 | 实体 | 查询对手 |
|---|---|---|
| `LAYER_PLAYER_BULLET` | 自机弹 | `LAYER_ENEMY` 敌机 |
| `LAYER_ENEMY_BULLET` | 敌弹 | `LAYER_PLAYER` 自机 |
| `LAYER_ENEMY` | 敌机 | `LAYER_PLAYER_BULLET` |
| `LAYER_PLAYER` | 自机 | `LAYER_ENEMY_BULLET`, `LAYER_ENEMY` |

查询流程：
```
对每个待检实体 e:
  cell(e) = (floor(e.posX/cellSize), floor(e.posY/cellSize))
  for 邻域 3×3:
    for 该 cell 内对手层的每个实体 o:
      if dist2(e,o) <= (r_e + r_o)^2:   // 圆心距平方, 杜绝开方
        命中
```

### 4.4 与确定性联机的对齐

- 所有距离判定用**逻辑坐标**，与屏幕模式无关。
- `dist2` 用平方比较，两端浮点输入相同时结果一致。
- 主机权威命中事件通过 ENet reliable 通道下发确认，客户端本地命中仅作预测/反馈。

---

## 5. 待确认 / 后续承接

- [x] 按类型分池、追踪弹走旁路数组 —— 已拍板
- [x] `spriteAngle` 存逻辑朝向、屏幕偏移在渲染层叠加 —— 已拍板
- [ ] `MAX_BULLETS` 峰值取 2万 还是 5万 —— 待结合关卡设计定
- [ ] 网格是否需 double-buffer —— 先单网格起步，性能不达标再优化
- [ ] 抛物线/加速弹是否进主 SoA（加速度字段）—— 若关卡需要再加 `accX/accY` 列，暂不预留以保密度

后续网络同步细化将引用本文件的 `flags.HOST_AUTHORITATIVE`、`track_*` 与逻辑坐标基准。
