#include <QApplication>
#include <QIcon>

#include "Emulator.hpp"
#include "MainWindow.hpp"
#include "Theme.hpp"

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setOrganizationName("Erzberger");
    QApplication::setOrganizationDomain("erzberger.ch");
    QApplication::setApplicationName("Vintage-Catalog-Browser");
    QApplication::setApplicationDisplayName("Vintage Catalog Browser");
    QApplication::setApplicationVersion(APP_VERSION);
#ifndef Q_OS_MACOS
    QApplication::setWindowIcon(QIcon(":/vintage-catalog-browser.png"));
#endif
    theme::apply(app);
    MainWindow w(Emulator::create(nullptr), Settings::place());
    w.restore();
    w.show();
    return QApplication::exec();
}
