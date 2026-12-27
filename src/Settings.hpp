// What the browser remembers on this computer: the catalogs, the window's place and how often each program was
// launched. In one file, as the Calc-U products have it, and never in the catalog.
#pragma once

#include <QSet>
#include <QSettings>

class Settings {
public:
    explicit Settings(const QString& file) : file_(file, QSettings::IniFormat) {}
    static QString place();   // of the user's file

    QStringList recent() const;   // catalogs, the last one first
    QString last() const;
    void opened(const QString& catalog);
    void forgetRecent();

    QByteArray geometry() const;
    void setGeometry(const QByteArray& window);

    // By `catalog-id` and the IDs in the catalog, so that they stay when its file moves. No variant: empty.
    int launches(const QString& catalog, const QString& program, const QString& variant) const;
    bool countLaunch(const QString& catalog, const QString& program, const QString& variant);   // false: the file can't be written
    QSet<QString> launched(const QString& catalog) const;   // the IDs of the programs that ever were

    QString path() const { return file_.fileName(); }

private:
    QSettings file_;
};
