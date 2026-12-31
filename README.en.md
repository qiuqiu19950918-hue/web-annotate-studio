# Web Annotate Studio

> **Derivative Work Notice**: **Web Annotate Studio** is an **unofficial secondary-development derivative** of **[EditHere](https://github.com/Inginnng/EditHere)** (v0.14.20) by **Inginnng (印迹)**.
> For EditHere's full feature set, downloads and documentation, please visit the original repository: **<https://github.com/Inginnng/EditHere>**.
> This repository is not affiliated with or endorsed by the original author. Our sincere gratitude and respect go to **Inginnng (印迹)**. See [ATTRIBUTION.md](ATTRIBUTION.md) for full attribution, dependencies and licence details.

[简体中文](README.md) | English

**Web Annotate Studio** adds a complete **built-in browser + web annotation mode** to EditHere's desktop annotation workbench: open local or remote pages directly in the app, freeze the current viewport, annotate with the existing tools, and export feedback JSON whose annotated objects carry DOM location data (selector / component / source file) so an AI can jump straight to the front-end code.

## Download

[![Download Windows portable ZIP](https://img.shields.io/badge/%E2%AC%87-Download%20Windows%20portable%20ZIP-2f75f0?style=for-the-badge&logo=github&logoColor=white)](https://github.com/qiuqiu19950918-hue/web-annotate-studio/releases/latest/download/WebAnnotateStudio-win-x64.zip)

- Latest release: **v0.14.20** (Windows x64 portable build; extract and run `EditHere.exe`; requires the WebView2 Runtime, Windows 10 1809+)
- Checksums: [SHA256SUMS.txt](https://github.com/qiuqiu19950918-hue/web-annotate-studio/releases/latest/download/SHA256SUMS.txt) · All releases and notes: [Releases](https://github.com/qiuqiu19950918-hue/web-annotate-studio/releases/latest)

## What was optimized

| Improvement | Details |
| --- | --- |
| **Annotate pages directly** | Type a URL in the top address bar to open a web tab. The live page is overlaid on the canvas region while the React workbench, annotation panel and bottom toolbar stay usable — no more screenshot → import → annotate loop. |
| **DOM location in feedback** | Freezing the viewport captures the page's element inventory. Each exported annotated object carries the smallest containing element's `web` data (`selector`, `tag`, `text`, `rect`, plus `component` and `file` in Vue development builds), so an AI can locate the source code directly. |
| **One-click live / frozen toggle** | Picking any annotation tool freezes the current viewport automatically; the **Hide page / Show page** toggle next to Select & Move switches between the live page and the frozen snapshot while keeping existing annotations. |
| **Annotations follow scrolling** | Re-freezing after scrolling shifts existing annotations by the scroll delta. Annotations scrolled out of the viewport are hidden from the canvas and excluded from exported feedback JSON (still kept in the local project), avoiding misaligned notes or noisy exports. |
| **Smoother canvas and annotation UX** | Added Clear annotations (with confirmation and Ctrl+Z undo); Explode candidates now use faint dashed boxes, a solid hover box and a 2px solid selected box; the annotation panel footer stays on one compact row; web tab thumbnails show a web badge and live indicator. |
| **Cleaner secondary-development build** | Removed the workbench's AI analysis entry and the in-app update check / download / install logic: no startup update prompt and no calls to the original GitHub / Gitee / AtomGit release endpoints. |

## Using the web mode

### Manual

1. Type an address in the top address bar and press Enter (for example `http://127.0.0.1:5173/`). It opens in the current web tab when one is active, otherwise in a new web tab; the empty-workbench Open web page button, the tab strip's Add page → New web page and the address bar's `+` also create tabs. The `▾` button beside the address bar lists the 20 most recent addresses, and typing filters that history inline.
2. Browse as usual — click, scroll, go back and forward. Each web tab has its own WebView2 controller and shares the login profile; `window.open`, downloads, permission prompts and certificate prompts are supported.
3. Pick any annotation tool (Smart select / Point / Box / Brush / Mosaic / Crop / Explode): the current viewport is immediately frozen into a snapshot for annotation, element splitting and text notes.
4. **Show page** returns to the live tab and keeps annotations; **Hide page** freezes the current viewport back onto the annotation canvas. Unfrozen web tabs are not included in exports.
5. **Clear** in the annotation panel removes every annotation on the current page after confirmation, and can be undone with Ctrl+Z; clearing while live also resumes the live page.

### CLI / AI agent

When the first argument of `annotate` is `http://` or `https://`, EditHere enters URL mode:

```bash
edithere-cli annotate "http://127.0.0.1:5173/dashboard" \
  --output ".edithere/web-round1.json" \
  --timeout 3600
```

After the user freezes, annotates and clicks Finish and return to AI, the CLI returns the feedback JSON and snapshot image; the rest of the flow matches image annotation.

### Example feedback JSON

The full element inventory is trimmed on export; each annotated object keeps its own location data:

```json
{
  "id": "o1",
  "kind": "region",
  "source": { "x1": 210, "y1": 190, "x2": 520, "y2": 250 },
  "annotations": [{ "number": 1, "text": "Make this button use the primary color" }],
  "web": {
    "url": "http://127.0.0.1:5173/dashboard",
    "selector": "button[data-testid=\"start-repair\"]",
    "tag": "button",
    "text": "Start repair",
    "rect": { "x": 145, "y": 198, "width": 96, "height": 32 },
    "depth": 7,
    "component": "RepairCard",
    "file": "src/components/RepairCard.vue"
  }
}
```

Targeting rule: take the annotation centre (or point), scale it to CSS pixels with the screenshot/viewport ratio, then pick the smallest DOM element containing that point. No `web` field is emitted when nothing matches.

## Use cases

- **Local front-end development** (Vite / Next.js / Vue / React dev servers): point at what should change right on the page; `selector` / `component` / `file` in the JSON help your AI find the source quickly.
- **Live sites, admin systems and design reviews**: annotate the real rendered page at pixel level instead of guessing from a static screenshot.

## Known limits

- The web mode is currently **Windows-only** and requires the WebView2 Runtime; macOS and Linux keep the original image-annotation mode.
- A snapshot is the **current viewport**, not the full page; scroll and freeze again for long pages (annotations follow the scroll delta).
- Cross-origin iframes only provide pixels, not inner DOM; use box annotations there.
- Vue `component` / `file` data is only available in development builds; production builds usually expose `selector` and text only.
- While the page is live, keyboard focus stays inside it; click the toolbar or address bar first for EditHere shortcuts.

See [docs/WEB-BROWSER-MODE.md](docs/WEB-BROWSER-MODE.md) for implementation details, RPCs and snapshot structure (Chinese).

## Build and test (Windows)

The web mode reuses the existing Qt / WebView2 desktop shell. Build the front end first:

```bash
cd frontend
npm ci
npm run build

cd ..
cmake --build build --parallel
ctest --test-dir build -R "core|ui|settings|startup-flow|scroll-controller|agent-cli|web-target|packaging" --output-on-failure
```

Package the portable build:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package-windows.ps1 `
  -QtRoot <Qt 6.8.3 mingw_64 directory> -CompilerBin <MinGW 13.1 bin directory>
```

See [docs/DEVELOPMENT.en.md](docs/DEVELOPMENT.en.md) for full toolchain requirements, Qt modules and test notes.

## Upstream, dependencies and tribute

- **Upstream project**: [EditHere](https://github.com/Inginnng/EditHere) by **Inginnng (印迹)**. This repository is a secondary development based on EditHere **v0.14.20**; everything else — desktop capture, annotation, OCR, image sets, video and agent features such as **Explode**, **scrolling capture** and **Finish and return to AI** — comes from the upstream project. For the full description, docs and downloads, visit the original repository:
  - GitHub: <https://github.com/Inginnng/EditHere>
  - Gitee mirror: <https://gitee.com/InnGing/EditHere>
  - AtomGit mirror: <https://atomgit.com/Inginnng/EditHere>
  - Latest upstream portable ZIP: <https://github.com/Inginnng/EditHere/releases/latest/download/EditHere-win-x64.zip>
- **Key technical dependencies**: Qt 6.8.3, Microsoft Edge WebView2 SDK and Runtime, React 19, Vite, Radix UI, TypeScript, Tesseract OCR, QtKeychain, FFmpeg and others. See [ATTRIBUTION.md](ATTRIBUTION.md), [packaging/THIRD-PARTY-NOTICES.md](packaging/THIRD-PARTY-NOTICES.md) and [web/MCP-THIRD-PARTY-NOTICES.md](web/MCP-THIRD-PARTY-NOTICES.md) for the full list and licences.
- **Tribute**: thank you to **Inginnng (印迹)** for creating and sharing EditHere. This repository is only a small secondary-development fork focused on web annotation; it is unofficial and not affiliated with the original author. If the project helps you, please give the original project a star at <https://github.com/Inginnng/EditHere> first.
- **Upstream reference docs (English)**: [AI integration](docs/AGENT-CLI.en.md) · [AI instructions](docs/AI-INSTRUCTIONS.en.md) · [AI setup](docs/AI-SETUP.en.md) · [Linux guide](docs/LINUX.en.md) · [Development](docs/DEVELOPMENT.en.md) · [Distribution](docs/DISTRIBUTION.en.md)

## License and trademark

- This project keeps the original [PolyForm Noncommercial License 1.0.0](LICENSE) (SPDX: `PolyForm-Noncommercial-1.0.0`), **noncommercial use only**; commercial use requires a written licence from the original author (<inginnng@163.com>). See [LICENSING.md](LICENSING.md) and [COMMERCIAL-LICENSE.md](COMMERCIAL-LICENSE.md); the original `LICENSE`, `NOTICE` and `Required Notice` are retained in full.
- The EditHere name, logo and brand marks are not licensed with the code (see [TRADEMARK-POLICY.md](TRADEMARK-POLICY.md)). This repository uses its own name, **Web Annotate Studio**, and is an unofficial derivative that does not represent the original author or the official project.
