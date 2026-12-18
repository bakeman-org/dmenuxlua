# dmenu with lua as config file

## Usage

```sh
./dmenu -h                       # 帮助
./dmenu -v                       # 版本（来自 VERSION 文件，编译期写入）
./dmenu -cfg ./sample-config.lua # 使用指定配置文件（本地调试）
make test                        # 构建并运行冒烟测试
```

## 内置宠物窗口

`sample-config.lua` 的 `pet` 段开启后，dmenu 自己加载预绘制的 XPM 帧
（默认 `assets/ghost-pet/0.xpm` 等），创建一个小窗口贴在 dmenu 窗口的
`side` 一侧（`gap` 为像素间距），动画帧间隔为 `frame_ms`。`scale` 做最近邻缩放，
`bob` 控制上下漂浮幅度（0 关闭）。`body` / `outline` / `accent` 分别重着色
XPM 中的 `w` / `#` / `p` 三种颜色键，可把幽灵改成任意配色。dmenu 移动/缩放时
宠物跟随，dmenu 退出时宠物窗口自动销毁。`asset` 也可以是单个 `.xpm` 文件。
素材延后到主窗口显示后再加载，避免拖慢启动；`xpet-with-config` 仅作为参考，
未做修改。
