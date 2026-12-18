// sillynotes-icon-export <out.png|out.ico> [size]: writes SillyNotes' icon (drawn in code by AppIcon) to a file:
// a PNG preview (default 512 px) to look at, or a multi-size .ico (assets/sillynotes.ico, embedded in the .exe).
// Run it on the normal platform, not offscreen: the offscreen platform has no fonts for the "silly" lettering.

#include "ui/AppIcon.h"

#include <QFile>
#include <QGuiApplication>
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
    if (out.endsWith(QStringLiteral(".ico"), Qt::CaseInsensitive)) {
        QFile file(out);
        const QByteArray ico = AppIcon::icoData();
        if (!file.open(QIODevice::WriteOnly) || file.write(ico) != ico.size()) {
            std::fprintf(stderr, "could not write %s\n", qUtf8Printable(out));
            return 1;
        }
        return 0;
    }
    const int size = args.size() > 2 ? args.at(2).toInt() : 512;
    if (!AppIcon::image(size > 0 ? size : 512).save(out)) {
        std::fprintf(stderr, "could not write %s\n", qUtf8Printable(out));
        return 1;
    }
    return 0;
}