# 汉化变更记录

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
