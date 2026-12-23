#include "capture.h"

#include "backend/controller.h"

#include <QCoreApplication>
#include <QImage>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTextStream>
#include <QTimer>
#include <memory>

namespace dupleo {
namespace {

QStringList sheetStages()
{
    return {"assign", "order", "target", "custom", "scanner", "settings", "sessions", "about", "preview", "compare"};
}

void openSheet(Controller *controller, const QString &stage)
{
    if (stage == "assign")
        controller->openAssignment();
    else if (stage == "order")
        controller->openOrderEditor();
    else if (stage == "target")
        controller->openTargetProfile();
    else if (stage == "custom")
        controller->openCustomProfile();
    else if (stage == "scanner")
        controller->openScannerSetup();
    else if (stage == "settings")
        controller->requestSettings();
    else if (stage == "sessions")
        controller->requestSessions();
    else if (stage == "about")
        controller->requestAbout();
    else if (stage == "preview")
        controller->requestPdfPreview(3, false);
    else if (stage == "compare")
        controller->requestPdfPreview(1, true);
}

void dumpItem(QQuickItem *item, int depth)
{
    if (!item || depth > 20)
        return;
    const QString text = item->property("text").toString().left(48).replace(u'\n', u' ');
    QTextStream out(stderr);
    out << QString(depth * 2, u' ') << item->metaObject()->className()
        << " x=" << item->x() << " y=" << item->y()
        << " w=" << item->width() << " h=" << item->height();
    if (!item->isVisible())
        out << " HIDDEN";
    if (!text.isEmpty())
        out << " text=\"" << text << "\"";
    out << Qt::endl;
    for (QQuickItem *child : item->childItems())
        dumpItem(child, depth + 1);
}

struct CaptureState {
    int ticks = 0;
    int idle = 0;
    bool opened = false;
};
}

void captureScreen(QQuickWindow *window, Controller *controller,
                   const QString &stage, const QString &path)
{
    auto state = std::make_shared<CaptureState>();
    auto *poll = new QTimer(window);
    poll->setInterval(200);

    QObject::connect(poll, &QTimer::timeout, window, [=] {
        const auto finish = [window, path, poll] {
            poll->stop();
            if (!qEnvironmentVariableIsEmpty("DUPLEO_DUMP_TREE"))
                dumpItem(window->contentItem(), 0);
            const QImage frame = window->grabWindow();
            QTextStream err(stderr);
            if (frame.isNull() || !frame.save(path)) {
                err << "Cannot save the screenshot to " << path << Qt::endl;
                QCoreApplication::exit(1);
                return;
            }
            QCoreApplication::exit(0);
        };

        ++state->ticks;
        if (stage == "landing") {
            if (state->ticks > 8)
                finish();
            return;
        }
        if (!controller->hasSession()) {
            controller->newDemoScan();
            return;
        }
        if (controller->busy()) {
            state->idle = 0;
            return;
        }
        if (controller->state() == "front") {
            controller->startScanning();
            return;
        }
        if (controller->state() == "flip") {
            if (stage == "flip") {
                if (++state->idle > 6)
                    finish();
                return;
            }
            controller->startScanning();
            return;
        }
        if (controller->state() != "review") {
            if (state->ticks > 400)
                finish();
            return;
        }
        if (!state->opened && sheetStages().contains(stage)) {
            openSheet(controller, stage);
            state->opened = true;
            state->idle = 0;
            return;
        }
        // The PDF views need a moment to load the document and render a page.
        const int settle = stage == "preview" || stage == "compare" ? 30 : 10;
        if (++state->idle > settle || state->ticks > 900)
            finish();
    });
    poll->start();
}
}
