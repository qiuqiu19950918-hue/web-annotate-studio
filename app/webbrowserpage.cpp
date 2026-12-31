#include "webbrowserpage.h"

#include "browserwebview.h"
#include "diagnostics.h"

#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include <cmath>

namespace h2d {

namespace {

QUrl parseAddress(const QString &text) {
    QString value = text.trimmed();
    if (value.isEmpty()) return {};
    if (!value.contains("://")) {
        const bool local = value.startsWith("localhost", Qt::CaseInsensitive) ||
                           value.startsWith("127.") || value.startsWith("0.0.0.0") ||
                           value.startsWith("[::1]") || value.contains(':');
        value = (local ? QStringLiteral("http://") : QStringLiteral("https://")) + value;
    }
    return QUrl::fromUserInput(value);
}

QString manifestScript() {
    return QString::fromUtf8(R"JS(
(() => {
  const viewport = {
    width: window.innerWidth,
    height: window.innerHeight,
    dpr: window.devicePixelRatio || 1
  };
  const elements = [];
  const cssEscape = (value) => {
    if (window.CSS && CSS.escape) return CSS.escape(value);
    return String(value).replace(/[^a-zA-Z0-9_-]/g, '\\$&');
  };
  const textOf = (el) => {
    let text = (el.innerText || el.textContent || '').replace(/\s+/g, ' ').trim();
    return text.slice(0, 160);
  };
  const selectorOf = (el) => {
    if (el.id) return '#' + cssEscape(el.id);
    for (const name of ['data-testid', 'data-test', 'data-cy', 'name', 'aria-label']) {
      const value = el.getAttribute(name);
      if (value) return el.tagName.toLowerCase() + '[' + name + '="' + value.replace(/"/g, '\\"') + '"]';
    }
    const parts = [];
    let node = el;
    while (node && node.nodeType === 1 && parts.length < 4) {
      let part = node.tagName.toLowerCase();
      const classes = Array.from(node.classList).slice(0, 2).map((c) => '.' + cssEscape(c)).join('');
      part += classes;
      const parent = node.parentElement;
      if (parent) {
        const siblings = Array.from(parent.children).filter((item) => item.tagName === node.tagName);
        if (siblings.length > 1) part += ':nth-of-type(' + (siblings.indexOf(node) + 1) + ')';
      }
      parts.unshift(part);
      node = parent;
    }
    return parts.join(' > ');
  };
  const depthOf = (el) => {
    let depth = 0;
    let node = el;
    while (node && node !== document.body) {
      depth += 1;
      node = node.parentElement;
    }
    return depth;
  };
  const all = document.body ? document.body.querySelectorAll('*') : [];
  for (const el of all) {
    if (elements.length >= 1200) break;
    const tag = el.tagName.toLowerCase();
    if (['script', 'style', 'noscript', 'meta', 'link', 'head', 'title', 'template'].includes(tag)) continue;
    const rect = el.getBoundingClientRect();
    if (rect.width < 3 || rect.height < 3) continue;
    if (rect.bottom <= 0 || rect.right <= 0 || rect.top >= viewport.height || rect.left >= viewport.width) continue;
    const style = getComputedStyle(el);
    if (style.visibility === 'hidden' || style.display === 'none' || Number(style.opacity) < 0.01) continue;
    let component = null;
    let file = null;
    try {
      const instance = el.__vueParentComponent;
      if (instance && instance.type) {
        component = instance.type.__name || instance.type.name || null;
        file = instance.type.__file || null;
      }
    } catch (error) {}
    elements.push({
      id: 'w' + elements.length,
      tag,
      rect: { x: rect.left, y: rect.top, width: rect.width, height: rect.height },
      text: textOf(el),
      selector: selectorOf(el),
      depth: depthOf(el),
      role: el.getAttribute('role') || null,
      fixed: style.position === 'fixed',
      component,
      file
    });
  }
  return {
    url: location.href,
    title: document.title,
    viewport,
    scroll: { x: window.scrollX, y: window.scrollY },
    elements
  };
})()
)JS");
}

} // namespace

class WebBrowserPage::Impl {
  public:
    WebBrowserPage *q = nullptr;
    BrowserWebView *view = nullptr;

    // Callers keep `view` alive until this returns.
    void buildSnapshot(const QImage &image, const QJsonObject &manifest) {
        QString title = manifest.value("title").toString().trimmed();
        if (title.isEmpty()) title = view->title().trimmed();
        QUrl url = QUrl(manifest.value("url").toString());
        if (!url.isValid() || url.isEmpty()) url = view->url();
        if (title.isEmpty()) title = !url.host().isEmpty() ? url.host() : QStringLiteral("网页快照");

        const QJsonObject viewport = manifest.value("viewport").toObject();
        double cssWidth = viewport.value("width").toDouble();
        if (cssWidth <= 0) cssWidth = image.width();
        const double scale = image.width() > 0 ? image.width() / cssWidth : 1.0;

        Document doc;
        doc.title = title;
        doc.source = "web";
        // Every document names its original image; validation, saving and the
        // feedback bundle all require a plain PNG basename here.
        doc.imageFile = "web-" + doc.id.left(8) + ".png";
        doc.image = image;
        doc.png = encodePng(image);
        doc.capture = QJsonObject{
            {"source", "web"},
            {"capturedAt", timestamp()},
            {"windowTitle", title.left(1000)},
            {"appName", QStringLiteral("EditHere Browser")},
            {"url", url.toString()},
            {"viewport", viewport},
            {"scroll", manifest.value("scroll").toObject()},
            {"web", QJsonObject{{"elements", manifest.value("elements").toArray()}}},
        };

        QSet<QRect> seen;
        const QRect imageBounds(QPoint(0, 0), image.size());
        for (const auto &value : manifest.value("elements").toArray()) {
            const QJsonObject element = value.toObject();
            const QJsonObject rect = element.value("rect").toObject();
            const int x1 = qRound(rect.value("x").toDouble() * scale);
            const int y1 = qRound(rect.value("y").toDouble() * scale);
            const int x2 = qRound((rect.value("x").toDouble() + rect.value("width").toDouble()) * scale);
            const int y2 = qRound((rect.value("y").toDouble() + rect.value("height").toDouble()) * scale);
            const QRect bounds = QRect(QPoint(x1, y1), QPoint(x2, y2)).intersected(imageBounds);
            if (bounds.width() < 14 || bounds.height() < 14) continue;
            if (seen.contains(bounds)) continue;
            seen.insert(bounds);
            doc.candidates.append({bounds, manualTarget()});
        }

        diagnostics::write(diagnostics::Level::Info, "web.snapshot",
                           "Web viewport snapshot captured",
                           {{"url", url.toString()},
                            {"elements", int(doc.candidates.size())},
                            {"width", image.width()},
                            {"height", image.height()},
                            {"viewportWidth", viewport.value("width").toDouble()},
                            {"viewportHeight", viewport.value("height").toDouble()},
                            {"dpr", viewport.value("dpr").toDouble()}});
        emit q->snapshotReady(doc);
        emit q->snapshotFinished(true);
    }
};

WebBrowserPage::WebBrowserPage(QWidget *parent)
    : QWidget(parent), impl_(std::make_unique<Impl>()) {
    impl_->q = this;
    impl_->view = new BrowserWebView(this);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(impl_->view);

    connect(impl_->view, &BrowserWebView::navigationChanged, this,
            [this](const QUrl &, const QString &, bool, bool, bool) { emit stateChanged(); });
    connect(impl_->view, &BrowserWebView::ready, this, [this] { emit stateChanged(); });
    connect(impl_->view, &BrowserWebView::newWindowRequested, this,
            [this](const QUrl &url, bool userInitiated) {
                emit newWindowRequested(url, userInitiated);
            });
    connect(impl_->view, &BrowserWebView::downloadStarted, this,
            [this](const QString &, const QString &fileName) {
                diagnostics::write(diagnostics::Level::Info, "web.download",
                                   "Download started", {{"file", fileName}});
                emit stateChanged();
            });
    connect(impl_->view, &BrowserWebView::failed, this, [this](const QString &reason) {
        diagnostics::write(diagnostics::Level::Warning, "web.load_failed", reason);
        emit failed(reason);
        emit stateChanged();
    });
    connect(impl_->view, &BrowserWebView::zoomChanged, this, [this](double) { emit stateChanged(); });
}

WebBrowserPage::~WebBrowserPage() = default;

BrowserWebView *WebBrowserPage::view() const {
    return impl_->view;
}

void WebBrowserPage::openUrl(const QUrl &url) {
    if (url.isValid()) impl_->view->navigate(url);
    emit stateChanged();
}

void WebBrowserPage::openUrl(const QString &url) {
    openUrl(parseAddress(url));
}

void WebBrowserPage::goBack() {
    impl_->view->goBack();
}

void WebBrowserPage::goForward() {
    impl_->view->goForward();
}

void WebBrowserPage::reload() {
    impl_->view->reload();
}

void WebBrowserPage::stop() {
    impl_->view->stop();
}

void WebBrowserPage::zoomIn() {
    impl_->view->setZoomFactor(impl_->view->zoomFactor() + 0.1);
}

void WebBrowserPage::zoomOut() {
    impl_->view->setZoomFactor(impl_->view->zoomFactor() - 0.1);
}

void WebBrowserPage::resetZoom() {
    impl_->view->setZoomFactor(1.0);
}

void WebBrowserPage::setZoomFactor(double factor) {
    impl_->view->setZoomFactor(factor);
}

void WebBrowserPage::fitToWidth(const std::function<void(double)> &callback) {
    QPointer<WebBrowserPage> self(this);
    QPointer<BrowserWebView> view = impl_->view;
    auto done = std::make_shared<std::function<void()>>([self, view, callback] {
        if (!self) return;
        emit self->stateChanged();
        if (callback) callback(view ? view->zoomFactor() : 1.0);
    });
    auto attempt = std::make_shared<std::function<void(int)>>();
    *attempt = [self, view, done, attempt](int remaining) {
        if (!self || !view) {
            (*done)();
            return;
        }
        view->executeScript(QStringLiteral(
            "(function(){var d=document.documentElement,b=document.body;"
            "return {clientWidth:d?d.clientWidth:0,"
            "scrollWidth:Math.max(d?d.scrollWidth:0,b?b.scrollWidth:0)};})()"),
            [self, view, done, attempt, remaining](const QJsonValue &value) {
                if (!self || !view) {
                    (*done)();
                    return;
                }
                const QJsonObject metrics = value.toObject();
                const double clientWidth = metrics.value("clientWidth").toDouble();
                const double scrollWidth = metrics.value("scrollWidth").toDouble();
                const double current = view->zoomFactor();
                double next = current;
                if (clientWidth > 0 && scrollWidth > clientWidth + 1)
                    next = current * clientWidth / scrollWidth;
                else if (current > 1.001)
                    next = 1.0;
                else {
                    (*done)();
                    return;
                }
                next = qBound(0.25, next, 5.0);
                view->setZoomFactor(next);
                if (qAbs(next - current) < 0.005 || remaining <= 1) {
                    (*done)();
                    return;
                }
                // The page can reflow at the new zoom; measure again before
                // deciding whether the width fits.
                QTimer::singleShot(150, self, [attempt, remaining]() { (*attempt)(remaining - 1); });
            });
    };
    (*attempt)(4);
}

bool WebBrowserPage::canGoBack() const {
    return impl_->view->canGoBack();
}

bool WebBrowserPage::canGoForward() const {
    return impl_->view->canGoForward();
}

bool WebBrowserPage::isLoading() const {
    return impl_->view->isLoading();
}

QUrl WebBrowserPage::currentUrl() const {
    return impl_->view->url();
}

QString WebBrowserPage::currentTitle() const {
    return impl_->view->title();
}

double WebBrowserPage::zoomFactor() const {
    return impl_->view->zoomFactor();
}

void WebBrowserPage::takeSnapshot() {
    emit snapshotStarted();
    // The page can be closed while WebView2 is still capturing; never touch it after that.
    QPointer<WebBrowserPage> self(this);
    QPointer<BrowserWebView> view = impl_->view;
    view->capturePreview([self, view](const QImage &image) {
        if (!self) return;
        if (!view || image.isNull()) {
            emit self->snapshotFinished(false);
            return;
        }
        view->executeScript(manifestScript(), [self, view, image](const QJsonValue &value) {
            if (!self || !view) return;
            const QJsonObject manifest = value.toObject();
            if (manifest.isEmpty()) {
                diagnostics::write(diagnostics::Level::Warning, "web.snapshot_manifest", "DOM manifest is empty");
                emit self->snapshotFinished(false);
                return;
            }
            self->impl_->buildSnapshot(image, manifest);
        });
    });
}

} // namespace h2d
