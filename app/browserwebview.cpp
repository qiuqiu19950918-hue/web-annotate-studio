#include "browserwebview.h"

#include "diagnostics.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHideEvent>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QMoveEvent>
#include <QPointer>
#include <QResizeEvent>
#include <QShowEvent>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QVector>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>

#ifdef Q_OS_WIN

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <unknwn.h>

#include "WebView2.h"

namespace h2d {

namespace {

QString hresultText(HRESULT hr) {
    return QStringLiteral("0x%1").arg(quint32(hr), 8, 16, QChar('0'));
}

template <class I>
class RefCountedHandler : public I {
  public:
    explicit RefCountedHandler(const IID &iid) : iid_(iid) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, iid_)) {
            *ppv = static_cast<I *>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++refs_;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG value = --refs_;
        if (value == 0) delete this;
        return value;
    }

  protected:
    virtual ~RefCountedHandler() = default;

  private:
    std::atomic<ULONG> refs_{1};
    IID iid_;
};

class EnvHandler final : public RefCountedHandler<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler> {
  public:
    using Fn = std::function<HRESULT(HRESULT, ICoreWebView2Environment *)>;
    explicit EnvHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler),
          fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Environment *env) override {
        return fn_(hr, env);
    }

  private:
    Fn fn_;
};

class ControllerHandler final : public RefCountedHandler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler> {
  public:
    using Fn = std::function<HRESULT(HRESULT, ICoreWebView2Controller *)>;
    explicit ControllerHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler),
          fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Controller *controller) override {
        return fn_(hr, controller);
    }

  private:
    Fn fn_;
};

class NavStartingHandler final : public RefCountedHandler<ICoreWebView2NavigationStartingEventHandler> {
  public:
    using Fn = std::function<HRESULT(ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *)>;
    explicit NavStartingHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2NavigationStartingEventHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender,
                                     ICoreWebView2NavigationStartingEventArgs *args) override {
        return fn_(sender, args);
    }

  private:
    Fn fn_;
};

class NavCompletedHandler final : public RefCountedHandler<ICoreWebView2NavigationCompletedEventHandler> {
  public:
    using Fn = std::function<HRESULT(ICoreWebView2 *, ICoreWebView2NavigationCompletedEventArgs *)>;
    explicit NavCompletedHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2NavigationCompletedEventHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender,
                                     ICoreWebView2NavigationCompletedEventArgs *args) override {
        return fn_(sender, args);
    }

  private:
    Fn fn_;
};

class SourceChangedHandler final : public RefCountedHandler<ICoreWebView2SourceChangedEventHandler> {
  public:
    using Fn = std::function<HRESULT(ICoreWebView2 *, ICoreWebView2SourceChangedEventArgs *)>;
    explicit SourceChangedHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2SourceChangedEventHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender,
                                     ICoreWebView2SourceChangedEventArgs *args) override {
        return fn_(sender, args);
    }

  private:
    Fn fn_;
};

class HistoryChangedHandler final : public RefCountedHandler<ICoreWebView2HistoryChangedEventHandler> {
  public:
    using Fn = std::function<HRESULT(ICoreWebView2 *, IUnknown *)>;
    explicit HistoryChangedHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2HistoryChangedEventHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender, IUnknown *args) override {
        return fn_(sender, args);
    }

  private:
    Fn fn_;
};

class TitleChangedHandler final : public RefCountedHandler<ICoreWebView2DocumentTitleChangedEventHandler> {
  public:
    using Fn = std::function<HRESULT(ICoreWebView2 *, IUnknown *)>;
    explicit TitleChangedHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2DocumentTitleChangedEventHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender, IUnknown *args) override {
        return fn_(sender, args);
    }

  private:
    Fn fn_;
};

class ProcessFailedHandler final : public RefCountedHandler<ICoreWebView2ProcessFailedEventHandler> {
  public:
    using Fn = std::function<HRESULT(ICoreWebView2 *, ICoreWebView2ProcessFailedEventArgs *)>;
    explicit ProcessFailedHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2ProcessFailedEventHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender,
                                     ICoreWebView2ProcessFailedEventArgs *args) override {
        return fn_(sender, args);
    }

  private:
    Fn fn_;
};

class NewWindowHandler final : public RefCountedHandler<ICoreWebView2NewWindowRequestedEventHandler> {
  public:
    using Fn = std::function<HRESULT(ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *)>;
    explicit NewWindowHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2NewWindowRequestedEventHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender,
                                     ICoreWebView2NewWindowRequestedEventArgs *args) override {
        return fn_(sender, args);
    }

  private:
    Fn fn_;
};

class PermissionHandler final : public RefCountedHandler<ICoreWebView2PermissionRequestedEventHandler> {
  public:
    using Fn = std::function<HRESULT(ICoreWebView2 *, ICoreWebView2PermissionRequestedEventArgs *)>;
    explicit PermissionHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2PermissionRequestedEventHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender,
                                     ICoreWebView2PermissionRequestedEventArgs *args) override {
        return fn_(sender, args);
    }

  private:
    Fn fn_;
};

class DownloadHandler final : public RefCountedHandler<ICoreWebView2DownloadStartingEventHandler> {
  public:
    using Fn = std::function<HRESULT(ICoreWebView2 *, ICoreWebView2DownloadStartingEventArgs *)>;
    explicit DownloadHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2DownloadStartingEventHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender,
                                     ICoreWebView2DownloadStartingEventArgs *args) override {
        return fn_(sender, args);
    }

  private:
    Fn fn_;
};

class CertificateHandler final : public RefCountedHandler<ICoreWebView2ServerCertificateErrorDetectedEventHandler> {
  public:
    using Fn = std::function<HRESULT(ICoreWebView2 *, ICoreWebView2ServerCertificateErrorDetectedEventArgs *)>;
    explicit CertificateHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2ServerCertificateErrorDetectedEventHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2 *sender,
                                     ICoreWebView2ServerCertificateErrorDetectedEventArgs *args) override {
        return fn_(sender, args);
    }

  private:
    Fn fn_;
};

class ScriptHandler final : public RefCountedHandler<ICoreWebView2ExecuteScriptCompletedHandler> {
  public:
    using Fn = std::function<HRESULT(HRESULT, LPCWSTR)>;
    explicit ScriptHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2ExecuteScriptCompletedHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, LPCWSTR result) override {
        return fn_(hr, result);
    }

  private:
    Fn fn_;
};

class CaptureHandler final : public RefCountedHandler<ICoreWebView2CapturePreviewCompletedHandler> {
  public:
    using Fn = std::function<HRESULT(HRESULT)>;
    explicit CaptureHandler(Fn fn)
        : RefCountedHandler(IID_ICoreWebView2CapturePreviewCompletedHandler), fn_(std::move(fn)) {}
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr) override {
        return fn_(hr);
    }

  private:
    Fn fn_;
};

// ----- runtime discovery and shared environment -----

QString readRegistryWebView2Version() {
    static const wchar_t *kClientKey =
        L"SOFTWARE\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}";
    static const wchar_t *kWowClientKey =
        L"SOFTWARE\\WOW6432Node\\Microsoft\\EdgeUpdate\\Clients\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}";
    const struct {
        HKEY root;
        const wchar_t *subkey;
    } candidates[] = {
        {HKEY_LOCAL_MACHINE, kWowClientKey},
        {HKEY_LOCAL_MACHINE, kClientKey},
        {HKEY_CURRENT_USER, kClientKey},
    };
    for (const auto &c : candidates) {
        HKEY hkey = nullptr;
        if (RegOpenKeyExW(c.root, c.subkey, 0, KEY_READ, &hkey) == ERROR_SUCCESS) {
            wchar_t buf[128] = {};
            DWORD bytes = sizeof(buf);
            DWORD type = 0;
            const LONG rc = RegQueryValueExW(hkey, L"pv", nullptr, &type,
                                             reinterpret_cast<BYTE *>(buf), &bytes);
            RegCloseKey(hkey);
            if (rc == ERROR_SUCCESS && type == REG_SZ) {
                const QString pv = QString::fromWCharArray(buf).trimmed();
                if (!pv.isEmpty() && pv != "0.0.0.0") return pv;
            }
        }
    }
    return {};
}

QString findEmbeddedBrowserDll(const QString &pv) {
    if (pv.isEmpty()) return {};
    const QStringList roots = {
        qEnvironmentVariable("ProgramFiles(x86)"),
        qEnvironmentVariable("ProgramFiles"),
        qEnvironmentVariable("LocalAppData"),
    };
    for (const QString &root : roots) {
        if (root.isEmpty()) continue;
        const QString path = QDir(root).filePath(
            QString("Microsoft/EdgeWebView/Application/%1/EBWebView/x64/EmbeddedBrowserWebView.dll").arg(pv));
        if (QFileInfo::exists(path)) return QDir::toNativeSeparators(path);
    }
    return {};
}

using FnCreateEnv = HRESULT(STDAPICALLTYPE *)(LPCWSTR, LPCWSTR, ICoreWebView2EnvironmentOptions *,
                                              ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *);
using FnCreateEnvInternal = HRESULT(STDAPICALLTYPE *)(BOOL, int, LPCWSTR, void *, void *);

HMODULE loaderModule() {
    static HMODULE module = [] {
        const QString path = QDir(QCoreApplication::applicationDirPath()).filePath("WebView2Loader.dll");
        return QFileInfo::exists(path) ? ::LoadLibraryW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16()))
                                       : HMODULE{};
    }();
    return module;
}

HMODULE internalModule(const QString &runtimeVersion) {
    static HMODULE module = [] {
        const QString path = findEmbeddedBrowserDll(readRegistryWebView2Version());
        return path.isEmpty() ? HMODULE{}
                              : ::LoadLibraryW(reinterpret_cast<LPCWSTR>(path.utf16()));
    }();
    Q_UNUSED(runtimeVersion);
    return module;
}

bool createWebViewEnvironment(const QString &userDataFolder,
                              ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *handler) {
    const std::wstring folder = QDir::toNativeSeparators(userDataFolder).toStdWString();

    if (HMODULE module = loaderModule()) {
        auto create = reinterpret_cast<FnCreateEnv>(
            ::GetProcAddress(module, "CreateCoreWebView2EnvironmentWithOptions"));
        if (create) {
            const HRESULT hr = create(nullptr, folder.c_str(), nullptr, handler);
            if (SUCCEEDED(hr)) return true;
        }
    }

    const QString pv = readRegistryWebView2Version();
    if (HMODULE module = internalModule(pv)) {
        auto create = reinterpret_cast<FnCreateEnvInternal>(
            ::GetProcAddress(module, "CreateWebViewEnvironmentWithOptionsInternal"));
        if (create) {
            const HRESULT hr = create(TRUE, 0, folder.c_str(), nullptr, static_cast<void *>(handler));
            if (SUCCEEDED(hr)) return true;
        }
    }
    return false;
}

struct EnvironmentState {
    ICoreWebView2Environment *env = nullptr;
    bool starting = false;
    QVector<std::function<void(HRESULT, ICoreWebView2Environment *)>> waiters;
};

EnvironmentState &environmentState() {
    static EnvironmentState state;
    return state;
}

void withEnvironment(const QString &userDataFolder,
                     std::function<void(HRESULT, ICoreWebView2Environment *)> callback) {
    EnvironmentState &state = environmentState();
    if (state.env) {
        callback(S_OK, state.env);
        return;
    }
    state.waiters.append(std::move(callback));
    if (state.starting) return;
    state.starting = true;

    auto *handler = new EnvHandler([userDataFolder](HRESULT hr, ICoreWebView2Environment *env) -> HRESULT {
        EnvironmentState &state = environmentState();
        state.starting = false;
        if (SUCCEEDED(hr) && env) {
            state.env = env;
            state.env->AddRef();
        } else {
            state.env = nullptr;
        }
        auto waiters = state.waiters;
        state.waiters.clear();
        for (const auto &waiter : waiters) waiter(hr, state.env);
        return S_OK;
    });

    if (!createWebViewEnvironment(userDataFolder, handler)) {
        handler->Release();
        environmentState().starting = false;
        auto waiters = environmentState().waiters;
        environmentState().waiters.clear();
        for (const auto &waiter : waiters) waiter(E_FAIL, nullptr);
        return;
    }
    handler->Release();
}

QString permissionLabel(COREWEBVIEW2_PERMISSION_KIND kind) {
    switch (kind) {
    case COREWEBVIEW2_PERMISSION_KIND_MICROPHONE: return QStringLiteral("使用麦克风");
    case COREWEBVIEW2_PERMISSION_KIND_CAMERA: return QStringLiteral("使用摄像头");
    case COREWEBVIEW2_PERMISSION_KIND_GEOLOCATION: return QStringLiteral("获取地理位置");
    case COREWEBVIEW2_PERMISSION_KIND_NOTIFICATIONS: return QStringLiteral("发送通知");
    case COREWEBVIEW2_PERMISSION_KIND_CLIPBOARD_READ: return QStringLiteral("读取剪贴板");
    case COREWEBVIEW2_PERMISSION_KIND_FILE_READ_WRITE: return QStringLiteral("读写文件");
    case COREWEBVIEW2_PERMISSION_KIND_AUTOPLAY: return QStringLiteral("自动播放媒体");
    default: return QStringLiteral("访问浏览器权限");
    }
}

QString uniqueDownloadPath(const QString &suggested) {
    QString dirPath = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dirPath.isEmpty()) dirPath = QDir::homePath();
    QDir dir(dirPath);
    QString name = suggested.trimmed();
    if (name.isEmpty()) name = QStringLiteral("download");
    QString candidate = dir.filePath(name);
    const QFileInfo info(candidate);
    const QString base = info.completeBaseName();
    const QString suffix = info.suffix().isEmpty() ? QString() : QStringLiteral(".") + info.suffix();
    for (int i = 1; QFileInfo::exists(candidate) && i < 1000; ++i)
        candidate = dir.filePath(QString("%1 (%2)%3").arg(base).arg(i).arg(suffix));
    return candidate;
}

} // namespace

class BrowserWebView::Impl {
  public:
    bool initialized = false;
    bool ready = false;
    bool loading = false;
    bool comInitialized = false;
    bool boundsSyncPending = false;
    ICoreWebView2Controller *controller = nullptr;
    ICoreWebView2 *webview = nullptr;
    ICoreWebView2_4 *webview4 = nullptr;
    ICoreWebView2_14 *webview14 = nullptr;
    EventRegistrationToken navStartingToken{};
    EventRegistrationToken navCompletedToken{};
    EventRegistrationToken sourceToken{};
    EventRegistrationToken historyToken{};
    EventRegistrationToken titleToken{};
    EventRegistrationToken processToken{};
    EventRegistrationToken newWindowToken{};
    EventRegistrationToken permissionToken{};
    EventRegistrationToken downloadToken{};
    EventRegistrationToken certificateToken{};
    QUrl pendingUrl;
    QPointer<BrowserWebView> owner;

    ~Impl() { releaseCom(); }

    void releaseCom() {
        if (webview) {
            if (navStartingToken.value) webview->remove_NavigationStarting(navStartingToken);
            if (navCompletedToken.value) webview->remove_NavigationCompleted(navCompletedToken);
            if (sourceToken.value) webview->remove_SourceChanged(sourceToken);
            if (historyToken.value) webview->remove_HistoryChanged(historyToken);
            if (titleToken.value) webview->remove_DocumentTitleChanged(titleToken);
            if (processToken.value) webview->remove_ProcessFailed(processToken);
            if (newWindowToken.value) webview->remove_NewWindowRequested(newWindowToken);
            if (permissionToken.value) webview->remove_PermissionRequested(permissionToken);
            webview->Release();
            webview = nullptr;
        }
        if (webview4) {
            if (downloadToken.value) webview4->remove_DownloadStarting(downloadToken);
            webview4->Release();
            webview4 = nullptr;
        }
        if (webview14) {
            if (certificateToken.value) webview14->remove_ServerCertificateErrorDetected(certificateToken);
            webview14->Release();
            webview14 = nullptr;
        }
        if (controller) {
            controller->Close();
            controller->Release();
            controller = nullptr;
        }
        if (comInitialized) {
            CoUninitialize();
            comInitialized = false;
        }
    }
};

bool BrowserWebView::runtimeAvailable(QString *versionOut) {
    const QString pv = readRegistryWebView2Version();
    if (pv.isEmpty()) return false;
    if (!findEmbeddedBrowserDll(pv).isEmpty() || loaderModule()) {
        if (versionOut) *versionOut = pv;
        return true;
    }
    return false;
}

BrowserWebView::BrowserWebView(QWidget *parent)
    : QWidget(parent), impl_(std::make_unique<Impl>()) {
    setAttribute(Qt::WA_NativeWindow);
    setFocusPolicy(Qt::StrongFocus);
    impl_->owner = this;
}

BrowserWebView::~BrowserWebView() {
    impl_->owner.clear();
    impl_->releaseCom();
}

void BrowserWebView::initialize() {
    if (impl_->initialized) return;
    impl_->initialized = true;

    impl_->comInitialized = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));

    QString folder = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                         .filePath("web-browser");
    QDir().mkpath(folder);

    QPointer<BrowserWebView> self(this);
    withEnvironment(folder, [self](HRESULT hr, ICoreWebView2Environment *env) {
        if (!self) return;
        if (FAILED(hr) || !env) {
            const QString message = QString("WebView2 environment failed (%1)").arg(hresultText(hr));
            diagnostics::write(diagnostics::Level::Error, "web.env_failed", message);
            emit self->failed(message);
            return;
        }

        auto *handler = new ControllerHandler([self](HRESULT ctrlHr, ICoreWebView2Controller *controller) -> HRESULT {
            if (!self) return S_OK;
            if (FAILED(ctrlHr) || !controller) {
                const QString message = QString("WebView2 controller failed (%1)").arg(hresultText(ctrlHr));
                diagnostics::write(diagnostics::Level::Error, "web.controller_failed", message);
                emit self->failed(message);
                return S_OK;
            }
            controller->AddRef();
            self->impl_->controller = controller;

            ICoreWebView2 *webview = nullptr;
            if (FAILED(controller->get_CoreWebView2(&webview)) || !webview) {
                emit self->failed(QStringLiteral("WebView2 core unavailable"));
                return S_OK;
            }
            self->impl_->webview = webview;

            ICoreWebView2Settings *settings = nullptr;
            if (SUCCEEDED(webview->get_Settings(&settings)) && settings) {
                settings->put_IsScriptEnabled(TRUE);
                settings->put_IsWebMessageEnabled(TRUE);
                settings->put_AreDefaultContextMenusEnabled(TRUE);
                settings->put_AreDevToolsEnabled(TRUE);
                settings->put_IsStatusBarEnabled(FALSE);
                settings->put_IsZoomControlEnabled(FALSE);
                settings->put_IsBuiltInErrorPageEnabled(TRUE);
                settings->Release();
            }

            auto *navStarting = new NavStartingHandler([self](ICoreWebView2 *, ICoreWebView2NavigationStartingEventArgs *) {
                if (!self) return S_OK;
                self->impl_->loading = true;
                QMetaObject::invokeMethod(self, [self] {
                    if (self) emit self->navigationChanged(self->url(), self->title(),
                                                           self->canGoBack(), self->canGoForward(), true);
                }, Qt::QueuedConnection);
                return S_OK;
            });
            webview->add_NavigationStarting(navStarting, &self->impl_->navStartingToken);
            navStarting->Release();

            auto *navCompleted = new NavCompletedHandler([self](ICoreWebView2 *, ICoreWebView2NavigationCompletedEventArgs *) {
                if (!self) return S_OK;
                self->impl_->loading = false;
                QMetaObject::invokeMethod(self, [self] {
                    if (self) emit self->navigationChanged(self->url(), self->title(),
                                                           self->canGoBack(), self->canGoForward(), false);
                }, Qt::QueuedConnection);
                return S_OK;
            });
            webview->add_NavigationCompleted(navCompleted, &self->impl_->navCompletedToken);
            navCompleted->Release();

            auto *sourceChanged = new SourceChangedHandler([self](ICoreWebView2 *, ICoreWebView2SourceChangedEventArgs *) {
                if (!self) return S_OK;
                QMetaObject::invokeMethod(self, [self] {
                    if (self) emit self->navigationChanged(self->url(), self->title(),
                                                           self->canGoBack(), self->canGoForward(),
                                                           self->isLoading());
                }, Qt::QueuedConnection);
                return S_OK;
            });
            webview->add_SourceChanged(sourceChanged, &self->impl_->sourceToken);
            sourceChanged->Release();

            auto *historyChanged = new HistoryChangedHandler([self](ICoreWebView2 *, IUnknown *) {
                if (!self) return S_OK;
                QMetaObject::invokeMethod(self, [self] {
                    if (self) emit self->navigationChanged(self->url(), self->title(),
                                                           self->canGoBack(), self->canGoForward(),
                                                           self->isLoading());
                }, Qt::QueuedConnection);
                return S_OK;
            });
            webview->add_HistoryChanged(historyChanged, &self->impl_->historyToken);
            historyChanged->Release();

            auto *titleChanged = new TitleChangedHandler([self](ICoreWebView2 *, IUnknown *) {
                if (!self) return S_OK;
                QMetaObject::invokeMethod(self, [self] {
                    if (self) emit self->navigationChanged(self->url(), self->title(),
                                                           self->canGoBack(), self->canGoForward(),
                                                           self->isLoading());
                }, Qt::QueuedConnection);
                return S_OK;
            });
            webview->add_DocumentTitleChanged(titleChanged, &self->impl_->titleToken);
            titleChanged->Release();

            auto *processFailed = new ProcessFailedHandler([self](ICoreWebView2 *, ICoreWebView2ProcessFailedEventArgs *args) {
                if (!self || !args) return S_OK;
                COREWEBVIEW2_PROCESS_FAILED_KIND kind = COREWEBVIEW2_PROCESS_FAILED_KIND_UNKNOWN_PROCESS_EXITED;
                args->get_ProcessFailedKind(&kind);
                if (kind == COREWEBVIEW2_PROCESS_FAILED_KIND_BROWSER_PROCESS_EXITED ||
                    kind == COREWEBVIEW2_PROCESS_FAILED_KIND_RENDER_PROCESS_EXITED ||
                    kind == COREWEBVIEW2_PROCESS_FAILED_KIND_UNKNOWN_PROCESS_EXITED) {
                    const QString message = QString("WebView2 process failed (kind %1)").arg(int(kind));
                    diagnostics::write(diagnostics::Level::Warning, "web.process_failed", message);
                    QMetaObject::invokeMethod(self, [self, message] {
                        if (self) emit self->failed(message);
                    }, Qt::QueuedConnection);
                }
                return S_OK;
            });
            webview->add_ProcessFailed(processFailed, &self->impl_->processToken);
            processFailed->Release();

            auto *newWindow = new NewWindowHandler([self](ICoreWebView2 *, ICoreWebView2NewWindowRequestedEventArgs *args) {
                if (!self || !args) return S_OK;
                LPWSTR uri = nullptr;
                args->get_Uri(&uri);
                const QUrl url(uri ? QString::fromWCharArray(uri) : QString());
                if (uri) CoTaskMemFree(uri);
                BOOL userInitiated = FALSE;
                args->get_IsUserInitiated(&userInitiated);
                // The browser window opens a tab; WebView2 must not create its own window.
                args->put_Handled(TRUE);
                QMetaObject::invokeMethod(self, [self, url, userInitiated] {
                    if (self) emit self->newWindowRequested(url, userInitiated != FALSE);
                }, Qt::QueuedConnection);
                return S_OK;
            });
            webview->add_NewWindowRequested(newWindow, &self->impl_->newWindowToken);
            newWindow->Release();

            auto *permission = new PermissionHandler([self](ICoreWebView2 *, ICoreWebView2PermissionRequestedEventArgs *args) {
                if (!self || !args) return S_OK;
                LPWSTR uri = nullptr;
                args->get_Uri(&uri);
                const QString origin = uri ? QString::fromWCharArray(uri) : QString();
                if (uri) CoTaskMemFree(uri);
                COREWEBVIEW2_PERMISSION_KIND kind = COREWEBVIEW2_PERMISSION_KIND_UNKNOWN_PERMISSION;
                args->get_PermissionKind(&kind);
                const auto answer = QMessageBox::question(
                    self, QStringLiteral("网页权限"),
                    QStringLiteral("%1 请求%2，是否允许？").arg(origin, permissionLabel(kind)),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
                args->put_State(answer == QMessageBox::Yes ? COREWEBVIEW2_PERMISSION_STATE_ALLOW
                                                           : COREWEBVIEW2_PERMISSION_STATE_DENY);
                return S_OK;
            });
            webview->add_PermissionRequested(permission, &self->impl_->permissionToken);
            permission->Release();

            ICoreWebView2_4 *webview4 = nullptr;
            if (SUCCEEDED(webview->QueryInterface(IID_ICoreWebView2_4, reinterpret_cast<void **>(&webview4))) &&
                webview4) {
                self->impl_->webview4 = webview4;
                auto *download = new DownloadHandler([self](ICoreWebView2 *, ICoreWebView2DownloadStartingEventArgs *args) {
                    if (!self || !args) return S_OK;
                    ICoreWebView2DownloadOperation *operation = nullptr;
                    if (FAILED(args->get_DownloadOperation(&operation)) || !operation) {
                        args->put_Handled(FALSE);
                        return S_OK;
                    }
                    LPWSTR uri = nullptr;
                    operation->get_Uri(&uri);
                    QString source = uri ? QString::fromWCharArray(uri) : QString();
                    if (uri) CoTaskMemFree(uri);
                    LPWSTR suggested = nullptr;
                    operation->get_ResultFilePath(&suggested);
                    QString name = suggested ? QFileInfo(QString::fromWCharArray(suggested)).fileName() : QString();
                    if (suggested) CoTaskMemFree(suggested);
                    if (name.isEmpty()) name = QFileInfo(source).fileName();
                    const QString target = uniqueDownloadPath(name);
                    args->put_ResultFilePath(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(target).utf16()));
                    args->put_Handled(TRUE);
                    operation->Release();
                    QMetaObject::invokeMethod(self, [self, source, target] {
                        if (self) emit self->downloadStarted(source, QFileInfo(target).fileName());
                    }, Qt::QueuedConnection);
                    return S_OK;
                });
                webview4->add_DownloadStarting(download, &self->impl_->downloadToken);
                download->Release();
            }

            ICoreWebView2_14 *webview14 = nullptr;
            if (SUCCEEDED(webview->QueryInterface(IID_ICoreWebView2_14, reinterpret_cast<void **>(&webview14))) &&
                webview14) {
                self->impl_->webview14 = webview14;
                auto *certificate = new CertificateHandler(
                    [self](ICoreWebView2 *, ICoreWebView2ServerCertificateErrorDetectedEventArgs *args) {
                        if (!self || !args) return S_OK;
                        LPWSTR uri = nullptr;
                        args->get_RequestUri(&uri);
                        const QString origin = uri ? QString::fromWCharArray(uri) : QString();
                        if (uri) CoTaskMemFree(uri);
                        const auto answer = QMessageBox::warning(
                            self, QStringLiteral("证书错误"),
                            QStringLiteral("%1 的证书验证失败。继续访问有安全风险，是否继续？").arg(origin),
                            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
                        args->put_Action(answer == QMessageBox::Yes
                                             ? COREWEBVIEW2_SERVER_CERTIFICATE_ERROR_ACTION_ALWAYS_ALLOW
                                             : COREWEBVIEW2_SERVER_CERTIFICATE_ERROR_ACTION_CANCEL);
                        return S_OK;
                    });
                webview14->add_ServerCertificateErrorDetected(certificate,
                                                              &self->impl_->certificateToken);
                certificate->Release();
            }

            RECT native{};
            GetClientRect(reinterpret_cast<HWND>(self->winId()), &native);
            self->syncBounds();
            controller->put_IsVisible(self->isVisible() ? TRUE : FALSE);
            diagnostics::write(diagnostics::Level::Info, "web.controller_ready", "Browser surface created",
                               {{"clientWidth", int(native.right - native.left)},
                                {"clientHeight", int(native.bottom - native.top)},
                                {"widgetWidth", self->width()},
                                {"widgetHeight", self->height()},
                                {"visible", self->isVisible()}});

            self->impl_->ready = true;
            if (self->impl_->pendingUrl.isValid()) {
                const std::wstring wide = self->impl_->pendingUrl.toString().toStdWString();
                webview->Navigate(wide.c_str());
            }
            emit self->ready();
            emit self->navigationChanged(self->url(), self->title(), self->canGoBack(),
                                         self->canGoForward(), self->isLoading());
            // The host may have sized the widget while the controller was being
            // created; apply the final client rect once more on the next turn.
            QTimer::singleShot(0, self, [self] { self->syncBounds(); });
            return S_OK;
        });

        const HRESULT controllerHr = env->CreateCoreWebView2Controller(
            reinterpret_cast<HWND>(self->winId()), handler);
        handler->Release();
        if (FAILED(controllerHr)) {
            const QString message = QString("CreateCoreWebView2Controller failed (%1)").arg(hresultText(controllerHr));
            diagnostics::write(diagnostics::Level::Error, "web.controller_call_failed", message);
            emit self->failed(message);
        }
    });
}

void BrowserWebView::navigate(const QUrl &url) {
    impl_->pendingUrl = url;
    if (impl_->webview && url.isValid()) {
        const std::wstring wide = url.toString().toStdWString();
        impl_->webview->Navigate(wide.c_str());
    }
}

void BrowserWebView::goBack() {
    if (impl_->webview && canGoBack()) impl_->webview->GoBack();
}

void BrowserWebView::goForward() {
    if (impl_->webview && canGoForward()) impl_->webview->GoForward();
}

void BrowserWebView::reload() {
    if (impl_->webview) impl_->webview->Reload();
}

void BrowserWebView::stop() {
    if (impl_->webview) impl_->webview->Stop();
}

void BrowserWebView::setZoomFactor(double factor) {
    if (!impl_->webview) return;
    const double clamped = qBound(0.25, factor, 5.0);
    if (impl_->controller) impl_->controller->put_ZoomFactor(clamped);
    emit zoomChanged(clamped);
}

double BrowserWebView::zoomFactor() const {
    double factor = 1.0;
    if (impl_->controller) impl_->controller->get_ZoomFactor(&factor);
    return factor;
}

bool BrowserWebView::canGoBack() const {
    BOOL value = FALSE;
    if (impl_->webview) impl_->webview->get_CanGoBack(&value);
    return value != FALSE;
}

bool BrowserWebView::canGoForward() const {
    BOOL value = FALSE;
    if (impl_->webview) impl_->webview->get_CanGoForward(&value);
    return value != FALSE;
}

QUrl BrowserWebView::url() const {
    LPWSTR value = nullptr;
    if (!impl_->webview || FAILED(impl_->webview->get_Source(&value)) || !value) return {};
    const QString text = QString::fromWCharArray(value);
    CoTaskMemFree(value);
    return QUrl(text);
}

QString BrowserWebView::title() const {
    LPWSTR value = nullptr;
    if (!impl_->webview || FAILED(impl_->webview->get_DocumentTitle(&value)) || !value) return {};
    const QString text = QString::fromWCharArray(value);
    CoTaskMemFree(value);
    return text;
}

bool BrowserWebView::isLoading() const {
    return impl_->loading;
}

void BrowserWebView::executeScript(const QString &script,
                                   std::function<void(const QJsonValue &)> callback) {
    if (!impl_->webview) {
        if (callback) callback(QJsonValue());
        return;
    }
    auto *handler = new ScriptHandler([callback](HRESULT hr, LPCWSTR result) -> HRESULT {
        QJsonValue value;
        if (SUCCEEDED(hr) && result) {
            const QString text = QString::fromWCharArray(result);
            QJsonParseError error{};
            const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8(), &error);
            if (error.error == QJsonParseError::NoError) {
                if (document.isObject()) value = document.object();
                else if (document.isArray()) value = document.array();
                else value = QJsonValue::fromVariant(document.toVariant());
            } else {
                value = text;
            }
        }
        if (callback) callback(value);
        return S_OK;
    });
    const std::wstring wide = script.toStdWString();
    impl_->webview->ExecuteScript(wide.c_str(), handler);
    handler->Release();
}

void BrowserWebView::capturePreview(std::function<void(const QImage &)> callback) {
    if (!impl_->webview) {
        if (callback) callback(QImage());
        return;
    }
    IStream *stream = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) || !stream) {
        if (callback) callback(QImage());
        return;
    }
    auto *handler = new CaptureHandler([stream, callback](HRESULT hr) -> HRESULT {
        QImage image;
        if (SUCCEEDED(hr)) {
            STATSTG stat{};
            if (SUCCEEDED(stream->Stat(&stat, STATFLAG_NONAME))) {
                const ULONGLONG size = stat.cbSize.QuadPart;
                if (size > 0 && size <= 128ULL * 1024 * 1024) {
                    QByteArray bytes(static_cast<int>(size), Qt::Uninitialized);
                    LARGE_INTEGER zero{};
                    stream->Seek(zero, STREAM_SEEK_SET, nullptr);
                    ULONG read = 0;
                    if (SUCCEEDED(stream->Read(bytes.data(), static_cast<ULONG>(bytes.size()), &read)))
                        image.loadFromData(bytes, "PNG");
                }
            }
        }
        stream->Release();
        if (callback) callback(image);
        return S_OK;
    });
    const HRESULT hr = impl_->webview->CapturePreview(
        COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG, stream, handler);
    handler->Release();
    if (FAILED(hr)) {
        stream->Release();
        if (callback) callback(QImage());
    }
}

void BrowserWebView::syncBounds() {
    if (!impl_->controller) return;
    // WebView2 sizes its own child windows from these bounds, in native client
    // pixels. Qt can deliver the resize event before the native window of a
    // just-shown widget has caught up, so never let a stale client rect shrink
    // the page below the widget's own size.
    RECT native{};
    GetClientRect(reinterpret_cast<HWND>(winId()), &native);
    const double dpr = devicePixelRatioF();
    RECT bounds{0, 0,
                std::max<LONG>(native.right - native.left, LONG(std::lround(width() * dpr))),
                std::max<LONG>(native.bottom - native.top, LONG(std::lround(height() * dpr)))};
    impl_->controller->put_Bounds(bounds);
}

void BrowserWebView::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    syncBounds();
    // The native window may be resized after this event; settle on the next turn.
    if (impl_->controller && !impl_->boundsSyncPending) {
        impl_->boundsSyncPending = true;
        QPointer<BrowserWebView> self(this);
        QTimer::singleShot(0, this, [self] {
            if (!self) return;
            self->impl_->boundsSyncPending = false;
            self->syncBounds();
        });
    }
}

void BrowserWebView::showEvent(QShowEvent *event) {
    QWidget::showEvent(event);
    if (!impl_->initialized) initialize();
    if (impl_->controller) {
        syncBounds();
        impl_->controller->put_IsVisible(TRUE);
    }
}

void BrowserWebView::hideEvent(QHideEvent *event) {
    QWidget::hideEvent(event);
    // The overlay is hidden whenever the React shell must show through (dialogs,
    // frozen snapshot); suspend rendering so the page does not repaint behind it.
    if (impl_->controller) impl_->controller->put_IsVisible(FALSE);
}

void BrowserWebView::moveEvent(QMoveEvent *event) {
    QWidget::moveEvent(event);
    if (impl_->controller) impl_->controller->NotifyParentWindowPositionChanged();
}

} // namespace h2d

#else // Q_OS_WIN

namespace h2d {

class BrowserWebView::Impl {};

bool BrowserWebView::runtimeAvailable(QString *) { return false; }
BrowserWebView::BrowserWebView(QWidget *parent) : QWidget(parent), impl_(std::make_unique<Impl>()) {}
BrowserWebView::~BrowserWebView() = default;
void BrowserWebView::initialize() {}
void BrowserWebView::navigate(const QUrl &) {}
void BrowserWebView::goBack() {}
void BrowserWebView::goForward() {}
void BrowserWebView::reload() {}
void BrowserWebView::stop() {}
void BrowserWebView::setZoomFactor(double) {}
double BrowserWebView::zoomFactor() const { return 1.0; }
bool BrowserWebView::canGoBack() const { return false; }
bool BrowserWebView::canGoForward() const { return false; }
QUrl BrowserWebView::url() const { return {}; }
QString BrowserWebView::title() const { return {}; }
bool BrowserWebView::isLoading() const { return false; }
void BrowserWebView::executeScript(const QString &, std::function<void(const QJsonValue &)> callback) {
    if (callback) callback(QJsonValue());
}
void BrowserWebView::capturePreview(std::function<void(const QImage &)> callback) {
    if (callback) callback(QImage());
}
void BrowserWebView::resizeEvent(QResizeEvent *event) { QWidget::resizeEvent(event); }
void BrowserWebView::showEvent(QShowEvent *event) { QWidget::showEvent(event); }
void BrowserWebView::hideEvent(QHideEvent *event) { QWidget::hideEvent(event); }
void BrowserWebView::moveEvent(QMoveEvent *event) { QWidget::moveEvent(event); }
void BrowserWebView::syncBounds() {}

} // namespace h2d

#endif
