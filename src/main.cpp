#include <QApplication>
#include <QIcon>

#include "Emulator.hpp"
#include "MainWindow.hpp"
#include "Theme.hpp"

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("Erzberger");
    QApplication::setOrganizationDomain("erzberger.ch");
    QApplication::setApplicationName("Sharp-Catalog-Browser");
    QApplication::setApplicationDisplayName("Sharp Catalog Browser");
    QApplication::setApplicationVersion(APP_VERSION);
#ifndef Q_OS_MACOS
    QApplication::setWindowIcon(QIcon(":/sharp-catalog-browser.png"));
#endif
    theme::apply(app);
    MainWindow w(Emulator::create(nullptr));
    w.restore();
    w.show();
    return QApplication::exec();
}
