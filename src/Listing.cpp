#include "Listing.hpp"

#include <QRegularExpression>

bool Listing::is(const QByteArray& file) {
    const QByteArray start = (file.startsWith("\xef\xbb\xbf") ? file.mid(3) : file).trimmed();
    return !start.isEmpty() && start[0] >= '0' && start[0] <= '9' && !file.contains('\0');
}

QList<Listing::Part> Listing::parts(const QString& text) {
    // Longer words before those they start with.
    static const QRegularExpression keyword(
        "\\G(?:RESTORE|RETURN|GCURSOR|GPRINT|RANDOM|LPRINT|CURSOR|INKEY\\$|RIGHT\\$|LEFT\\$|PRESET|CLEAR|GOSUB|INPUT|POINT|"
        "PRINT|PAUSE|USING|WAIT|WIDTH|COLOR|TITLE|GRAPH|LLINE|RLINE|SORGN|LCURSOR|GLCURSOR|ROTATE|CSIZE|TEXT|CIRCLE|PAINT|"
        "ERASE|THEN|ELSE|NEXT|STEP|GOTO|POKE|PEEK|CALL|DATA|READ|BEEP|LINE|PSET|TIME|DATE|LOAD|SAVE|OPEN|CLOSE|CHR\\$|STR\\$|"
        "MID\\$|HEX\\$|KEY\\$|LET|FOR|DIM|CLS|END|REM|AND|NOT|INT|RND|ASC|LEN|VAL|ABS|SIN|COS|TAN|SQR|SGN|XOR|MODE|ARUN|RUN|"
        "NEW|TAB|DEG|RAD|STOP|LF|IF|TO|ON|OR|PI)");
    static const QRegularExpression number("\\G\\d+"), word("\\G(?:&[0-9A-F]+|[A-Z]\\$?)");
    QList<Part> all;
    bool jump = false;   // after GOTO and the like, over commas
    for (qsizetype i = 0; i < text.size();) {
        const QChar c = text[i];
        if (c == '\'') {
            all.append({int(i), int(text.size() - i), Remark});
            break;
        }
        if (c == '"') {
            const qsizetype e = text.indexOf('"', i + 1), n = (e < 0 ? text.size() : e + 1) - i;
            all.append({int(i), int(n), String});
            i += n;
            jump = false;
            continue;
        }
        if (const auto m = keyword.match(text, i); m.hasMatch()) {
            const QString k = m.captured();
            if (k == "REM") {
                all.append({int(i), int(text.size() - i), Remark});
                break;
            }
            all.append({int(i), int(k.size()), Keyword});
            i += k.size();
            jump = k == "GOTO" || k == "GOSUB" || k == "THEN" || k == "ELSE" || k == "RESTORE";
            continue;
        }
        if (jump)
            if (const auto m = number.match(text, i); m.hasMatch()) {
                all.append({int(i), int(m.capturedLength()), Jump});
                i += m.capturedLength();
                continue;
            }
        if (!c.isSpace() && c != ',') jump = false;
        const auto m = word.match(text, i);
        i += m.hasMatch() ? m.capturedLength() : 1;
    }
    return all;
}

// The lines counted. `remark`: where in a line the remark starts, or -1.
static Listing counted(QString text, int first, int (*remark)(const QString&)) {
    Listing l;
    if (text.endsWith('\n')) text.chop(1);
    for (const QString& s : text.split('\n')) {
        Listing::Line line{QString::number(l.lines.size() + first), s, {}};
        if (const int at = remark(s); at >= 0) line.parts.append({at, int(s.size()) - at, Listing::Remark});
        l.lines.append(line);
    }
    return l;
}

Listing Listing::assembly(const QString& text) {
    return counted(text, 1, [](const QString& s) {
        QChar quote;
        for (int i = 0; i < s.size(); ++i) {
            const QChar c = s[i];
            if (!quote.isNull()) {
                if (c == quote) quote = {};
            } else if (c == '"' || (c == '\'' && s.indexOf('\'', i + 1) == i + 2)) quote = c;   // AF' is a register
            else if (c == ';') return i;
        }
        return -1;
    });
}

Listing Listing::yaml(const QString& text, int firstLine) {
    return counted(text, firstLine, [](const QString& s) {
        QChar quote;
        for (int i = 0; i < s.size(); ++i) {
            const QChar c = s[i], before = i ? s[i - 1] : QChar(' ');
            if (!quote.isNull()) {
                if (c == quote) quote = {};
            } else if ((c == '"' || c == '\'') && (before.isSpace() || before == '[' || before == '{' || before == ',')) quote = c;
            else if (c == '#' && before.isSpace()) return i;
        }
        return -1;
    });
}

Listing Listing::plain(const QString& text) {
    return counted(text, 1, [](const QString&) { return -1; });
}

Listing Listing::basic(const QString& text) {
    Listing l;
    static const QRegularExpression numbered("^\\s*(\\d+)\\s?(.*)$");
    // Without the end of file of CP/M and the PC-1600, wherever it stands
    for (const QString& s : QString(text).remove(QChar(0x1a)).split('\n')) {
        if (s.trimmed().isEmpty()) continue;
        const auto m = numbered.match(s);
        Line line{m.captured(1), m.hasMatch() ? m.captured(2) : s, {}};
        line.parts = parts(line.text);
        l.lines.append(line);
    }
    return l;
}
