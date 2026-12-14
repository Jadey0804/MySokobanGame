# 第一阶段：基础网格推箱

## 设计与边界

仅新增 C++ 与本文档，不创建或修改任何 uasset。矩形网格从 (0,0) 到 (Size.X-1,Size.Y-1)，未配置墙壁的位置都是地板。North=+Y，East=+X。箱子与目标数量必须相等且至少一个；全部箱子在目标上即胜利，胜利后拒绝移动。允许玩家和箱子初始处于目标上。关卡校验不分析可解性。

- `FSokobanRules`：普通 C++ 结构，集中持有关卡副本和运行状态。没有 Actor、物理、帧时间依赖。
- `USokobanLevelAsset`：Data Asset，只保存网格尺寸、出生点、墙、目标、箱子。
- `ASokobanBoard`：规则的 Blueprint 入口与事件出口，不自动加载，不执行动画，无 Tick。
- `FSokobanMove`：一次移动结果，包含方向、主体前后坐标、被推箱子 ID 和前后坐标、胜利状态。失败不修改状态、不广播事件。

箱子数组索引为稳定 ID，移动不重排。将来可将箱子初始配置扩展成带四方向权限的结构；方向是明确的命令枚举，可以在外围记录 N 步指令。未来历史、影子位置应加入集中状态，仍由规则一次提交。不添加目前不用的影子和颜色字段。当前普通箱子四面都可推动，且不旋转。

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

本机引擎位于 `D:\ruanjian\UE_5.5`，Build.version 为 5.5.4。首次添加反射类型建议保存并关闭编辑器，使用完整编译而非 Live Coding：

```powershell
& 'D:\ruanjian\UE_5.5\Engine\Build\BatchFiles\Build.bat' MySokobanGameEditor Win64 Development '-Project=D:\Document\MyProjects\MySokobanGame\MySokobanGame.uproject' -WaitMutex -NoHotReloadFromIDE
```

也可右键 uproject 生成 VS 工程，在 VS 选择 Development Editor / Win64 后 Build。

如 UBA 因内存压力持续暂停，可在命令末尾添加 `-NoUBA -NoUBALocal -MaxParallelActions=1`，改为普通单进程编译。

编辑器测试：Tools → Debug → Session Frontend → Automation，搜索 `Sokoban.Rules`，运行四个测试。命令行测试：

```powershell
& 'D:\ruanjian\UE_5.5\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' 'D:\Document\MyProjects\MySokobanGame\MySokobanGame.uproject' /Engine/Maps/Entry -unattended -nop4 -nosplash -NullRHI '-ExecCmds=Automation RunTests Sokoban.Rules;Quit' '-TestExit=Automation Test Queue Empty' '-ReportExportPath=D:\Document\MyProjects\MySokobanGame\Saved\Automation\Phase1' '-abslog=D:\Document\MyProjects\MySokobanGame\Saved\Logs\Phase1Tests.log'
```

四组测试：Movement（四方向、边界、墙、无拉箱）、PushAndWin（单箱推动、事件数据、胜利、重置）、BlockedPush（箱后墙、第二箱、边界以及失败状态不变）、ValidationAndReplay（无效配置、失败加载保留状态、确定性命令重放、多箱全部到位、初始胜利）。测试直接运行纯规则，不依赖地图或 Blueprint。Blueprint 接线、模型表现与动画需要按上述步骤在编辑器中手动验收。

## 文件清单

实际验证（2026-11-03）：UE 5.5.4 Development Editor / Win64 完整编译与链接通过。四组 Sokoban.Rules 自动化测试全部 Success，进程退出码 0；报告位于 Saved/Automation/Phase1/index.json，日志位于 Saved/Logs/Phase1Tests.log。Blueprint 连接和视觉表现未在编辑器中搭建或验证。未进行打包测试。

后续目录整理：模块头文件移至 Public，源文件移至 Private，测试移至 Private/Tests，Build.cs 保留在模块根目录。整理后反射生成及全部 C++ 编译通过；最终链接因正在运行的编辑器占用 DLL 而失败，未重跑自动化测试。上述四组通过结果来自整理前。已重新生成解决方案文件。

- Source/MySokobanGame/Public/SokobanTypes.h
- Source/MySokobanGame/Public/SokobanLevelAsset.h
- Source/MySokobanGame/Public/SokobanBoard.h
- Source/MySokobanGame/Private/SokobanTypes.cpp
- Source/MySokobanGame/Private/SokobanBoard.cpp
- Source/MySokobanGame/Private/Tests/SokobanRulesTests.cpp
- Docs/Phase1-GridSokoban.md

没有更改 Build.cs、配置或已有资产。按用户追加要求，将 SokobanGame 子目录的 .git、.gitignore、.gitattributes 移到工程根目录，保留 main 分支和初始提交；.gitignore 增加 .idea/。没有提交或推送。源码、配置和 uproject 现在可由根目录仓库管理，构建输出和缓存仍被忽略。
