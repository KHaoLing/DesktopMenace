<h1 align="center">Desktop Menace · 桌面小恶霸</h1>

<p align="center">你按下 Win + D，正好撞见一只猫在扒拉你的文件夹。</p>

<p align="center">
  <a href="https://github.com/KHaoLing/DesktopMenace/releases/latest"><strong>免费下载 Windows 版</strong></a> ·
  <a href="USAGE.md">使用指南</a> ·
  <a href="https://github.com/KHaoLing/DesktopMenace/issues">反馈问题</a> ·
  <a href="#给猫加餐">给猫加餐</a>
</p>

<p align="center">Windows 10 / 11 · 64 位 · 免安装 · 离线运行</p>

![八种花色的桌面猫](coat-preview.png)

## 领一只回桌面

1. 打开 [最新版下载页](https://github.com/KHaoLing/DesktopMenace/releases/latest)，在 **Assets（资源）** 里选 `DesktopMenace-v1.8.exe`，或下载同名 ZIP 并解压。
2. 把 EXE 放到常用文件夹，双击运行。按 **Win + D** 回到桌面找猫。它们只在桌面活动，打开窗口就会把它们挡住。
3. 在任务栏右下角找到猫咪图标。点开菜单，选花色、数量和尺寸，也可以调节它们有多黏人、多调皮。

首次运行默认开启登录后自启动，可在托盘菜单关闭。程序尚未进行代码签名，Windows 可能提示发布者未知。请从本仓库的发行页下载。

## 它们会做什么？

养一只，它会盯着你的光标，转身、蓄力，扑过去。养上几只，它们就会互相追逐、打闹，偶尔还要哈一口气。你离开一阵子，再回来时，可能正赶上一桌子猫睡午觉。

![猫咪动作预览](action-preview.png)

**想看看它们怎么扒拉图标？** 右键桌面，在「查看」中取消「自动排列图标」，再到猫咪托盘菜单勾选「扒拉桌面图标」。猫爪只会挪动图标，不会移动或删除文件。这个功能和「轻拍鼠标光标」每次启动时都默认关闭。

| 快捷键 | 功能 |
| --- | --- |
| **Ctrl + Alt + P** | 暂停或恢复猫咪活动 |
| **Ctrl + Alt + R** | 尝试还原本次运行中被猫挪动的图标，保留你手动调整的位置 |

最多同时养 8 只，选满就能集齐全部花色。支持迷你和标准两种尺寸、多显示器和高 DPI。遇到显示问题，可从托盘菜单打开「显示诊断」。

## 给猫加餐

所有功能都可以免费使用。如果猫咪让你在切回桌面时笑了一下，欢迎点一颗 ⭐，也可以请作者喝杯咖啡。

<details>
<summary>☕ 展开微信打赏码</summary>

<p align="center">
  <img src="docs/wechat-support.webp" width="310" alt="作者的微信支付收款码">
  <br>自愿打赏，金额随意。谢谢你喜欢这几只猫！
</p>
</details>

## 项目资料

[升级与卸载](USAGE.md#升级与卸载) · [版本记录](CHANGELOG.md) · [构建与测试](BUILD.md) · [灵感与致谢](CREDITS.md)

程序使用 C++17 和 Windows 系统 API 实现。猫咪的姿态与转向由程序实时计算，相关代码见 [live_rig.h](live_rig.h) 和 [pose.h](pose.h)。

发行版可免费下载使用。项目暂未采用开源许可证。如需修改后发布、再分发或商用，请先联系作者取得授权。
