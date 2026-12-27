#include "Settings.hpp"

#include <QStandardPaths>
#include <climits>

static constexpr auto kLast = "catalogs/last", kRecent = "catalogs/recent", kGeometry = "window/geometry";
static constexpr int kMostRecent = 10;

// No ID has a dot.
static QString key(const QString& catalog, const QString& program, const QString& variant) {
    return "launched/" + catalog + '.' + program + (variant.isEmpty() ? QString() : '.' + variant);
}

QString Settings::place() {
#ifdef Q_OS_MACOS
    const auto base = QStandardPaths::GenericDataLocation;   // Application Support
#else
    const auto base = QStandardPaths::GenericConfigLocation;
#endif
    return QStandardPaths::writableLocation(base) + "/Vintage-Catalog-Browser/Vintage-Catalog-Browser.ini";
}

QStringList Settings::recent() const { return file_.value(kRecent).toStringList(); }
QString Settings::last() const { return file_.value(kLast).toString(); }

void Settings::opened(const QString& catalog) {
    QStringList all = recent();
    all.removeAll(catalog);
    all.prepend(catalog);
    file_.setValue(kRecent, all.mid(0, kMostRecent));
    file_.setValue(kLast, catalog);
}

void Settings::forgetRecent() { file_.remove(kRecent); }

QByteArray Settings::geometry() const { return file_.value(kGeometry).toByteArray(); }
void Settings::setGeometry(const QByteArray& window) { file_.setValue(kGeometry, window); }

int Settings::launches(const QString& catalog, const QString& program, const QString& variant) const {
    return qMax(0, file_.value(key(catalog, program, variant)).toInt());
}

bool Settings::countLaunch(const QString& catalog, const QString& program, const QString& variant) {
    const int n = launches(catalog, program, variant);
    file_.setValue(key(catalog, program, variant), n < INT_MAX ? n + 1 : n);
    file_.sync();
    return file_.status() == QSettings::NoError;
}

QSet<QString> Settings::launched(const QString& catalog) const {
    QSet<QString> all;
    const QString start = key(catalog, {}, {});
    for (const QString& k : file_.allKeys())
        if (k.startsWith(start) && file_.value(k).toInt() > 0) all += k.mid(start.size()).section('.', 0, 0);
    return all;
}
