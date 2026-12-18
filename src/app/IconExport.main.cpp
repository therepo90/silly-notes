// sillynotes-icon-export <out.png|out.ico> [size]: writes SillyNotes' icon (drawn in code by AppIcon) to a file:
// a PNG preview (default 512 px) to look at, or a multi-size .ico for the .exe.
// Run with QT_QPA_PLATFORM=offscreen: it needs fonts, never a window.

#include "ui/AppIcon.h"

#include <QGuiApplication>
#include <QImageWriter>
#include <QStringList>

#include <cstdio>

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv);
    const QStringList args = QGuiApplication::arguments();
    if (args.size() < 2) {
        std::fprintf(stderr, "usage: sillynotes-icon-export <out.png|out.ico> [size]\n");
        return 2;
    }
    const QString out = args.at(1);
    const int size = args.size() > 2 ? args.at(2).toInt() : 512;
    if (!AppIcon::image(size > 0 ? size : 512).save(out)) {
        std::fprintf(stderr, "could not write %s\n", qUtf8Printable(out));
        return 1;
    }
    return 0;
}
