// Words for the user that several parts need.
#pragma once

#include <QLocale>
#include <QStringList>

namespace text {

// "de": "German".
inline QString language(const QString& code) {
    const QLocale::Language l = QLocale::codeToLanguage(code);
    return l == QLocale::AnyLanguage ? code : QLocale::languageToString(l);
}
inline QString languages(const QStringList& codes, const QString& between) {
    QStringList s;
    for (const QString& c : codes) s += language(c);
    return s.join(between);
}
// "812 bytes", "5.3 KB".
inline QString size(qint64 n) { return n < 1024 ? QString("%1 bytes").arg(n) : QString("%1 KB").arg(double(n) / 1024, 0, 'f', 1); }
inline QString count(qsizetype n, const QString& one, const QString& many) { return QString("%1 %2").arg(n).arg(n == 1 ? one : many); }

}  // namespace text
