#include "ui/window.h"
#include <QLabel>
namespace dupleo {
Window::Window(bool demo)
{
    Q_UNUSED(demo);
    setWindowTitle(tr("Dupleo"));
    setCentralWidget(new QLabel(tr("Scan. Flip. Combine. Compress.")));
    resize(1100, 720);
}
}
