# v1.5 — 发行优化

- 删除历史精灵、压缩资源及旧解码器；托盘图标由实时模型生成。
- 稀疏的屏幕裁切猫咪画布，共享全局桌面层级；仅上传变化的位图，单纯位置变化复用缓存；空闲 1 秒的画布释放，显著缩小时回收 DIB。
- 暂停停止定时器，后台全部睡稳时 250ms 更新，回到桌面恢复 16ms。
- 关机/注销查询保存偏好，确认结束会话时复用正常退出流程，尽力恢复图标；取消关机不退出。快捷键注册失败提示，菜单显示真实可用状态。
- 每显示器 DPI 自适应，75/100/125/150% 尺寸档，224px 实时采样输出与插值，保守碰撞预留。
- 保留 v1.4 自启动默认及原有自主入睡机制。

# Changelog

## 1.4 — First release candidate

- Default login startup, with a persistent opt-out and a tray toggle.
- Simplified tray menu and user-facing wording; removed display diagnostics and forced icon-test actions.
- Retains multi-monitor rendering, independent sleep and wake behavior, cat interactions, and continuous pose animation from 1.3.
