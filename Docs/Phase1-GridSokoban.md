# 基础网格与 Blueprint 接口

## 设计与边界

矩形网格从 (0,0) 到 (Size.X-1,Size.Y-1)，墙体和空地块都不可通行。North=+Y，East=+X。箱子与目标数量必须相等且至少一个，全部箱子在目标上即胜利，胜利后拒绝移动。允许玩家和箱子初始处于目标上。关卡校验检查配置是否合法，可解性需要实际试玩。

- `FSokobanRules`：普通 C++ 结构，集中持有关卡副本和运行状态。没有 Actor、物理、帧时间依赖。
- `USokobanLevelAsset`：Data Asset，保存格子配置、箱面权限、录制步数和提示图片。
- `ASokobanBoard`：规则的 Blueprint 入口与事件出口，不自动加载，不执行动画，无 Tick。
- `FSokobanMove`：一次移动结果，包含方向、主体前后坐标、被推箱子 ID 和前后坐标、胜利状态。失败不修改状态、不广播事件。

箱子数组索引为稳定 ID，移动不重排。每箱可配置四方向权限；未填写权限时四面都可推。影子位置和回放状态由同一个规则对象持有。完整的运行与美术接口见 [工程进度与美术接入](工程进度与美术接入.md)。

状态先完成原子修改，再同步广播 OnMoveCommitted，最后 OnWon。GetState 返回副本。事件回调期间拒绝重入移动/加载，避免一个提交事件被嵌套输入打断。OnLevelLoaded 在成功加载或重置后广播，初始已经完成的关卡紧接着广播 OnWon；加载失败保留旧状态并返回 Error。

## Blueprint 搭建

1. 完整编译后，在 Content Browser 中选择 Miscellaneous → Data Asset → SokobanLevelAsset，创建 `DA_Level01`。
2. 配置 Level：Size=(5,5)，PlayerStart=(1,1)，Boxes=[(2,1)]，Goals=[(4,1)]，Walls 留空。向东推两次应胜利。这些示例数据只填在资产里。
3. 创建 Actor 蓝图 `BP_SokobanBoard`，父类选 SokobanBoard。设置 LevelAsset=DA_Level01、CellSize=100。将一个实例放入地图；Actor 的位置是网格原点，保持比例为 1，可绕 Z 旋转。
4. 分别创建 Actor 蓝图 `BP_PlayerView`、`BP_BoxView`，加 StaticMesh。关闭物理模拟和碰撞，模型中心/底部偏移在 Mesh 组件里调整。它们没有移动规则，也不需要 CharacterMovement。地图中不用手工放这些表现 Actor。
5. 在 BP_SokobanBoard 的 BeginPlay，先 Bind Event to OnLevelLoaded、OnMoveCommitted、OnWon，然后调用 ResetLevel。检查返回值，失败时用 Print String 输出 Error。
6. OnLevelLoaded：销毁上次生成的主体和箱子表现 Actor，清空 BoxViews 数组。GetState → Break SokobanState。SpawnActor BP_PlayerView，位置=GridToWorld(Player)，保存引用。ForEach Boxes，以数组顺序 SpawnActor BP_BoxView，位置=GridToWorld(Array Element)，将引用 Add 到 BoxViews。这样 BoxViews[Index] 对应稳定 BoxId。墙和目标可在该事件中读取 LevelAsset.Level 的 Walls/Goals 循环生成静态网格；重置时也要清除旧墙/目标，避免重复生成。阶段一可以用不同材质的 Cube/Plane 表示墙和目标。
7. OnMoveCommitted：Break SokobanMove；将主体 SetActorLocation(GridToWorld(PlayerTo))。若 BoxId != -1，则 BoxViews[BoxId] → SetActorLocation(GridToWorld(BoxTo))。先用瞬移验证规则，再自行替换 Timeline 插值。
8. 动画可使用 PlayerFrom/PlayerTo 和 BoxFrom/BoxTo 转世界坐标，在同一个 Timeline 中同步插值。输入前检查 BP 的 bAnimating；事件开始设 true，Timeline Finished 设 false。OnLevelLoaded 停止 Timeline 并清除 bAnimating。规则不等待动画，也不受动画长度影响；快速输入的排队策略由表现层后续决定。当前可直接拒绝动画期间输入。
9. 输入可直接接在 BP_SokobanBoard：Class Defaults → Auto Receive Input=Player 0。Project Settings → Input 新建四个 Action Mapping：GridNorth=W/Up、GridEast=D/Right、GridSouth=S/Down、GridWest=A/Left。在蓝图添加对应 InputAction 的 Pressed → 检查 !bAnimating → TryMove(对应枚举)。本工程仍支持这种基本输入；无需另建 C++ 输入类。如自行使用 Enhanced Input，则添加 Mapping Context，并用 Started 触发一次，避免 Triggered 每帧移动。
10. OnWon 先接 Print String("Victory")。该事件表示逻辑完成，可能早于最后一步动画结束；需要等动画完成后展示的内容应在 BP 暂存胜利标记。
11. 加 CameraActor：Projection Mode=Orthographic，Ortho Width 例如 800；放在棋盘中心上方，Pitch=-90，调整 Yaw 让 +Y 在画面上方。关卡蓝图 BeginPlay → GetPlayerController → SetViewTargetWithBlend(CameraActor)。正交摄影机不参与网格判定。PIE 时点击游戏视口使键盘获得焦点。

ResetLevel 重新读取当前 LevelAsset；LoadLevel 可切换资产。每次成功加载都会重建表现。不要用世界碰撞或表现 Actor 的当前位置反推逻辑坐标。

## 编译与自动化测试

环境安装、编译命令和测试命令见根目录 [README](../README.md)。规则测试覆盖四方向移动、阻挡、单箱推动、胜利、重置、无效配置、确定性回放和影子行为。规则测试直接运行 C++ 状态，Blueprint 和美术表现按接线步骤验收。

## 文件清单

- Source/MySokobanGame/Public/SokobanTypes.h
- Source/MySokobanGame/Public/SokobanLevelAsset.h
- Source/MySokobanGame/Public/SokobanBoard.h
- Source/MySokobanGame/Private/SokobanTypes.cpp
- Source/MySokobanGame/Private/SokobanBoard.cpp
- Source/MySokobanGame/Private/Tests/SokobanRulesTests.cpp
- Docs/Phase1-GridSokoban.md
