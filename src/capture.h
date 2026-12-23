#pragma once

#include <QString>

class QQuickWindow;

namespace dupleo {

class Controller;

/// Renders one of the application screens to a PNG file and quits with the
/// result of the save operation. Used for documentation screenshots and for
/// smoke testing the interface without a display server.
void captureScreen(QQuickWindow *window, Controller *controller,
                   const QString &stage, const QString &path);
}
