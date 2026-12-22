# 汉化变更记录

## 00.14-zhCN.4

基线：上游 `ocelot-oss/Vreed` 00.14（TITLE ID `VITARD001`）。本版聚焦阅读手感：翻页延迟、点击即显与读者按键整体重排；同时包含 `00.14-zhCN.3` 的确认 / 返回键互换（`○` 确认、`×` 返回），zhCN.3 未单独发布 Release。

### 新增

- **读者按键重排**：按 PS Vita 手感重新分配阅读器按键。
  - `START`：呼出阅读菜单（菜单内不含「退出应用」项，避免与 `PS+START` 截屏冲突）。
  - `SELECT`：独占「跳转到页面」选择器（原与 L+R 共用）。
  - `L+R`：书签开关（原为「跳转页面」）。
  - `△`：切换阅读模式；`□`：切换页边距。
  - 物理十字键：按屏幕方向翻页。横屏 `←/→` 为 ±1 页、`↑/↓` 为 ±10 页；竖屏（左 / 右）随屏幕旋转重新映射。方向在旋转前以 raw 快照采集，正文阅读与页面选择器共用同一套步进。
  - 双摇杆：菜单与列表用任意一侧摇杆滚动（左右摇杆各维护独立连发计时），PDF 放大时平移视图。
- **点击翻页即显**：
  - 空闲帧预取下一页：复制当前阅读会话、推进一页并完成解析 / 分页 / 双页纹理准备，点击后直接呈现。
  - 点击动画时长上限收紧为 `tapCapMs = 150`（`src/reader/transition.hpp`），滑动手势保持原动画时长与拖动语义。
  - 预取结果按场景 key 校验后复用，换书或排版变更立即失效。

### 优化

- **降低翻页延迟**：阅读页纹理缓存、翻页抓图复用（`turn_transaction`）、手势触发门槛放宽、分页宽度增量累计，消除重复整页重绘。
- 连发节奏拆分：十字键沿用 350ms 首延迟 / 110ms 重复，摇杆为 400ms / 110ms；摇杆倾斜不再被误判为翻页。

### 修改文件

- `src/app/app.cpp`、`src/app/app.hpp`：菜单项、页面选择器、书签、阅读模式 / 页边距分发与预取调度。
- `src/platform/vita.cpp`、`src/platform/vita.hpp`：按键重排、摇杆方向边沿与 `stickX/stickY` 模拟量、raw 方向快照、`in.quit` 恒定 `false`。
- `src/input/input.hpp`、`src/input/touch.cpp`、`src/input/triggers.hpp`：新增输入字段，`TriggerAction` 增加 `bookmark`，L+R 由 `jump` 改为书签弦。
- `src/reader/layout.cpp`、`src/reader/transition.cpp/.hpp`、`src/reader/turn_transaction.cpp/.hpp`：分页宽度增量、点击时长上限、翻页抓图复用。
- `src/rendering/renderer.cpp`、`src/rendering/renderer.hpp`：阅读页纹理缓存与预取纹理。
- `src/i18n/zh_texts.cpp`：新增「菜单 / 跳转到页面 / 页边距 / 书签（L+R）/ 设置 / 返回书架」等中文文案。
- `tests/interaction_test.cpp`：跟随 L+R 书签弦更新断言。

### 兼容性

- TITLE ID `VITARD001`、数据目录 `ux0:/data/VitaReader/` 均不变，可直接覆盖安装，书籍、设置、阅读进度与书签保留。
- 应用内不再提供「退出」：`START` 现在只打开阅读菜单，退回主界面请按 `PS` 键。此项替代 zhCN.3 中「`START`（退出）」的描述。

## 00.14-zhCN.3

基线：上游 `ocelot-oss/Vreed` 00.14（TITLE ID `VITARD001`）。本版按 PS Vita 日式键位习惯调整确认 / 返回语义。

### 修改

- **确认 / 返回键互换**：`○` 由「返回」改为「确认 / 打开 / 选择」，`×` 由「确认 / 打开 / 选择」改为「返回 / 取消 / 关闭」。
  - 输入层：`src/platform/vita.cpp` 中 `in.open` 由 `SCE_CTRL_CROSS` 改为 `SCE_CTRL_CIRCLE`，`in.back` 由 `SCE_CTRL_CIRCLE` 改为 `SCE_CTRL_CROSS`。
  - 界面提示同步：书库提示「○ 打开 · 点击选择 · △ 选项」、书架提示「○ 选择 · × 返回 · △ 关闭 · L/R 浏览」、阅读菜单「× 或 △：关闭」、进度条面板「点击进度条 · ○ 确认 · × 取消」，英文 / 法文原文同步替换。

### 兼容性

- TITLE ID、数据目录 `ux0:/data/VitaReader/` 均不变，可直接覆盖安装，书籍、设置、阅读进度保留。
- `△`（选项 / 关闭）、`□`（书签）、`START`（退出）、方向键与 L/R 键位不变。

## 00.14-zhCN.2

基线：上游 `ocelot-oss/Vreed` 00.14（TITLE ID `VITARD001`）。本版只修复渲染与排序缺陷，界面文案与汉化范围不变。

### 修复

- **界面按钮 / 选项缺字**：
  - 字形图集固定 1024×1024，写满后 `atlas_add_glyph()` 插入失败只 `continue`，不扩容不重建，导致浏览书库后新增字形被静默丢弃。现默认 2048×2048（分配失败回退 1024×1024），插入失败时清空图集重建并重试一次。
  - `vita2d_font_draw_text` 等绘制路径补充 `font->atlas` / `texture` 空指针保护，避免字体资源异常时崩溃或整屏无字。
  - 内嵌字体由 7621 字子集替换为完整 Noto Sans SC（20976 汉字，覆盖 CJK 统一汉字基本区与扩展 A 常用字）。
  - 界面中的 `✕`（U+2715）无字形，统一替换为 `×`（U+00D7）。
- **目录 / 书库排序错乱**：列表比较从 `std::string` 字典序改为自然排序（`asciiDigit` / `asciiFold` / `compareNatural` / `titleLess` / `nameLess`），数字段按数值比较、英文字母忽略大小写、其余按 UTF-8 码位比较。`第2期` 现在正确排在 `第10期` 之前；选择书籍目录后的列表与书库书架同时生效。

### 修改文件

- `assets/fonts/NotoSansSC-Regular.otf`（1574876 → 8331336 字节，子集 → 完整字体）
- `src/i18n/zh_texts.cpp`（3 处 `✕` → `×`）
- `src/storage/library.cpp`（新增自然排序并接入书架与目录列表）
- `third_party/libvita2d-font/texture_atlas.c`、`texture_atlas.h`（新增 `texture_atlas_clear()`、图集尺寸调整）
- `third_party/libvita2d-font/vita2d_font.c`（绘制空指针保护）

### 兼容性

- TITLE ID、数据目录 `ux0:/data/VitaReader/` 均不变，可直接覆盖安装 zhCN.1，书籍、设置、阅读进度保留。
- 显存紧张时图集自动回退 1024×1024，最坏情况与旧版行为一致（不再出现整段缺字，仅在极端场景回退）。

## 00.14-zhCN.1

基线：上游 `ocelot-oss/Vreed` 00.14（TITLE ID `VITARD001`）。

### 新增

- 简体中文界面，109 条字符串全量翻译，覆盖书架、阅读菜单、排版设置、目录浏览、书签提示、EPUB / PDF / 存储错误提示。
- 三语切换 `English → 中文 → Français`，可持久化，重启保持。
- 内嵌 Noto Sans SC 子集字体（7621 字，GB2312 全集），解决中文缺字与中文书名显示问题。
- LiveArea 背景图（840×500）与启动图（280×158）替换。

### 修改

- `tr()` 增加中文查表分支，调用点保持不变。
- 界面文本绘制改用 `vita2d_font_*`，PGF 仅作兜底。
- CMake 打包清单新增中文字体与字体许可证。

### 兼容性

- TITLE ID 不变，可覆盖安装旧版 Vreed，书籍、设置、阅读进度保留。
- 未安装字体异常时自动回落系统字体，不影响启动。
