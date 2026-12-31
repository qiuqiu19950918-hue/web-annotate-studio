# 内置浏览器与 URL 标注（0.14.20 Web 模式）

本分支在 B2 主窗口里加入了一个内置浏览器。标注工作台始终是同一个 React 界面：顶部常驻一条
URL 栏，右侧批注栏和底部工具栏一直在屏，网页只占中间的画布区域。

## 布局

- **顶部 URL 栏（原生）**：后退 / 前进 / 刷新 / 停止、地址输入、最近网址（▾，最多 20 条，输入时联想）、
  新标签页、缩放。冻结由选择标注工具触发；实时网页与冻结快照的切换由底部工具栏的「隐藏网页 / 显示网页」开关完成。
- **画布**：网页标签页处于「实时浏览」时，该标签页的 WebView2 表面按 React 上报的画布矩形
  叠放在画布之上（`B2Window::updateWebOverlay`），位于顶部 HUD 之下、底部工具栏之上。
- **底部页面条**：网页标签页就是 `pages_` 里的一页，和截图页混排，可拖动排序、收藏、重命名、
  删除。实时状态的标签页带一个绿点。
- **右侧批注栏**：浏览时同样显示当前标签页已有的批注，布局与截图标注完全一致。

## 使用

### 手动

1. 双击 `EditHere.exe`：打开主界面（空白工作台或上次的页面），不再直接进入截图。
2. 在顶部 URL 栏输入地址回车。当前页是网页时在当前标签页打开，否则新建一个网页标签页。
   空白工作台的「打开网页」、页面条「添加页面 → 新建网页」、URL 栏的「＋」都会新建标签页。
3. 在画布里正常浏览：点击、滚动、输入、前进后退都在标签页内，登录态保留。
4. 选择底部工具栏的任意标注工具（智能选择 / 点 / 框 / 画笔 / 马赛克 / 裁剪 / 大爆炸）：
   当前视口被冻结成快照，网页表面让位给标注画布，选中的工具立即可用。
5. 工具栏「选择与移动」旁的开关在实时浏览时显示「隐藏网页」，冻结后显示「显示网页」：
   点击「显示网页」回到该标签页的实时页面，已有批注保留；点击「隐藏网页」可随时重新冻结当前视口。
6. 再次选择标注工具会重新冻结；新快照替换本标签页的旧快照（不会新增标签页）。滚动后重新冻结时，
   已有批注按新旧滚动位移整体平移；滚出视口的批注不再绘制在画布上并标注「不在当前视口」，导出反馈时
   会被剔除（项目文件仍保留）。
7. 右侧批注栏「清除」可删除当前页面全部批注（带确认，可 Ctrl+Z 撤销；实时页清除后自动回到实时浏览）。

选择「选择与移动」或「拖动画布」不会触发冻结，这样可以只在批注栏里改文字。

### AI / CLI

`annotate` 的第一个参数如果是 `http://` 或 `https://`，自动进入 URL 模式：

```bash
edithere-cli annotate "http://127.0.0.1:3000/user/login" \
  --output "D:/project/.edithere/web-round1.json" \
  --timeout 3600
```

- 工作台被替换为这一个网页标签页（有未保存修改时请求被拒绝，规则与图片一致）。
- 用户选择标注工具冻结、批注，点「完成并返回 AI」后，CLI 返回反馈 JSON 与截图。
- 图片、视频与项目文件仍然走原有的截图/文件模式，打开对应的图片标注界面。
- 输出路径、父目录、超时和取消规则与原有 `annotate` 一致。

## 前后端接口

React 通过 `desktopRpc` 调用，宿主在 `B2Window::handleWebMessage` 里处理：

| 方法 | 参数 | 作用 |
| --- | --- | --- |
| `web.open` | `url`, `newPage` | 新建网页标签页，或在当前网页标签页内导航 |
| `web.canvasRect` | `pageId`, `visible`, `x`, `y`, `width`, `height`, `dpr` | 画布在 React 视口里的位置（CSS 像素）；`visible:false` 时隐藏网页表面 |
| `web.freeze` | `pageId` | 冻结当前视口，快照写入该标签页并推送 `session.state` |
| `web.live` | `pageId` | 回到实时浏览 |

`session.state` 的网页页签多出 `isWeb`、`url`、`webLive`、`webLoading`。尚未冻结的页签没有
`imageUrl`，`width/height` 只是占位值，导出、保存项目和图片集判断都会跳过它
（`frozenPages()`）。冻结后它和普通截图页完全一样，导出时每个批注对象带 `web` 定位信息。

React 侧用 `ResizeObserver` 加 250ms 轮询和 `MutationObserver` 上报画布矩形：窗口缩放、
批注栏开合、HUD 高度变化、弹出对话框（Radix Portal 挂到 `body`）都会重新上报；对话框打开
期间网页表面暂时让位，关闭后恢复。

## 快照内容

一次冻结包含：

- **视口截图**：`CapturePreview` 的 PNG，尺寸是当前 WebView2 视口按设备像素比渲染的结果。
- **DOM 清单**：`capture.web.elements[]`，包含 `id/tag/rect/text/selector/depth/role/fixed`，
  Vue 开发构建下还会带 `component/file`。
- **页面信息**：`capture.url`、`capture.viewport`（CSS 宽高与 dpr）、`capture.scroll`。
- **候选块**：DOM 元素矩形按 `截图宽度 / viewport.width` 缩放到图像像素，交给现有大爆炸/选择逻辑。

导出反馈时，完整元素清单会被移除（只保留空 `elements` 数组占位），每个被标注对象改为携带自己的 `web`：

```json
{
  "id": "o1",
  "kind": "region",
  "source": { "x1": 210, "y1": 190, "x2": 520, "y2": 250 },
  "annotations": [{ "number": 1, "text": "这个按钮改成主色" }],
  "web": {
    "url": "http://127.0.0.1:3000/user/login",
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

映射规则：取批注区域中心（点批注取点坐标），按 `image.width / viewport.width` 换算到 CSS 坐标，
再在 DOM 清单中找包含该点的最小元素。找不到时不输出 `web`。

## 浏览器行为

已接入：

- 每个网页标签页一个独立的 WebView2 控制器（共享同一个浏览器 profile，登录态互通）
- 前进/后退、刷新/停止、缩放（25%–500%）
- `window.open` / `target=_blank` 新窗口 → 页面条里新增一个标签页
- 下载：保存到系统下载目录，同名自动加序号
- 权限请求：麦克风、摄像头、定位、通知、剪贴板等弹出允许/拒绝对话框
- 证书错误：可继续或取消
- 独立浏览器 profile：`%LOCALAPPDATA%/EditHere/EditHere/web-browser`

## 边界

- 快照是**视口**，不是整页；长页面滚动后再次选择工具即可重新冻结。
- 跨域 iframe 只能截到像素，拿不到内部 DOM；此时用框选/OCR 标注。
- Vue 组件与 `.vue` 文件信息只在开发构建中可获得；生产构建通常只有 selector 与文本。
- JSP、纯 HTML 等没有组件概念，只有 DOM 选择器与文本。
- 实时浏览时键盘焦点在网页里，EditHere 的快捷键要在点击工具栏或 URL 栏后才生效。
- Windows-only：依赖 WebView2 Runtime；macOS/Linux 仍使用原有图像模式。
- 从项目文件重新打开的网页快照仍是网页页签，点「返回实时浏览」会按 `capture.url` 重新打开。

## 启动行为

- 手动双击：打开主界面。「设置 → 启动后立即截图」现在默认关闭；旧版本把它当作默认值保存过，
  升级后第一次保存设置前一律按关闭处理。
- AI 唤起：URL 进入网页标注，图片/视频/项目进入对应的标注界面。

## 构建

工具链：Qt 6.8.3 MinGW 13.1、CMake 3.24+、Ninja、Microsoft.Web.WebView2 SDK。

```powershell
# 前端
cd frontend
npm ci
npm run build

# 配置（示例路径）
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=D:/Programe/EditHereToolchain/Qt/6.8.3/mingw_64 `
  -DCMAKE_C_COMPILER=D:/Programe/EditHereToolchain/Qt/Tools/mingw1310_64/bin/gcc.exe `
  -DCMAKE_CXX_COMPILER=D:/Programe/EditHereToolchain/Qt/Tools/mingw1310_64/bin/g++.exe `
  -DCMAKE_RC_COMPILER=D:/Programe/EditHereToolchain/Qt/Tools/mingw1310_64/bin/windres.exe `
  -DCMAKE_MAKE_PROGRAM=D:/Programe/EditHereToolchain/ninja/ninja.exe

cmake --build build --parallel
```

WebView2 SDK 头文件与 x64 Loader 已放在 `third_party/webview2/`；运行时 `WebView2Loader.dll`
必须与 `EditHere.exe` 同目录。运行前可用 `windeployqt` 部署 Qt 运行库。

## 测试

```bash
ctest --test-dir build -R web-target --output-on-failure
```

`web_target_tests` 会构造一个带 `capture.web` 的文档，验证批注中心能映射到正确的
selector/component/file，并检查反馈 JSON 通过 `feedback-minimal-v4` schema。
