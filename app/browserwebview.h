#pragma once

#include <QJsonValue>
#include <QUrl>
#include <QWidget>

#include <functional>
#include <memory>

namespace h2d {

// Standalone WebView2 surface used by the web-target browser. It is separate
// from WebView2Host so the existing B2 workbench keeps its current behavior.
class BrowserWebView final : public QWidget {
    Q_OBJECT
  public:
    explicit BrowserWebView(QWidget *parent = nullptr);
    ~BrowserWebView() override;

    static bool runtimeAvailable(QString *versionOut = nullptr);

    void initialize();
    void navigate(const QUrl &url);
    void goBack();
    void goForward();
    void reload();
    void stop();

    void setZoomFactor(double factor);
    double zoomFactor() const;

    bool canGoBack() const;
    bool canGoForward() const;
    QUrl url() const;
    QString title() const;
    bool isLoading() const;

    void executeScript(const QString &script,
                       std::function<void(const QJsonValue &)> callback = {});
    void capturePreview(std::function<void(const QImage &)> callback);

  signals:
    void ready();
    void failed(const QString &reason);
    void navigationChanged(const QUrl &url, const QString &title, bool canGoBack,
                           bool canGoForward, bool loading);
    void newWindowRequested(const QUrl &url, bool userInitiated);
    void downloadStarted(const QString &url, const QString &fileName);
    void zoomChanged(double factor);

  protected:
    void resizeEvent(QResizeEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    void moveEvent(QMoveEvent *event) override;

  private:
    // Keeps the WebView2 controller sized to this widget's native client rect.
    void syncBounds();
    class Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace h2d
