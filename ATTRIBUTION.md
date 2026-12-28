# 来源、依赖与致敬 / Attribution, Dependencies & Tribute

## 衍生作品声明 / Derivative Work Notice

**Web Annotate Studio**（本仓库）是基于 **EditHere** 的二次开发衍生版本：

- **原项目**：EditHere — <https://github.com/Inginnng/EditHere>
- **原作者**：印迹（Inginnng）
- **本仓库基于的版本**：EditHere **v0.14.20**（上游 `codex/native` 分支的源码快照）
- **许可**：[PolyForm Noncommercial License 1.0.0](LICENSE)，原项目的 `LICENSE`、`NOTICE`、`LICENSING.md`、`COMMERCIAL-LICENSE.md` 与 `Required Notice` 均原样保留
- **关系说明**：本仓库是第三方**非官方**衍生项目，与原项目及原作者**没有隶属、合作或背书关系**。本仓库使用新的仓库名 `web-annotate-studio` 以区分于原项目；程序内部原有的 EditHere 名称、界面文案与品牌资源来自上游，尚未整体更名，在此仅用于说明来源与依赖关系。

### 本衍生版本的主要改动

- 新增内置网页浏览与网页批注模式（WebView2 叠加画布、网页快照、DOM 元素定位、滚动后重新冻结的批注位移跟随等）
- 调整界面与交互（「隐藏/显示网页」开关、移除「AI 解析」按钮与相关入口等）
- 移除程序内更新检查、下载与安装逻辑，不再连接原版的发行地址
- 相应的文档、测试与打包脚本调整

## 依赖的开源项目 / Dependencies

本项目的绝大部分基础架构与代码来自上游 **EditHere**，并依赖以下开源项目与组件：

| 项目 | 用途 | 许可 / 说明 |
| --- | --- | --- |
| [EditHere](https://github.com/Inginnng/EditHere)（Inginnng） | 上游核心架构、桌面应用、Web / Agent / CLI、文档与资产 | PolyForm Noncommercial 1.0.0；详见 [LICENSE](LICENSE) 与 [NOTICE](NOTICE) |
| [Qt 6.8.3](https://www.qt.io/)（Widgets / Svg / Network / Concurrent / Multimedia） | 桌面界面、音视频与网络能力 | 见 [packaging/THIRD-PARTY-NOTICES.md](packaging/THIRD-PARTY-NOTICES.md) |
| [Microsoft Edge WebView2](https://learn.microsoft.com/microsoft-edge/webview2/)（SDK 与 Runtime） | 内嵌浏览器与 React 桌面壳 | Microsoft 软件许可条款 |
| [React 19](https://react.dev/)、[Vite](https://vite.dev/)、[Radix UI](https://www.radix-ui.com/)、TypeScript | 前端界面与构建 | 各项目各自的开源许可（MIT 等） |
| Tesseract OCR、QtKeychain、FFmpeg 等 | 文字识别、凭据存储、多媒体支持 | 见 [packaging/THIRD-PARTY-NOTICES.md](packaging/THIRD-PARTY-NOTICES.md) 与 [web/MCP-THIRD-PARTY-NOTICES.md](web/MCP-THIRD-PARTY-NOTICES.md) |
| Node.js 及生态工具 | 前端构建、CLI 与测试 | 各依赖包各自的许可 |
| MinGW-w64 等 | Windows 构建工具链 | 见第三方声明 |

完整第三方声明见 [packaging/THIRD-PARTY-NOTICES.md](packaging/THIRD-PARTY-NOTICES.md)、[web/MCP-THIRD-PARTY-NOTICES.md](web/MCP-THIRD-PARTY-NOTICES.md) 及仓库中各依赖目录的许可文件。

## 致原作者 / Tribute to the Original Author

特别致敬 **EditHere 的原作者印迹（Inginnng）**。

EditHere 以「把修改意见直接标在画面上」为核心，做出了完整、克制而优雅的视觉反馈工具：从桌面截图与批注、项目组图、多语言、自动化 CLI、Web/Agent 形态，到测试、文档与发行流程，都体现了作者对细节与工程质量的高标准。本仓库只是站在作者搭建的基础上，围绕内置网页批注做局部二次开发；没有 EditHere，就没有这个项目。

感谢原作者愿意以源码可用许可分享这份作品，也感谢所有为 EditHere 贡献代码、反馈与社区支持的人。

- 原作者 GitHub：<https://github.com/Inginnng>
- 原项目地址：<https://github.com/Inginnng/EditHere>
- 原项目 Gitee 镜像：<https://gitee.com/InnGing/EditHere>
- 原项目 AtomGit 镜像：<https://atomgit.com/Inginnng/EditHere>

如果你喜欢这个项目的想法，请优先去原项目点一个 Star。

## 许可与商标提示 / License & Trademark

- 本项目按原许可 [PolyForm Noncommercial License 1.0.0](LICENSE) 提供，仅限非商业用途；商业用途需向原作者取得书面授权（<inginnng@163.com>）。详见 [LICENSING.md](LICENSING.md) 与 [COMMERCIAL-LICENSE.md](COMMERCIAL-LICENSE.md)。
- EditHere 的名称、Logo 与品牌元素不在代码许可授权范围内；衍生版本的对外发布遵循 [TRADEMARK-POLICY.md](TRADEMARK-POLICY.md)，本仓库已改用新的项目/仓库名称并明确标注为非官方衍生版本，不代表原作者或官方立场。
