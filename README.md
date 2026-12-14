# MySokobanGame

使用 Unreal Engine 5.5.4 开发的俯视正交推箱子游戏。主体与影子配合推动不同颜色边的箱子，所有箱子到达目标后通关。工程包含 C++ 规则、Blueprint 界面、关卡数据和关卡编辑器。

## 下载与运行

环境要求为 Windows、Unreal Engine 5.5.4、Visual Studio 2022，以及「使用 C++ 的游戏开发」工作负载和 Windows SDK。需要安装 MSVC v143 14.38 工具集，可在 Visual Studio Installer 的单个组件中选择。

1. 点击仓库的 **Code → Download ZIP** 并解压，或使用下面的命令克隆。
2. 右键 `MySokobanGame.uproject`，选择 **Generate Visual Studio project files**。菜单缺失时可先通过 **Switch Unreal Engine version** 关联到已安装的 5.5 引擎。
3. 打开生成的解决方案，选择 **Development Editor / Win64**，构建 `MySokobanGame` 游戏项目。
4. 双击 `MySokobanGame.uproject`，打开默认地图 `L_SokobanMVP`，点击 **Play** 并点击游戏视口。

```powershell
git clone https://github.com/Jadey0804/MySokobanGame.git
```

首次启动会生成本地缓存并编译着色器。源码、Config、Content、关卡 DA、界面蓝图和下方说明图片均随仓库下载。Binaries、Intermediate、Saved、DerivedDataCache 和 IDE 工程文件会在本地生成。

## 操作与关卡

WASD 或方向键移动，R 重新开始。主体每次成功移动推进一个回合，达到指定步数后影子出现，再逐步重放此前记录的指令。金边允许主体推，黑边允许影子推，灰边允许双方推。

关卡位于 `Content/SokobanMVP/Levels`。打开 `L_SokobanMVP`，在大纲中选中 `SokobanBoard`，通过 **Level Asset** 选择关卡，保存后重新 Play。

关卡编辑器入口为 **工具 → 推箱子关卡编辑器**。编辑后保存为 Data Asset，再赋给棋盘。未配置提示图片的关卡仍可正常运行。

## 编译与测试

关闭编辑器，在工程根目录打开 PowerShell。将下面的引擎路径替换为自己的安装位置。

```powershell
$engineRoot = 'C:\Program Files\Epic Games\UE_5.5'
$projectFile = Join-Path $PWD 'MySokobanGame.uproject'
& "$engineRoot\Engine\Build\BatchFiles\Build.bat" MySokobanGameEditor Win64 Development "-Project=$projectFile" -WaitMutex -NoHotReloadFromIDE -NoUBA -NoUBALocal
```

编辑器中打开 **工具 → 调试 → 会话前端 → 自动化**，搜索 `Sokoban` 并运行。也可使用命令行测试。

```powershell
$reportPath = Join-Path $PWD 'Saved\Automation\Sokoban'
& "$engineRoot\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" $projectFile /Game/SokobanMVP/L_SokobanMVP -unattended -nop4 -nosplash -NullRHI -nosound '-ExecCmds=Automation RunTests Sokoban;Quit' '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$reportPath"
```

测试包含网格移动、阻挡、推箱、胜利、影子回放、编辑器绘制与保存，以及 Play 会话中的按键通关和重开。测试会在临时 Play 会话中加载固定演示关，不改变地图保存的关卡选择。

Blueprint 和美术接口见 [工程进度与美术接入](Docs/工程进度与美术接入.md)，关卡制作步骤见 [关卡制作说明](Docs/Sokoban-MVP.md)。

## 图一：游戏说明和操作提示

![图一：游戏说明和操作提示](Docs/images/game-instructions.png)

## 图二：关卡编辑器位置

![图二：关卡编辑器位置](Docs/images/level-editor-location.png)

## 图三：更换关卡步骤

![图三：更换关卡步骤](Docs/images/change-level.png)
