# Vreed 简体中文版（下游汉化仓库）

> 本仓库是 [ocelot-oss/Vreed](https://github.com/ocelot-oss/Vreed) 的**下游汉化分支（downstream fork）**，由 Moyxi-Team 维护，**不是**上游官方项目。
> 上游版权与设计归原作者所有；本仓库只追加简体中文界面、内嵌中文字体与 LiveArea 美化素材，并跟随上游版本同步功能。
> 上游英文说明见 [README_upstream.md](README_upstream.md)。

Vreed 是运行在已破解 **PS Vita** 上的原生 EPUB / PDF 阅读器：书架浏览、暖纸/纯黑 OLED 主题、书签丝带、双页跨页、卷页动画、PDF 双指缩放。

## 版本对应

| 项目 | 值 |
| --- | --- |
| 上游版本 | 00.14 |
| 本仓库汉化版本 | 00.14-zhCN.4 |
| TITLE ID | `VITARD001`（与上游一致，可直接覆盖安装） |
| 数据目录 | `ux0:/data/VitaReader/`（升级不清空书籍、设置与阅读进度） |
| 授权 | AGPL-3.0（沿用上游，见 [LICENSE](LICENSE)） |

## 汉化内容

- **界面全量简体中文**：109 条界面字符串全部翻译，覆盖书架、阅读菜单、排版设置、目录浏览、书签提示与全部错误提示（EPUB / PDF / 存储）。
- **三语切换**：`English → 中文 → Français` 循环，书架中按 **△ → 界面语言：** 切换，选择立即生效并写入配置，重启后保持。
- **内嵌中文字体**：打包完整 `NotoSansSC-Regular.otf`（20976 个汉字，覆盖 CJK 统一汉字基本区与扩展 A 常用字），界面文字与**中文书名/作者**均可正常显示，不再依赖系统 PGF 字体的字形覆盖。
- **LiveArea 美化**：`bg.png`（840×500）与 `startup.png`（280×158）替换为复古书房插画，`icon0.png` 保留上游图标。
- 阅读正文内容（EPUB / PDF 内的文字）不做翻译，本汉化只针对界面与提示。

## 本版改动（zhCN.4）

本版改的是**阅读操作手感**，界面汉化范围不变；同时包含 zhCN.3 的确认 / 返回键互换（`○` 确认、`×` 返回），zhCN.3 未单独发布。

- **按键重排**：`START` 阅读菜单、`SELECT` 页面跳转、`L+R` 书签、`△` 阅读模式、`□` 页边距；十字键按屏幕方向翻页（横屏左右 ±1 页、上下 ±10 页，竖屏随屏幕旋转重新映射）；双摇杆滚动菜单，PDF 放大时平移。
- **点击翻页即显**：空闲帧预取下一页（解析 + 分页 + 双页纹理），点击后立即呈现；点击动画上限 150ms，滑动手势保持原动画。
- **翻页延迟下降**：阅读页纹理缓存、翻页抓图复用、手势门槛放宽、分页宽度增量累计。
- **应用内不再退出**：`START` 只打开菜单，退回主界面请按 `PS` 键。
- 完整条目见 [CHANGELOG-zhCN.md](CHANGELOG-zhCN.md)。

## 历史修复（zhCN.2）

- **界面按钮 / 选项缺字**（两种根因叠加）：
  - 字形图集溢出：libvita2d-font 的字形图集固定 1024×1024，写满后 `atlas_add_glyph()` 插入失败只做 `continue`，既不扩容也不重建，浏览书库后新增的字形（按钮、选项、提示）被静默丢弃。现图集提升为 2048×2048（显存不足时回退 1024×1024），并在插入失败时清空图集重建后重试一次，同时为字体绘制补了空指针保护。
  - 字体覆盖不足：内嵌字体原为 7621 字子集，超出部分的汉字无字形；现替换为完整 Noto Sans SC（20976 汉字）。
  - 界面中的 `✕`（U+2715）字体不含该字形，已统一改为 `×`（U+00D7）。
- **目录 / 书库排序错乱**：原实现用 `std::string` 字典序比较标题，导致 `第10期` 排在 `第2期` 之前、`-10` 排在 `-2` 之前。现改为自然排序（数字段按数值比较、其余按 UTF-8 码位比较、英文字母忽略大小写），**选择书籍目录后的列表**与**书库书架**同时生效。

## 下载与安装

1. 在 [Releases](../../releases/tag/zhCN-00.14.4) 下载 `Vreed_00.14_zhCN.4.vpk`（同页附带 `.sha256` 与完整源码归档）。
2. 用 VitaShell 安装 VPK；TITLE ID 与原版一致，可覆盖安装，书籍、设置、阅读进度全部保留。
3. 首次启动会在 `ux0:/data/VitaReader/books/` 建立书籍目录，把 `.epub` / `.pdf` 放入后按 **△ → 刷新书籍**。
4. 切换语言：书架按 **△ → 界面语言：中文**。

## 构建

与上游一致，直接复用官方 CI：

- 工作流 `.github/workflows/build-vita.yml`：先在 `ubuntu-24.04` 跑 11 套可移植测试，再在 `vitasdk/vitasdk:2026.08-20260815` 容器内构建 MuPDF 并重打包，产物为 `Vreed.vpk` 与完整源码归档。
- **注意**：本仓库作为 fork 存在，GitHub 不会因 push 自动触发工作流，需在 Actions 页面手动 `Run workflow`，或执行 `gh workflow run "Build Vreed" -R Moyxi-Team/vita-vreed-zhCN --ref main`。
- 本地构建步骤见 [docs/BUILD.md](docs/BUILD.md)，需 export `VITASDK`。

## 汉化改动清单

见 [docs/汉化说明.md](docs/汉化说明.md)。zhCN.1 共涉及 7 个文件：4 个修改、3 个新增（含字体与 LiveArea 素材）；zhCN.2 另修改 5 个文件（字体资源、界面文本、书库排序、字形图集、字体渲染），详见该文档「zhCN.2 修复」章节；zhCN.4 另修改 16 个文件（按键输入、阅读会话、渲染缓存、界面文案、测试断言），条目见 [CHANGELOG-zhCN.md](CHANGELOG-zhCN.md)。

## 已知限制

- 书名、作者显示依赖内嵌字体的覆盖范围，GB18030 之外的扩展区生僻字（如部分古籍用字、异体字）仍会显示为空白。
- LiveArea 插画为个人美化素材，不随上游更新，重编时不会自动跟随。
- 界面为等宽中文字形（23px 基准），极长中文标题会按上游逻辑自动截断为 `...`。

## 致谢

- 上游项目：[ocelot-oss/Vreed](https://github.com/ocelot-oss/Vreed)
- VitaSDK、MuPDF、libvita2d-font、xxlibs 等依赖
- 字体：Noto Sans CJK SC（SIL Open Font License 1.1，见 `assets/fonts/LICENSE-NotoSansSC.txt`）
