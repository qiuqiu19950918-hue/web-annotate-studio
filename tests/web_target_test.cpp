#include "model.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QColor>
#include <QImage>

#include <cstdio>

using namespace h2d;

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);

    QImage image(100, 100, QImage::Format_RGB32);
    image.fill(QColor("#ffffff"));
    Document doc = fromImage(image, "web", "Web target test");
    if (doc.png.isEmpty()) doc.png = encodePng(doc.image);

    doc.capture = QJsonObject{
        {"source", "web"},
        {"capturedAt", timestamp()},
        {"windowTitle", "Web target test"},
        {"appName", "EditHere Browser"},
        {"url", "http://127.0.0.1:8765/"},
        {"viewport", QJsonObject{{"width", 50.0}, {"height", 50.0}, {"dpr", 1.0}}},
        {"scroll", QJsonObject{{"x", 0.0}, {"y", 0.0}}},
        {"web", QJsonObject{{"elements", QJsonArray{
            QJsonObject{
                {"id", "w0"},
                {"tag", "button"},
                {"rect", QJsonObject{{"x", 10.0}, {"y", 10.0}, {"width", 30.0}, {"height", 30.0}}},
                {"text", "开始检修"},
                {"selector", "button#start"},
                {"depth", 4},
                {"role", "button"},
                {"fixed", false},
                {"component", "RepairCard"},
                {"file", "src/components/RepairCard.vue"},
            },
        }}}},
    };

    Note note;
    note.isPoint = true;
    note.point = QPoint(50, 50);
    note.rect = QRect(50, 50, 0, 0);
    note.comment = "改这里";
    doc.notes.append(note);

    FeedbackExportOptions options;
    options.mode = ImageExportMode::None;
    const QJsonObject feedback = exportFeedback(doc, options);
    const QJsonArray objects = feedback.value("objects").toArray();
    if (objects.isEmpty()) {
        std::fprintf(stderr, "FAIL: no web target object\n");
        return 1;
    }
    const QJsonObject web = objects.first().toObject().value("web").toObject();
    if (web.value("selector").toString() != "button#start" ||
        web.value("component").toString() != "RepairCard" ||
        web.value("file").toString() != "src/components/RepairCard.vue") {
        std::fprintf(stderr, "FAIL: web target mismatch: %s\n",
                     QJsonDocument(QJsonArray{web}).toJson(QJsonDocument::Compact).constData());
        return 1;
    }
    QFile output("web-target-feedback.json");
    if (output.open(QIODevice::WriteOnly))
        output.write(QJsonDocument(feedback).toJson(QJsonDocument::Indented));

    // A frozen web page must validate and export like any capture. Older builds
    // left Document::imageFile empty, so "复制 JSON 与原图" was rejected with
    // "原图文件名不正确" for every web snapshot.
    {
        Document broken = doc;
        broken.imageFile.clear();
        bool rejected = false;
        try {
            validateDocument(broken);
        } catch (const std::exception &) {
            rejected = true;
        }
        if (!rejected) {
            std::fprintf(stderr, "FAIL: a web document without imageFile passed validation\n");
            return 1;
        }
        Document named = doc;
        named.imageFile = "web-" + named.id.left(8) + ".png";
        FeedbackExportOptions fileOptions;
        fileOptions.mode = ImageExportMode::File;
        try {
            validateDocument(named);
            const FeedbackBundle bundle = buildFeedbackBundle(named, fileOptions);
            if (bundle.imageFile != "feedback.png" || !bundle.files.contains(bundle.imageFile)) {
                std::fprintf(stderr, "FAIL: web feedback bundle lacks its image sidecar\n");
                return 1;
            }
        } catch (const std::exception &e) {
            std::fprintf(stderr, "FAIL: a named web document could not be exported: %s\n", e.what());
            return 1;
        }
        std::printf("PASS: web document requires and accepts an image file name\n");
    }

    std::printf("PASS: web target mapped to %s\n", qPrintable(web.value("selector").toString()));
    return 0;
}
