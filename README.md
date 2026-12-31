# Web Annotate Studio

> **衍生作品声明**：本项目是基于 **[EditHere](https://github.com/Inginnng/EditHere)**（v0.14.20）的**非官方二次开发衍生版本**。
> 原项目作者：**印迹（Inginnng）**。关于原项目 EditHere 的完整功能介绍、下载与文档，请直接前往原作者仓库：**<https://github.com/Inginnng/EditHere>**。
> 本仓库与原作者无隶属或背书关系；在此向原作者致以诚挚的敬意与感谢。完整署名、依赖清单与许可说明见 [ATTRIBUTION.md](ATTRIBUTION.md)。

简体中文 | [English](README.en.md)

**Web Annotate Studio** 为 EditHere 的桌面标注工作台新增了完整的**内置浏览器 + 网页批注（Web 模式）**：直接在窗口里打开本地或线上网页，冻结当前视口后用原有标注工具圈点，导出的反馈 JSON 会自动带上被标注元素的 DOM 定位信息（选择器 / 组件 / 源码文件），让 AI 直接定位并修改前端代码。

## 下载

[![下载 Windows 免安装版](https://img.shields.io/badge/%E2%AC%87-%E4%B8%8B%E8%BD%BD%20Windows%20%E5%85%8D%E5%AE%89%E8%A3%85%E7%89%88%20ZIP-2f75f0?style=for-the-badge&logo=github&logoColor=white)](https://github.com/qiuqiu19950918-hue/web-annotate-studio/releases/latest/download/WebAnnotateStudio-win-x64.zip)

- 最新发行版：**v0.14.20**（Windows x64 免安装版，解压后运行 `EditHere.exe`；需要 WebView2 Runtime，Windows 10 1809+）
- 校验文件：[SHA256SUMS.txt](https://github.com/qiuqiu19950918-hue/web-annotate-studio/releases/latest/download/SHA256SUMS.txt) · 全部版本与更新说明：[Releases](https://github.com/qiuqiu19950918-hue/web-annotate-studio/releases/latest)

## 核心优化点

| 优化点 | 说明 |
| --- | --- |
| **网页直接批注** | 顶部地址栏输入 URL 即可打开网页页签；实时网页按画布区域叠加显示，React 工作台、右侧批注栏与底部工具栏始终可用，省去「截图 → 导入 → 标注」的往返。 |
| **DOM 定位写入反馈** | 冻结视口时读取网页元素清单；导出反馈时每个批注对象携带最小包含元素的 `web` 定位（`selector`、`tag`、`text`、`rect`，Vue 开发构建下还有 `component` 与 `file`），AI 可直接据此定位源码。 |
| **实时 / 冻结一键切换** | 选择任意标注工具自动冻结当前视口；工具栏「选择与移动」旁的「隐藏网页 / 显示网页」开关随时在实时网页与标注快照间切换，已有批注保留。 |
| **滚动后批注自动跟随** | 网页滚动后重新冻结，批注按页面滚动位移整体平移；滚出视口的批注不再绘制在画布上、也不会混入导出的反馈 JSON（本地项目仍保留），避免批注错位或误导出。 |
| **更顺手的画布与批注交互** | 新增「清除批注」（带确认，支持 Ctrl+Z 撤销）；大爆炸候选块按普通淡虚线 / 悬停实线 / 选中 2px 实线分层；批注栏底部操作按钮单行紧凑排布；网页页签缩略图带网页标识与实时状态点。 |
| **更干净的二次开发版本** | 移除工作台「AI 解析」入口，并删除程序内更新检查、下载、安装逻辑：启动不再弹更新提示，也不再访问原版 GitHub / Gitee / AtomGit 的发行接口。 |

## Web 模式怎么用

### 手动

1. 启动后，在顶部地址栏输入网址并回车（例如 `http://127.0.0.1:5173/`）。当前页是网页时在当前页签内打开，否则新建网页页签；空白工作台的「打开网页」、页面条的「添加页面 → 新建网页」与地址栏「＋」也可新建页签。地址栏右侧的「▾」会列出最近打开的 20 个网址，输入时也会按历史联想，选一条即可直接打开。
2. 像普通浏览器一样点击、滚动、前进后退；每个网页页签有独立 WebView2 控制器并共享登录态，支持 `window.open` 新页签、下载、权限弹窗与证书提示。
3. 选择任意标注工具（智能选块 / 点批注 / 框批注 / 画笔 / 马赛克 / 裁剪 / 大爆炸）：当前视口立即冻结为快照，可直接圈点、拆块或添加文字批注。
4. 工具栏「显示网页」用于回到实时页面继续浏览并保留批注；「隐藏网页」用于重新冻结当前视口回到标注画布。尚未冻结的网页页签不参与导出。
5. 右侧批注栏的「清除」可一键清除当前页面全部批注（有确认，可 Ctrl+Z 撤销；在实时页清除后自动回到实时浏览）。

### CLI / AI Agent

`annotate` 的第一个参数为 `http://` 或 `https://` 时自动进入 URL 模式：

```bash
edithere-cli annotate "http://127.0.0.1:5173/dashboard" \
  --output ".edithere/web-round1.json" \
  --timeout 3600
```

用户在网页页签中冻结、批注并点击「完成并返回 AI」后，CLI 返回反馈 JSON 与快照截图，后续流程与图片标注一致。

### 反馈 JSON 示例

导出时完整 DOM 清单会被精简，只保留每个批注对应的定位信息：

```json
{
  "id": "o1",
  "kind": "region",
  "source": { "x1": 210, "y1": 190, "x2": 520, "y2": 250 },
  "annotations": [{ "number": 1, "text": "这个按钮改成主色" }],
  "web": {
    "url": "http://127.0.0.1:5173/dashboard",
    "selector": "button[data-testid=\"start-repair\"]",
    "tag": "button",
    "text": "开始检修",
    "rect": { "x": 145, "y": 198, "width": 96, "height": 32 },
    "depth": 7,
    "component": "RepairCard",
    "file": "src/components/RepairCard.vue"
  }
}
```

定位规则：取批注区域中心（点批注取坐标），按截图与视口比例换算为 CSS 坐标，再取包含该点的最小 DOM 元素；无法匹配时不输出 `web`。

## 适用场景

- **本地前端开发**（Vite / Next.js / Vue / React 等 dev server）：在页面里直接指出哪里要改，JSON 中的 `selector` / `component` / `file` 帮助 AI 快速定位源码。
- **线上页面、后台系统与设计走查**：对真实渲染结果做像素级标注，而不是盯着静态截图猜布局。

## 已知边界

- Web 模式目前为 **Windows-only**，依赖 WebView2 Runtime；macOS / Linux 仍使用原有的图像标注模式。
- 快照是**当前视口**而非整页；长页面请滚动后重新冻结（批注会自动跟随位移）。
- 跨域 iframe 只能截取像素，拿不到内部 DOM，请使用框批注。
- Vue 的 `component` / `file` 信息只在开发构建中可获取；生产构建通常只有 `selector` 与文本。
- 实时浏览时键盘焦点位于网页内，EditHere 快捷键需先点击工具栏或地址栏。

更多实现细节、接口与快照结构见 [docs/WEB-BROWSER-MODE.md](docs/WEB-BROWSER-MODE.md)。

## 构建与测试（Windows）

Web 模式复用现有 Qt / WebView2 桌面壳，构建前先构建前端：

```bash
cd frontend
npm ci
npm run build

cd ..
cmake --build build --parallel
ctest --test-dir build -R "core|ui|settings|startup-flow|scroll-controller|agent-cli|web-target|packaging" --output-on-failure
```

打包免安装版：

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package-windows.ps1 `
  -QtRoot <Qt 6.8.3 mingw_64 目录> -CompilerBin <MinGW 13.1 bin 目录>
```

完整环境要求、Qt 模块与测试说明见 [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)。

## 上游、依赖与致敬

- **上游项目**：[EditHere](https://github.com/Inginnng/EditHere)（原作者：**印迹 / Inginnng**）。本仓库基于 EditHere **v0.14.20** 二次开发，除此之外的桌面截图、批注、OCR、组图、视频与 Agent 能力均来自原项目——完整介绍、文档与下载请直接前往原作者仓库：
  - GitHub：<https://github.com/Inginnng/EditHere>
  - Gitee 镜像：<https://gitee.com/InnGing/EditHere>
  - AtomGit 镜像：<https://atomgit.com/Inginnng/EditHere>
  - 原项目最新免安装包：<https://github.com/Inginnng/EditHere/releases/latest/download/EditHere-win-x64.zip>
- **主要技术依赖**：Qt 6.8.3、Microsoft Edge WebView2 SDK 与 Runtime、React 19、Vite、Radix UI、TypeScript、Tesseract OCR、QtKeychain、FFmpeg 等；完整列表与许可见 [ATTRIBUTION.md](ATTRIBUTION.md)、[packaging/THIRD-PARTY-NOTICES.md](packaging/THIRD-PARTY-NOTICES.md) 与 [web/MCP-THIRD-PARTY-NOTICES.md](web/MCP-THIRD-PARTY-NOTICES.md)。
- **致敬原作者**：感谢 **印迹（Inginnng）** 做出并分享 EditHere。本项目只是在其基础上围绕网页批注做的局部二次开发，为非官方衍生版本，与原作者无隶属关系；如果它对你有所帮助，请优先去原项目 <https://github.com/Inginnng/EditHere> 点一个 Star。

## 许可与商标

- 本项目沿用原项目许可 [PolyForm Noncommercial License 1.0.0](LICENSE)（SPDX: `PolyForm-Noncommercial-1.0.0`），**仅限非商业用途**；商业用途需向原作者取得书面授权（<inginnng@163.com>）。详见 [LICENSING.md](LICENSING.md) 与 [COMMERCIAL-LICENSE.md](COMMERCIAL-LICENSE.md)；原项目的 `LICENSE`、`NOTICE` 与 `Required Notice` 已完整保留。
- EditHere 的名称、Logo 与品牌元素不在代码许可授权范围内（见 [TRADEMARK-POLICY.md](TRADEMARK-POLICY.md)）。本仓库使用独立名称 **Web Annotate Studio**，为非官方衍生版本，不代表原作者或官方立场。
