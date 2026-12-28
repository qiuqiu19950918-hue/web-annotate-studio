#pragma once

#include "model.h"

#include <QUrl>
#include <QWidget>

#include <memory>

namespace h2d {

class BrowserWebView;

// One live web page inside the main EditHere window. The page strip owns the
// tabs; this widget only hosts the WebView2 surface and the freeze snapshot.
class WebBrowserPage final : public QWidget {
    Q_OBJECT
  public:
    explicit WebBrowserPage(QWidget *parent = nullptr);
    ~WebBrowserPage() override;

    BrowserWebView *view() const;

    void openUrl(const QUrl &url);
    void openUrl(const QString &url);
    void goBack();
    void goForward();
    void reload();
    void stop();
    void zoomIn();
    void zoomOut();
    void resetZoom();

    bool canGoBack() const;
    bool canGoForward() const;
    bool isLoading() const;
    QUrl currentUrl() const;
    QString currentTitle() const;
    double zoomFactor() const;

    void takeSnapshot();

  signals:
    void stateChanged();
    void failed(const QString &reason);
    void snapshotReady(const Document &document);
    void snapshotStarted();
    void snapshotFinished(bool ok);
    void newWindowRequested(const QUrl &url, bool userInitiated);

  private:
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace h2d
