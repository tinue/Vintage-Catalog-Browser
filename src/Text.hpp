// Words for the user that several parts need.
#pragma once

#include <QHash>
#include <QLocale>
#include <QStringList>

namespace text {

inline constexpr auto kTitle = "Vintage Program Catalog";   // of the window and its questions

// "de": "German".
inline QString language(const QString& code) {
    const QLocale::Language l = QLocale::codeToLanguage(code);
    return l == QLocale::AnyLanguage ? code : QLocale::languageToString(l);
}
// And back; empty if there is none of this name.
inline QString languageCode(const QString& name) {
    static const QHash<QString, QString> codes = [] {
        QHash<QString, QString> all;
        for (int i = QLocale::C + 1; i <= QLocale::LastLanguage; ++i) {
            const auto l = QLocale::Language(i);
            const QString code = QLocale::languageToCode(l);
            if (code.size() != 2) continue;
            all[code] = code;
            all[QLocale::languageToString(l).toLower()] = code;
        }
        return all;
    }();
    return codes.value(name.trimmed().toLower());
}
inline QString languages(const QStringList& codes, const QString& between) {
    QStringList s;
    for (const QString& c : codes) s += language(c);
    return s.join(between);
}
// "812 bytes", "5.3 KB".
inline QString size(qint64 n) { return n < 1024 ? QString("%1 bytes").arg(n) : QString("%1 KB").arg(double(n) / 1024, 0, 'f', 1); }
inline QString count(qsizetype n, const QString& one, const QString& many) { return QString("%1 %2").arg(n).arg(n == 1 ? one : many); }

// What was selected, as it is pasted into a pocket computer: no line ends around it, no special spaces.
inline QString copied(QString s) {
    s.replace(QChar(QChar::ParagraphSeparator), '\n').replace(QChar(QChar::LineSeparator), '\n').replace(QChar(QChar::Nbsp), ' ');
    while (s.startsWith('\n')) s.remove(0, 1);
    while (s.endsWith('\n')) s.chop(1);
    return s;
}

}  // namespace text
