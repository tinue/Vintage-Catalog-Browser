#include "Paths.hpp"

#include <QDir>

namespace paths {

QString shown(const QString& path, const QString& home, Platform platform) {
    QString s = path;
    const auto cs = platform == Platform::Windows ? Qt::CaseInsensitive : Qt::CaseSensitive;
    if (!home.isEmpty() && s.startsWith(home + '/', cs)) s = '~' + s.mid(home.size());
    if (platform == Platform::Windows) s.replace('/', '\\');
    return s;
}

QString shown(const QString& path) { return shown(path, QDir::homePath()); }

QString name(const QString& path) { return path.mid(path.lastIndexOf('/') + 1); }

}  // namespace paths
