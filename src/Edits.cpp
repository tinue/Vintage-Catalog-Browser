#include "Edits.hpp"

#include <QFileInfo>
#include <QRegularExpression>

#include "Marks.hpp"
#include "TextFile.hpp"

using calcu::formats::YamlNode;
using Type = YamlNode::Type;

namespace {

// ── Values ────────────────────────────────────────────────────────────────

// Whether YAML readers take it for this very text without quotes.
bool plain(const QString& s) {
    static const QRegularExpression word("^(true|false|yes|no|on|off|null|y|n)$", QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression path("^(\\.\\.?/|/|~/)");
    return !s.isEmpty() && (s[0].isLetter() || path.match(s).hasMatch()) && !s.contains(": ") && !s.endsWith(':') && !s.contains(" #") &&
           !word.match(s).hasMatch();
}

bool doubleQuotes(const QString& s) { return !s.contains('"') && !s.contains('\\'); }

struct Cannot {
    QString why;
};

QByteArray scalar(const YamlNode& n, bool inList = false) {
    if (!n.rawLine) return QByteArray::fromStdString(n.scalar);
    static const QRegularExpression separators("[,\\[\\]{}\"']");
    const QString s = QString::fromStdString(n.scalar);
    if (plain(s) && !(inList && s.contains(separators))) return s.toUtf8();
    if (s.contains('\'') && !doubleQuotes(s)) throw Cannot{QString("The catalog can't hold this line: %1").arg(s)};
    const char quote = s.contains('\'') ? '"' : '\'';
    return quote + s.toUtf8() + quote;
}

// The same value, however it is written.
bool same(const YamlNode& a, const YamlNode& b) {
    if (a.type != b.type) return false;
    switch (a.type) {
        case Type::Null: return true;
        case Type::Scalar: {
            std::string s, t, error;
            a.asString(&s, &error);
            b.asString(&t, &error);
            if (s == t) return true;
            long m = 0, n = 0;
            return !a.rawLine && !b.rawLine && a.asInt(&m, &error) && b.asInt(&n, &error) && m == n;
        }
        case Type::Sequence:
            return a.seq.size() == b.seq.size() && std::equal(a.seq.begin(), a.seq.end(), b.seq.begin(), same);
        case Type::Map:
            return a.map.size() == b.map.size() && std::all_of(a.map.begin(), a.map.end(), [&](const auto& kv) {
                const YamlNode* n = b.find(kv.first);
                return n && same(kv.second, *n);
            });
    }
    return false;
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

// The program or variant that a change is for.
const YamlNode* owner(const YamlNode& root, const edits::Change& c) {
    const YamlNode* map = entry(root.find("programs"), c.program);
    return map && !c.variant.isEmpty() ? entry(map->find("variants"), c.variant) : map;
}

// The order in which new keys are put into an entry (catalog-format.md).
const QList<QByteArray>& order(const QStringList& key) {
    static const QList<QByteArray> entry{"id", "name", "tagline", "abstract", "details", "screenshots", "outputs", "instructions", "documents",
        "category", "authors", "language", "source", "rights", "requires", "optional", "presets", "rating", "tested", "known-problem", "launched",
        "work", "load", "variants"};
    static const QList<QByteArray> work = QList<QByteArray>(std::begin(marks::kParts), std::end(marks::kParts)) << "note";
    static const QList<QByteArray> hardware{"machines", "ram", "slot-1-ram", "slot-2-ram", "slot-1", "slot-2", "printer", "interface", "disk-drive", "other"};
    return key.size() == 1 ? entry : key[0] == "work" ? work : hardware;
}

// Sets a key of a mapping, or takes it away.
void assign(YamlNode& map, const QStringList& key, const YamlNode& value) {
    const std::string name = key.last().toStdString();
    const auto at = std::find_if(map.map.begin(), map.map.end(), [&](const auto& kv) { return kv.first == name; });
    if (value.isNull()) {
        if (at != map.map.end()) map.map.erase(at);
    } else if (at != map.map.end()) at->second = value;
    else {
        const auto& all = order(key);
        const auto place = all.indexOf(key.last().toUtf8());
        map.map.insert(std::find_if(map.map.begin(), map.map.end(),
                                    [&](const auto& kv) { return all.indexOf(QByteArray::fromStdString(kv.first)) > place; }),
                       {name, value});
    }
}

// The mapping `old`, or a new one, with one of its keys set or taken away. Null if nothing is left.
YamlNode merged(const YamlNode* old, const QStringList& key, const YamlNode& value) {
    YamlNode whole = old && old->isMap() ? *old : YamlNode();
    whole.type = Type::Map;
    assign(whole, key, value);
    return whole.map.empty() ? YamlNode() : whole;
}

// ── Lines ─────────────────────────────────────────────────────────────────

struct Drawn {
    QByteArray behind;          // the key, in its line
    QList<QByteArray> below;
};

int indent(const QByteArray& line) {
    int at = 0;
    while (at < line.size() && line[at] == ' ') ++at;
    return at;
}

QByteArray keyed(const QByteArray& key, const QByteArray& behind) { return key + ':' + (behind.isEmpty() ? "" : " ") + behind; }

Drawn draw(const YamlNode& v, const QByteArray& key, int column);

// One item of a list, its dash in this column.
QList<QByteArray> item(const YamlNode& v, int dash) {
    if (!v.isMap()) return {QByteArray(dash, ' ') + "- " + scalar(v)};
    QList<QByteArray> l = draw(v, {}, dash).below;
    if (!l.isEmpty()) l[0][dash] = '-';
    return l;
}

// The value of a key that stands in this column.
Drawn draw(const YamlNode& v, const QByteArray& key, int column) {
    const QByteArray space(column + 2, ' ');
    Drawn d;
    switch (v.type) {
        case Type::Null: break;
        case Type::Scalar: {
            const QByteArray s = QByteArray::fromStdString(v.scalar);
            if (!v.rawLine || (key != "abstract" && key != "details" && !s.contains('\n'))) d.behind = scalar(v);
            else {
                d.behind = "|";
                for (const QByteArray& l : s.split('\n')) d.below += l.isEmpty() ? l : space + l;
            }
            break;
        }
        case Type::Sequence:
            if (key != "presets" && std::all_of(v.seq.begin(), v.seq.end(), [](const YamlNode& n) { return n.isScalar(); })) {
                QByteArrayList l;
                for (const YamlNode& n : v.seq) l += scalar(n, true);
                d.behind = '[' + l.join(", ") + ']';
            } else
                for (const YamlNode& n : v.seq) d.below += item(n, column + 2);
            break;
        case Type::Map:
            for (const auto& [name, value] : v.map) {
                const QByteArray k = QByteArray::fromStdString(name);
                const Drawn in = draw(value, k, column + 2);
                d.below += space + keyed(k, in.behind);
                d.below += in.below;
            }
            break;
    }
    return d;
}

// The lines of the file. Numbers count from 1, as those of the nodes.
class Text {
public:
    explicit Text(const QByteArray& text) : lines_(text.split('\n')), cr_(lines_[0].endsWith('\r')) {}
    QByteArray joined() const { return lines_.join('\n'); }

    // Sets a key of this mapping. One that is there keeps its place and the comment behind it.
    void put(const YamlNode& map, const QStringList& path, const YamlNode& value) {
        const QByteArray key = path.last().toUtf8();
        if (const int at = lineOf(map, key)) {
            if (value.isNull()) {
                if (startsItem(at)) throw Cannot{QString("\"%1\" is the first key of its entry.").arg(path.last())};
                lines_.remove(at - 1, last(map, key) - at + 1);
            } else replace(map, key, value);
            return;
        }
        if (value.isNull()) return;
        const auto& all = order(path);
        const qsizetype place = all.indexOf(key);
        int before = 0, own = 0;   // the topmost of the keys that follow it, whatever their order in this file
        for (qsizetype i = place + 1; i < all.size(); ++i)
            if (const int at = lineOf(map, all[i]); at && !startsItem(at) && (!before || at < before)) {
                before = at;
                own = column(at, all[i]);
            }
        if (before) return insert(above(before), own, key, value);
        for (qsizetype i = place - 1; i >= 0; --i)
            if (const int at = lineOf(map, all[i])) return insert(last(map, all[i]) + 1, column(at, all[i]), key, value);
        throw Cannot{QString("There is no place for \"%1\".").arg(path.last())};
    }

private:
    // The column of the key that starts in this line, also after a "- ". -1: another key is before it.
    int column(int line, const QByteArray& key) const {
        const QByteArray& l = lines_[line - 1];
        int at = 0;
        while (at < l.size() && (l[at] == ' ' || l[at] == '-')) ++at;
        return l.mid(at).startsWith(key + ':') ? at : -1;
    }
    bool startsItem(int line) const { return lines_[line - 1].trimmed().startsWith('-'); }
    int indent(int line) const { return ::indent(lines_[line - 1]); }
    // Where a line goes that is to stand before this one: before its comments too.
    int above(int line) const {
        while (line > 1 && lines_[line - 2].trimmed().startsWith('#')) --line;
        return line;
    }
    // The line of a key; 0 if it is not there.
    int lineOf(const YamlNode& map, const QByteArray& key) const {
        const YamlNode* n = map.find(key.toStdString());
        if (!n) return 0;
        if (!n->keyLine || column(n->keyLine, key) < 0)
            throw Cannot{QString("\"%1\" does not stand in a line of its own.").arg(QString::fromUtf8(key))};
        return n->keyLine;
    }
    // The last line of a key's value.
    int last(const YamlNode& map, const QByteArray& key) const {
        const YamlNode& n = *map.find(key.toStdString());
        const int at = n.keyLine, own = column(at, key);
        int end = at;
        for (int i = at + 1; i <= lines_.size(); ++i) {
            const QByteArray l = lines_[i - 1].trimmed();
            const bool comment = l.startsWith('#') && !(n.isScalar() && n.rawLine);   // in a text it is none
            if (l.isEmpty() || comment) continue;
            if (indent(i) <= own) break;
            end = i;
        }
        return end;
    }
    QList<QByteArray> ended(QList<QByteArray> l) const {
        if (cr_)
            for (QByteArray& x : l) x += '\r';
        return l;
    }
    void insertLines(int line, const QList<QByteArray>& l) {
        for (qsizetype i = 0; i < l.size(); ++i) lines_.insert(line - 1 + i, l[i]);
    }
    void insert(int line, int column, const QByteArray& key, const YamlNode& value) {
        const Drawn d = draw(value, key, column);
        const QByteArray first = QByteArray(column, ' ') + keyed(key, d.behind);
        insertLines(line, ended(QList<QByteArray>{first} + d.below));
    }

    void replace(const YamlNode& map, const QByteArray& key, const YamlNode& value) {
        const YamlNode& old = *map.find(key.toStdString());
        const int at = old.keyLine, end = last(map, key), own = column(at, key);
        QByteArray behind;
        QList<QByteArray> below;
        const bool inLines = old.isSeq() && !old.seq.empty() && old.seq[0].line > at && startsItem(old.seq[0].line);
        if (inLines && value.isSeq()) below = items(old, at, end, value);
        else {
            const Drawn d = draw(value, key, own);
            behind = d.behind;
            below = ended(d.below);
        }
        QByteArray& l = lines_[at - 1];
        QByteArray read = QByteArray::fromStdString(calcu::formats::yaml_detail::stripComment(l.toStdString()));
        while (!read.isEmpty() && (read.endsWith(' ') || read.endsWith('\r'))) read.chop(1);
        l = l.left(own) + keyed(key, behind) + l.mid(read.size());
        lines_.remove(at, end - at);
        insertLines(at + 1, below);
    }
    // The lines of a list. An item that was there keeps its lines, with the comments above it.
    QList<QByteArray> items(const YamlNode& old, int key, int end, const YamlNode& value) const {
        QList<int> starts;
        for (const YamlNode& n : old.seq) starts += qMax(key + 1, above(n.line));
        starts += end + 1;
        QList<bool> used(qsizetype(old.seq.size()), false);
        QList<QByteArray> l;
        for (const YamlNode& n : value.seq) {
            qsizetype i = 0;
            while (i < used.size() && (used[i] || !same(old.seq[size_t(i)], n))) ++i;
            if (i == used.size()) l += ended(item(n, indent(old.seq[0].line)));
            else {
                used[i] = true;
                l += lines_.mid(starts[i] - 1, starts[i + 1] - starts[i]);
            }
        }
        return l;
    }

    QList<QByteArray> lines_;
    bool cr_;
};

bool parse(const QByteArray& text, YamlNode* root) {
    std::string why;
    *root = {};
    return calcu::formats::parseYaml(text.toStdString(), root, &why);
}

// `root`: the text, parsed.
QByteArray applied(const QByteArray& text, const YamlNode& root, const edits::Change& c) {
    const YamlNode* map = owner(root, c);
    if (!map) throw Cannot{"The program was not found in the catalog file."};
    const YamlNode* old = map->find(c.key[0].toStdString());
    // { launch: ok }: once it is changed, in lines
    const bool inLines = old && old->isMap() && !old->map.empty() && old->map.front().second.keyLine;
    Text t(text);
    if (c.key.size() == 2) {
        if (inLines && !(c.value.isNull() && old->map.size() == 1 && old->find(c.key[1].toStdString()))) t.put(*old, c.key, c.value);
        else t.put(*map, {c.key[0]}, merged(old, c.key, c.value));
        return t.joined();
    }
    if (old ? same(*old, c.value) : c.value.isNull()) return text;
    if (inLines && c.value.isMap()) {   // key by key: the others keep their lines
        QByteArray now = text;
        const auto change = [&](const std::string& key, const YamlNode& value) {
            YamlNode then;
            parse(now, &then);
            now = applied(now, then, {c.program, c.variant, {c.key[0], QString::fromStdString(key)}, value});
        };
        for (const auto& [key, value] : c.value.map)
            if (const YamlNode* n = old->find(key); !n || !same(*n, value)) change(key, value);
        for (const auto& [key, value] : old->map)
            if (!c.value.has(key)) change(key, {});
        return now;
    }
    t.put(*map, c.key, c.value);
    return t.joined();
}

// The same change in the values.
void assign(YamlNode& root, const edits::Change& c) {
    YamlNode* map = const_cast<YamlNode*>(owner(root, c));
    if (!map) return;
    if (c.key.size() == 1) return assign(*map, c.key, c.value);
    assign(*map, {c.key[0]}, merged(map->find(c.key[0].toStdString()), c.key, c.value));
}

YamlNode scalarNode(const QString& s, bool text) {
    YamlNode n;
    if (s.isEmpty()) return n;
    n.type = Type::Scalar;
    n.scalar = s.toStdString();
    n.rawLine = text;
    return n;
}

void add(YamlNode& map, const char* key, const YamlNode& value) {
    map.type = Type::Map;
    if (!value.isNull()) map.map.emplace_back(key, value);
}

}  // namespace

namespace edits {

QString line(const QString& typed) {
    QString s = typed;
    for (QChar& c : s)
        if (!c.isPrint() && !c.isSurrogate()) c = ' ';
    s = s.simplified();
    if (!s.isEmpty() && !plain(s) && s.contains('\'') && !doubleQuotes(s)) s.replace('\'', QChar(0x2019));
    return s;
}

bool writable(const QString& s) {
    return !s.isEmpty() && s == s.trimmed() && std::all_of(s.begin(), s.end(), [](QChar c) { return c.isPrint() || c.isSurrogate(); }) &&
           (plain(s) || !s.contains('\'') || doubleQuotes(s));
}

Value text(const QString& s) { return scalarNode(line(s), true); }

Value verbatim(const QString& s) {
    if (!s.contains('\n')) return scalarNode(s, true);
    QStringList l = s.split('\n');
    for (QString& x : l) {
        x.replace('\t', "    ");
        x.removeIf([](QChar c) { return !c.isPrint() && !c.isSurrogate(); });
        if (x.trimmed().isEmpty()) x.clear();
    }
    return scalarNode(l.join('\n').trimmed(), true);
}

Value number(qint64 n) { return scalarNode(QString::number(n), false); }

Value list(const QStringList& l) {
    Value v;
    for (const QString& s : l)
        if (const Value n = verbatim(s); !n.isNull()) {
            v.type = Type::Sequence;
            v.seq.push_back(n);
        }
    return v;
}

Value hardware(const Hardware& h) {
    Value v;
    const auto kb = [](int n) { return n ? number(n) : Value(); };
    add(v, "machines", list(h.machines));
    add(v, "ram", kb(h.ram));
    add(v, "slot-1-ram", kb(h.slot1Ram));
    add(v, "slot-2-ram", kb(h.slot2Ram));
    add(v, "slot-1", list(h.slot1));
    add(v, "slot-2", list(h.slot2));
    add(v, "printer", list(h.printer));
    add(v, "interface", list(h.interface));
    add(v, "disk-drive", list(h.diskDrive));
    add(v, "other", text(h.other));
    return v.map.empty() ? Value() : v;
}

Value steps(const QList<Step>& l) {
    Value all;
    for (const Step& s : l) {
        Value v;
        add(v, Step::kKeys[s.kind], s.kind == Step::Note ? text(s.text) : verbatim(s.text));
        if (s.address) add(v, "address", scalarNode(hex(s.address), false));
        if (s.start) add(v, "start", scalarNode(hex(s.start), false));
        add(v, "mode", verbatim(s.mode));
        add(v, "as", verbatim(s.as));
        for (const auto& [key, value] : s.modules()) add(v, key, verbatim(value));
        Value defines;
        for (const auto& [name, value] : s.defines) add(defines, name.toUtf8(), number(value));
        add(v, "defines", defines);
        all.type = Type::Sequence;
        all.seq.push_back(v);
    }
    return all;
}

Value documents(const QList<Document>& l) {
    Value all;
    for (const Document& d : l) {
        Value v;
        add(v, "file", verbatim(d.file));
        add(v, "url", verbatim(d.url));
        add(v, "title", text(d.title));
        add(v, "language", list(d.language));
        all.type = Type::Sequence;
        all.seq.push_back(v);
    }
    return all;
}

Value pictures(const QList<Picture>& l) {
    Value all;
    for (const Picture& p : l) {
        Value v;
        add(v, "file", verbatim(p.file));
        add(v, "caption", text(p.caption));
        all.type = Type::Sequence;
        all.seq.push_back(v);
    }
    return all;
}

bool edit(const QByteArray& before, const QString& file, const Changes& changes, QByteArray* out, Catalog* result, QString* error) {
    YamlNode expected, now;
    if (!Catalog::parse(before, file, result, error, &expected)) {
        *error = "The catalog file has an error, " + *error + '.';
        return false;
    }
    *out = before;
    try {
        static const Cannot gone{"The catalog file no longer has this program."};
        const auto all = changes(*result);
        if (!all) throw gone;
        for (qsizetype i = 0; i < all->size(); ++i) {
            const Change& c = all->at(i);
            if (!owner(expected, c)) throw gone;
            if (i) parse(*out, &now);   // the lines have moved
            *out = applied(*out, i ? now : expected, c);
            assign(expected, c);
        }
    } catch (const Cannot& e) {
        *error = e.why;
        return false;
    }
    const bool good = Catalog::parse(*out, file, result, error, &now);
    if (!same(expected, now)) {
        *error = "The catalog file is laid out in a way this program can't change.";
        return false;
    }
    if (good) return true;
    *error = "With these changes the catalog would have an error, " + *error + '.';
    return false;
}

bool edit(const QByteArray& before, const QString& file, const QList<Change>& changes, QByteArray* out, Catalog* result, QString* error) {
    return edit(before, file, [&](const Catalog&) { return std::optional(changes); }, out, result, error);
}

QByteArray entryText(const QByteArray& text, const QString& program, int* firstLine) {
    YamlNode root;
    const YamlNode* n = parse(text, &root) ? entry(root.find("programs"), program) : nullptr;
    if (!n || !n->line) return {};
    const QList<QByteArray> lines = text.split('\n');
    const qsizetype first = n->line - 1;
    const int own = indent(lines[first]);
    qsizetype end = first + 1;   // behind the last line that belongs to it
    for (qsizetype i = first + 1; i < lines.size(); ++i) {
        if (lines[i].trimmed().isEmpty()) continue;
        if (indent(lines[i]) <= own) break;
        end = i + 1;
    }
    *firstLine = int(first) + 1;
    return lines.mid(first, end - first).join('\n') + '\n';
}

bool save(const QString& file, const Changes& changes, Catalog* result, QString* error) {
    const auto before = files::read(file);
    if (!before) {
        *error = "The catalog file can't be read.";
        return false;
    }
    QByteArray after;
    if (!edit(*before, file, changes, &after, result, error)) return false;
    if (after == *before || files::write(file, after)) return true;
    *error = "The catalog file can't be written.";
    return false;
}

bool save(const QString& file, const QList<Change>& changes, Catalog* result, QString* error) {
    return save(file, [&](const Catalog&) { return std::optional(changes); }, result, error);
}

bool untouched(const QByteArray& before, const QByteArray& now, const QList<Change>& changes) {
    if (before == now) return true;
    YamlNode a, b;
    if (!parse(before, &a) || !parse(now, &b)) return false;
    return std::all_of(changes.begin(), changes.end(), [&](const Change& c) {
        const YamlNode *x = owner(a, c), *y = owner(b, c);
        if (!x || !y) return false;
        const std::string key = c.key[0].toStdString();
        const YamlNode *m = x->find(key), *n = y->find(key);
        return m && n ? same(*m, *n) : !m && !n;
    });
}

// ── What the forms show, and back ─────────────────────────────────────────

namespace {

// The paragraphs, code between fences in one piece.
QStringList blocks(const QString& markdown) {
    QStringList all, now;
    bool code = false;
    for (const QString& l : markdown.trimmed().split('\n')) {
        if (l.trimmed().isEmpty() && !code) {
            if (!now.isEmpty()) all += now.join('\n');
            now.clear();
            continue;
        }
        if (l.trimmed().startsWith("```")) code = !code;
        now += l;
    }
    if (!now.isEmpty()) all += now.join('\n');
    return all;
}

// Whether something else than plain text starts here, if it stands first in a line.
bool startsMarkup(const QString& s) {
    static const QRegularExpression markup("^\\s*([-*+](\\s|$)|\\d+[.)](\\s|$)|[|>#]|```|---|===)");
    return markup.match(s).hasMatch();
}

bool isParagraph(const QString& block) {
    const QStringList lines = block.split('\n');
    return std::none_of(lines.begin(), lines.end(), [](const QString& l) {
        return startsMarkup(l) || l.startsWith("    ") || l.endsWith("  ") || l.endsWith('\\');   // the last two: a line end that counts
    });
}

}  // namespace

QString joined(const QString& markdown) {
    QStringList all = blocks(markdown);
    for (QString& b : all)
        if (isParagraph(b)) b = b.simplified();
    return all.join("\n\n");
}

QString wrapped(const QString& markdown, int width) {
    QStringList all = blocks(markdown);
    for (QString& b : all) {
        if (!isParagraph(b)) continue;
        QStringList lines;
        for (const QString& word : b.simplified().split(' ')) {
            const bool fits = !lines.isEmpty() && lines.last().size() + 1 + word.size() <= width;
            if (fits || (!lines.isEmpty() && startsMarkup(word))) lines.last() += ' ' + word;
            else lines += word;
        }
        b = lines.join('\n');
    }
    return all.join("\n\n");
}

Value prose(const QString& markdown, bool ofVariant) {
    static constexpr int kWidth = 120;
    return verbatim(wrapped(markdown, kWidth - (ofVariant ? 10 : 6)));   // without its indent
}

const QStringList kMachines{"PC-1500", "PC-1500A", "PC-1500D", "PC-1501", "PC-1600", "PC-1245", "PC-1250", "PC-1250A", "PC-1251",
    "PC-1252", "PC-1253", "PC-1255", "PC-1260", "PC-1261", "PC-1262", "PC-1350", "PC-1350J", "PC-1360", "PC-1360K", "PC-1365",
    "PC-1365K", "PC-1401", "PC-1402", "PC-1403", "PC-1403H", "PC-1421", "PC-1425", "PC-1450", "PC-1460", "PC-1475", "PC-2500",
    "EL-5500II", "EL-5500III", "EL-5510", "EL-5520"};

QStringList split(const QString& names) {
    QStringList all;
    for (const QString& s : names.split(','))
        if (const QString t = line(s); !t.isEmpty()) all += t;
    return all;
}

static const QRegularExpression kKb("^\\s*(\\d{1,6})\\s*KB\\s*$", QRegularExpression::CaseInsensitiveOption);

QStringList fields(const Hardware& h) {
    const auto slot = [](const QStringList& modules, int ram) {
        return (modules + (ram ? QStringList{QString("%1 KB").arg(ram)} : QStringList())).join(", ");
    };
    return {h.ram ? QString::number(h.ram) : QString(), slot(h.slot1, h.slot1Ram), slot(h.slot2, h.slot2Ram), h.printer.join(", "),
            h.interface.join(", "), h.diskDrive.join(", "), h.other};
}

bool isMemory(const QString& field) {
    static const QRegularExpression memory("^\\s*0*[1-9]\\d{0,5}\\s*(KB)?\\s*$", QRegularExpression::CaseInsensitiveOption);
    return memory.match(field).hasMatch();
}

Hardware hardware(const QStringList& f) {
    const auto slot = [](const QString& typed, QStringList* modules, int* ram) {
        for (const QString& s : split(typed))
            if (const auto m = kKb.match(s); m.hasMatch()) *ram = m.captured(1).toInt();
            else *modules += s;
    };
    Hardware h;
    if (isMemory(f[0])) h.ram = QString(f[0]).remove("KB", Qt::CaseInsensitive).trimmed().toInt();
    slot(f[1], &h.slot1, &h.slot1Ram);
    slot(f[2], &h.slot2, &h.slot2Ram);
    h.printer = split(f[3]);
    h.interface = split(f[4]);
    h.diskDrive = split(f[5]);
    h.other = line(f[6]);
    return h;
}

std::optional<quint32> address(const QString& typed) {
    static const QRegularExpression number("^(?:0x|&|\\$)?([0-9a-f]{1,6})$", QRegularExpression::CaseInsensitiveOption);
    const auto m = number.match(typed.trimmed());
    return m.hasMatch() ? std::optional(m.captured(1).toUInt(nullptr, 16)) : std::nullopt;
}

QString hex(std::optional<quint32> a) { return a ? "0x" + QString::number(*a, 16).toUpper() : QString(); }

std::optional<QList<QPair<QString, qint64>>> defines(const QString& typed) {
    static const QRegularExpression one("^([A-Za-z_][A-Za-z0-9_]*)\\s*=\\s*(0x[0-9a-f]{1,8}|\\d{1,9})$", QRegularExpression::CaseInsensitiveOption);
    QList<QPair<QString, qint64>> all;
    for (const QString& s : split(typed)) {
        const auto m = one.match(s);
        if (!m.hasMatch()) return {};
        const QString n = m.captured(2);
        all.append({m.captured(1), n.startsWith("0x", Qt::CaseInsensitive) ? n.mid(2).toLongLong(nullptr, 16) : n.toLongLong()});
    }
    return all;
}

QString shown(const QList<QPair<QString, qint64>>& defines) {
    QStringList l;
    for (const auto& [name, value] : defines) l += QString("%1=%2").arg(name).arg(value);
    return l.join(", ");
}

std::optional<Step::Kind> kindOf(const QString& file) {
    static const QRegularExpression code("^(bin|\\w*ml)$");
    const QString s = QFileInfo(file).suffix().toLower();
    if (s == "asm") return Step::Assembly;
    if (s == "bas" || s == "bbin" || s == "bbas") return Step::Basic;
    if (code.match(s).hasMatch()) return Step::MachineCode;
    return {};
}

bool isUrl(const QString& s) {
    static const QRegularExpression url("^https?://[^\\s/]+\\.\\S+$", QRegularExpression::CaseInsensitiveOption);
    return url.match(s).hasMatch();
}

bool isPaper(const QString& file) {
    static const QStringList allowed{"pdf", "md", "txt", "png", "jpg", "jpeg"};   // §6.1
    return allowed.contains(QFileInfo(file).suffix().toLower());
}

}  // namespace edits
