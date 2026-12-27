# GT5 Recomp（简体中文）

本页翻译自[英文 README](../README.md) 的开头部分。以英文页面为准，英文页面也更新得更及时；下面的链接都指向英文页面。
启动器和游戏内的 F1 菜单有简体中文；安装程序只有英文。

**Gran Turismo 5**（PS3，中文名《跑车浪漫旅 5》）的非官方 PC 移植版，用你自己的游戏副本在你的电脑上构建。支持
Windows 10 和 11，另有原生 [Linux 版](LINUX.md)。请不要与另一个 GT5 移植
[Project Tourline 5](https://github.com/mathewdouglas/Project-Tourline-5) 或 GT5 Prologue 的移植混淆。

<a id="master-mod"></a>

## 支持 GT5 Master Mod

欧版和美版支持 [GT5 Master Mod](https://gt5mm.gt-mod.site/)（作者 Nenkai 和 ddm）。在启动器中：**模组** > **浏览** > **GT5 Master Mod** >
**安装**。这一个按钮会把游戏更新到 2.11，从该模组自己的网站下载最新版，并重新构建游戏。[更多（英文）](GAME-VERSIONS.md#game-mods)

<a id="what-this-is"></a>

## 它是什么，不是什么

**它是静态重编译。** 游戏自己的代码在你的电脑上被翻译一次，变成一个 Windows 程序：

- PS3 主处理器（PowerPC）的代码被翻译成 C++，辅助处理器（SPU）的代码被翻译成 C，用的是
  [ps3recomp](https://github.com/sp00nznet/ps3recomp) 的工具。然后由 Clang 编译成适合你的 x64 处理器的程序。
- 游戏周围的一切都为 PC 重新编写：PS3 的系统库、图形芯片（用 Direct3D 12 或 Vulkan 绘制）、声音、控制器、文件和存档。
  不需要 PS3 固件。
- 没有模拟器在运行游戏。`gt5.exe` 就是编译好的游戏。有一小部分仍是解释器：翻译时没有提前找到的辅助处理器代码会逐步执行。
  游戏日志会记录每一次这样的执行；在这里检查过的运行中，这个数字一直是零。

**RPCS3（PS3 模拟器）只在这些地方用到：**

- 安装时，移植版自己的解锁工具会从 GitHub 上 RPCS3 源代码的两个公开文件中读取索尼的解密密钥，版本固定，并用 SHA-256 校验。
  本仓库不包含任何密钥。
- RPCS3 社区的游戏补丁（`patch.yml`）可以在启动器的 **模组** 页面中转换成模组，前提是你主动选择。
- 参考了 RPCS3 来了解 PS3 的行为，但没有复制它的代码。
- RPCS3 的存档可以直接复制过来（[存档](FAQ.md#saves)）。

**它不是什么：**

- 它不是游戏本身。你需要自己光盘的转储；游戏在你的电脑上由它构建出来，构建出的文件绝不能分享。任何已经带有游戏的下载
  （Telegram、哔哩哔哩、百度网盘、夸克、Yandex 或其他地方）都不是本项目发布的。
- 它还不完整。游戏的大部分内容都能运行，但在很多电脑上，处理器会让比赛低于每秒 60 帧。
- 它不是由索尼或 Polyphony Digital 制作的，也没有与他们合作。

<a id="what-you-need"></a>

## 需要什么

- **64 位 Windows 10 或 11**，或 64 位 Linux。
- **你自己的 GT5 光盘转储**：欧版（BCES00569）、美版（BCUS98114）或亚洲版（BCAS20108），可以是包含 `PS3_GAME`
  的文件夹，也可以是已解密的 `.iso`。光盘版本 1.00 就够了：之后可以在启动器里把游戏更新到最高 2.17，并安装
  GT5 Master Mod（[各版本的运行情况](COMPATIBILITY.md#game-copies)）。已有玩家用亚洲版（中文文字）跑过比赛。
- **支持 SSE4.2 的 64 位处理器**（Intel 2008 年以后，AMD 2011 年以后）。
- **支持 Direct3D 12（或 Vulkan）的显卡**。
- **至少 8 GB 内存**；16 GB 时首次构建更快。
- **安装盘约 25 GB 可用空间**。
- **安装时需要联网**：约 1.5 GB 的构建工具和移植版代码。网络较慢或受限时，安装程序会重试；如果下载一直失败，请在
  Discord 上提问。

<a id="how-long"></a>

## 需要多长时间

在较新的台式机上，第一次大约一小时；笔记本或较老的 4 核处理器会更久。安装程序会为你的电脑估算时间，并在每一步显示。
之后的更新只重新构建改动过的部分，通常几分钟。

<a id="install"></a>

## 三步安装

1. 从[发布页面](https://github.com/MormonFTP-hub/gt5-recomp/releases)下载
   **[GT5-Installer.bat](https://github.com/MormonFTP-hub/gt5-recomp/releases/latest/download/GT5-Installer.bat)**
   并双击运行。如果 Windows 对下载的文件发出警告，选择 **更多信息**，然后选择 **仍要运行**。
2. 选择你的游戏（转储中包含 `PS3_GAME` 的文件夹，或 `.iso`）和安装文件夹，阅读 **Install** 上方的许可说明，然后点击
   **Install**。
3. 完成后，双击桌面上的 **Gran Turismo 5 (PC)**，然后点击 **开始游戏**。

本仓库和 [RecompLauncher](https://recomplauncher.com/game/gt5-recomp) 是仅有的官方获取渠道。

<a id="will-it-run"></a>

## 我的电脑能运行吗？

过去十年里几乎任何装有 DirectX 12 显卡的 Windows 电脑都能构建并启动游戏。比赛则不同：比赛中决定帧率的是
**处理器**，而不是显卡，16 辆车满员的比赛是最吃力的情况。玩家的反馈：

- 较老的 6 核处理器上，16 辆车的比赛用游戏默认设置约为 **每秒 30 到 35 帧**，用较轻的设置约 55 帧。对手在 8 辆以下时大多能保持 60 帧。
- 较新的 8 核处理器或较快的 6 核处理器上，比赛在 45 到 60 帧之间，起步时会下降。
- 4 核处理器或笔记本上，目前比赛中会明显低于 30 帧。
- **Steam Deck** 用它自己的设置接近 60 帧，用游戏默认设置约 33 帧。

[`check-my-pc.ps1`](https://github.com/MormonFTP-hub/gt5-recomp/raw/main/check-my-pc.ps1) 会在安装前检查你的电脑，
用简单的话（英文）告诉你大概能跑多少：右键 > **使用 PowerShell 运行**。它不安装、不修改任何东西，也不联网。
详细信息和完整表格：[Will it run on my PC?](WILL-IT-RUN.md)

<a id="is-it-safe"></a>

## 安全吗？

安装程序是一个文本文件，运行前可以先打开阅读。它从[这份列表](SAFETY.md#downloads)中的地方下载本项目的代码和开源构建工具，
用脚本里写好的校验值检查每一个下载，然后用你的光盘构建游戏。所有东西都放在你选择的一个文件夹里。它不会向 Windows
安装任何东西，也不需要管理员权限。

- Windows 可能会显示 **“Windows 已保护你的电脑”**，因为文件没有签名：选择 **更多信息** > **仍要运行**。
- 杀毒软件可能会拦截构建或游戏，因为 `gt5.exe` 是在你的电脑上生成的，别的电脑上没有完全相同的文件。请在杀毒软件中允许安装文件夹
  （不是整个磁盘），然后点击 **Try again**。不要关闭杀毒软件。
- 已经带有游戏的副本不是本项目发布的，里面可能有任何东西，而且无法更新。更多：[Is it safe?](SAFETY.md)

<a id="help"></a>

## 帮助

- 先看：[问答](FAQ.md) 和 [已知问题](../STATUS.md#known-problems)。
- 提问：[Workshop Discord](https://discord.gg/xvhGcuD7Kk)（#gt5-help）。
- 报告问题：[问题表单](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml)，附上启动器 >
  **?** > **保存报告** 生成的 `.zip`（文件中会去掉你的用户名和文件夹路径）。
