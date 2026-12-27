#include "Marks.hpp"

#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <climits>

#include "../vendor/Yaml.hpp"

using calcu::formats::YamlNode;

namespace {

// Whether YAML readers take it for this very text without quotes.
bool plain(const QString& s) {
    static const QRegularExpression word("^(true|false|yes|no|on|off|null|y|n)$", QRegularExpression::CaseInsensitiveOption);
    return s[0].isLetter() && !s.contains(": ") && !s.endsWith(':') && !s.contains(" #") && !word.match(s).hasMatch();
}

bool doubleQuotes(const QString& s) { return !s.contains('"') && !s.contains('\\'); }

QByteArray scalar(const QString& s) {
    if (plain(s)) return s.toUtf8();
    const char quote = s.contains('\'') ? '"' : '\'';
    return quote + s.toUtf8() + quote;
}

const YamlNode* entry(const YamlNode* list, const QString& id) {
    if (list && list->isSeq())
        for (const YamlNode& n : list->seq)
            if (const YamlNode* i = n.find("id"); i && i->isScalar()) {
                std::string s, error;
                if (i->asString(&s, &error) && QString::fromStdString(s) == id) return &n;
            }
    return nullptr;
}

// The lines of the file. Numbers count from 1, as those of the nodes.
class Text {
public:
    explicit Text(const QByteArray& text) : lines_(text.split('\n')), cr_(lines_[0].endsWith('\r')) {}
    QByteArray joined() const { return lines_.join('\n'); }
    // The column of the key that starts in this line, also after a "- ". -1: another key is before it.
    int column(int line, const char* key) const {
        const QByteArray& l = lines_[line - 1];
        int at = 0;
        while (at < l.size() && (l[at] == ' ' || l[at] == '-')) ++at;
        return l.mid(at).startsWith(QByteArray(key) + ':') ? at : -1;
    }
    bool startsItem(int line) const { return lines_[line - 1].trimmed().startsWith('-'); }
    void insert(int line, int column, const QByteArray& text) {
        lines_.insert(line - 1, QByteArray(column, ' ') + text + (cr_ ? "\r" : ""));
    }
    void remove(int line) { lines_.removeAt(line - 1); }
    // The value behind the key; a comment behind it stays.
    void replace(int line, const char* key, const QByteArray& value) {
        QByteArray& l = lines_[line - 1];
        const qsizetype from = column(line, key) + qstrlen(key) + 1;
        QByteArray read = QByteArray::fromStdString(calcu::formats::yaml_detail::stripComment(l.toStdString()));
        while (!read.isEmpty() && (read.endsWith(' ') || read.endsWith('\r'))) read.chop(1);
        l = l.left(from) + (value.isEmpty() ? "" : " ") + value + l.mid(read.size());
    }
    // Where a line goes that is to stand before this one: before its comments too.
    int above(int line) const {
        while (line > 1 && lines_[line - 2].trimmed().startsWith('#')) --line;
        return line;
    }

private:
    QList<QByteArray> lines_;
    bool cr_;
};

struct Cannot {
    QString why;
};

// The line of a key; 0 if it is not there.
int lineOf(const Text& t, const YamlNode& map, const char* key) {
    const YamlNode* n = map.find(key);
    if (!n) return 0;
    if (!n->keyLine || t.column(n->keyLine, key) < 0) throw Cannot{QString("\"%1\" does not stand in a line of its own.").arg(key)};
    return n->keyLine;
}

// Sets a key of a program or variant. A new one goes before the first of `before` that is there.
void set(Text& t, const YamlNode& map, const char* key, const QByteArray& value, std::initializer_list<const char*> before) {
    if (const int at = lineOf(t, map, key)) {
        if (!value.isEmpty()) t.replace(at, key, value);
        else if (t.startsItem(at)) throw Cannot{QString("\"%1\" is the first key of its entry.").arg(key)};
        else t.remove(at);
        return;
    }
    if (value.isEmpty()) return;
    for (const char* b : before)
        if (const int at = lineOf(t, map, b); at && !t.startsItem(at)) {
            t.insert(t.above(at), t.column(at, b), QByteArray(key) + ": " + value);
            return;
        }
    throw Cannot{QString("There is no place for \"%1\".").arg(key)};
}

// Sets a key of `work`.
void setWork(Text& t, const YamlNode& map, const char* key, const QByteArray& value) {
    static constexpr const char* order[] = {marks::kParts[0], marks::kParts[1], marks::kParts[2], marks::kParts[3], "note"};
    const YamlNode* work = map.find("work");
    if (!work) {
        if (value.isEmpty()) return;
        const int load = lineOf(t, map, "load");
        if (!load || t.startsItem(load)) throw Cannot{"There is no place for \"work\"."};
        const int at = t.above(load), column = t.column(load, "load");
        t.insert(at, column, "work:");
        t.insert(at + 1, column + 2, QByteArray(key) + ": " + value);
        return;
    }
    const int at = lineOf(t, map, "work");
    if (!work->isMap() || work->map.empty()) throw Cannot{"\"work\" has no keys."};
    if (!work->map.front().second.keyLine) {   // { launch: ok }: from now on in lines
        QList<QByteArray> lines;
        for (const char* k : order) {
            const YamlNode* n = work->find(k);
            const QByteArray v = !qstrcmp(k, key) ? value : n ? QByteArray::fromStdString(n->scalar) : QByteArray();
            if (!v.isEmpty()) lines += QByteArray(k) + ": " + v;
        }
        if (lines.isEmpty()) return set(t, map, "work", {}, {});
        t.replace(at, "work", {});
        const int column = t.column(at, "work") + 2;
        for (qsizetype i = 0; i < lines.size(); ++i) t.insert(at + 1 + int(i), column, lines[i]);
        return;
    }
    if (const int own = lineOf(t, *work, key)) {
        if (!value.isEmpty()) return t.replace(own, key, value);
        t.remove(own);
        if (work->map.size() == 1) set(t, map, "work", {}, {});   // it stands above, its line is the same
        return;
    }
    if (value.isEmpty()) return;
    bool after = false;
    int last = 0, column = 0;
    for (const char* k : order) {
        if (!qstrcmp(k, key)) {
            after = true;
            continue;
        }
        const int l = lineOf(t, *work, k);
        if (!l) continue;
        if (after) return t.insert(t.above(l) > at ? t.above(l) : l, t.column(l, k), QByteArray(key) + ": " + value);
        if (l > last) last = l, column = t.column(l, k);
    }
    t.insert(last + 1, column, QByteArray(key) + ": " + value);
}

}  // namespace

QString marks::line(const QString& typed) {
    QString s = typed;
    for (QChar& c : s)
        if (!c.isPrint() && !c.isSurrogate()) c = ' ';
    s = s.simplified();
    if (!s.isEmpty() && !plain(s) && s.contains('\'') && !doubleQuotes(s)) s.replace('\'', QChar(0x2019));
    return s;
}

bool marks::apply(Catalog& catalog, const Change& c) {
    for (Program& p : catalog.programs) {
        if (p.id != c.program) continue;
        if (c.what == Change::Rating) {
            p.rating = c.stars;
            return true;
        }
        for (Variant& v : p.variants) {
            if (v.id != c.variant) continue;
            if (c.what == Change::Launch) v.launched += v.launched < INT_MAX;
            else if (c.what == Change::State) v.work.parts[c.part] = c.state;
            else v.work.note = c.note;
            return true;
        }
    }
    return false;
}

bool marks::edit(const QByteArray& text, const QString& file, const Change& c, QByteArray* out, Catalog* result, QString* error) {
    Catalog expected;
    if (!Catalog::parse(text, file, &expected, error)) {
        *error = "The catalog file has an error, " + *error + '.';
        return false;
    }
    if (!apply(expected, c)) {
        *error = "The catalog file no longer has this program.";
        return false;
    }
    YamlNode root;
    std::string why;
    calcu::formats::parseYaml(text.toStdString(), &root, &why);
    const YamlNode* map = entry(root.find("programs"), c.program);
    if (map && c.what != Change::Rating && !c.variant.isEmpty()) map = entry(map->find("variants"), c.variant);
    Text t(text);
    try {
        if (!map) throw Cannot{"The program was not found in the catalog file."};
        switch (c.what) {
            case Change::Rating:
                set(t, *map, "rating", c.stars ? QByteArray::number(c.stars) : QByteArray(),
                    {"tested", "known-problem", "launched", "work", "load", "variants"});
                break;
            case Change::Launch: {
                const Program* p = expected.find(c.program);
                for (const Variant& v : p->variants)
                    if (v.id == c.variant) set(t, *map, "launched", QByteArray::number(v.launched), {"work", "load"});
                break;
            }
            case Change::State:
                setWork(t, *map, kParts[c.part], c.state ? kStates[c.state - 1].toUtf8() : QByteArray());
                break;
            case Change::Note:
                setWork(t, *map, "note", c.note.isEmpty() ? QByteArray() : scalar(c.note));
                break;
        }
    } catch (const Cannot& e) {
        *error = e.why;
        return false;
    }
    *out = t.joined();
    if (!Catalog::parse(*out, file, result, error) || *result != expected) {
        *error = "The catalog file is laid out in a way this program can't change.";
        return false;
    }
    return true;
}

bool marks::save(const QString& file, const Change& change, Catalog* result, QString* error) {
    QFile now(file);
    if (!now.open(QIODevice::ReadOnly)) {
        *error = "The catalog file can't be read.";
        return false;
    }
    const QByteArray before = now.readAll();
    now.close();
    QByteArray after;
    if (!edit(before, file, change, &after, result, error)) return false;
    if (after == before) return true;
    QSaveFile f(file);
    f.setDirectWriteFallback(true);   // a folder where no other file can be made
    if (f.open(QIODevice::WriteOnly) && f.write(after) == after.size() && f.commit()) return true;
    *error = "The catalog file can't be written.";
    return false;
}
