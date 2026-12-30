#include "Catalog.hpp"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <climits>

#include "Format.hpp"
#include "Paths.hpp"
#include "../vendor/Yaml.hpp"

using calcu::formats::YamlNode;

bool Hardware::bare() const { return phrases().isEmpty() && other.isEmpty(); }

QStringList Hardware::phrases() const {
    QStringList s;
    if (ram) s += QString("%1 KB RAM in total").arg(ram);
    if (slot1Ram) s += QString("%1 KB RAM in slot 1").arg(slot1Ram);
    if (slot2Ram) s += QString("%1 KB RAM in slot 2").arg(slot2Ram);
    const bool calculators = std::all_of(machines.begin(), machines.end(), format::isCalculator) && !machines.isEmpty();
    if (!slot1.isEmpty()) s += slot1.join(" or ") + (calculators ? " module" : " in slot 1");
    if (!slot2.isEmpty()) s += slot2.join(" or ") + " in slot 2";
    for (const QStringList& l : {printer, interface, diskDrive})
        if (!l.isEmpty()) s += l.join(" or ");
    return s;
}

QList<int> Program::variantsFor(const QString& machine) const {
    QList<int> all, fitting;
    for (int i = 0; i < variants.size(); ++i) {
        all += i;
        if (machine.isEmpty() || variants[i].runsOn(machine)) fitting += i;
    }
    return fitting.isEmpty() ? all : fitting;
}

QList<Picture> Program::pictures(const Variant& v) const { return v.screenshots + screenshots + v.outputs + outputs; }

QStringList Variant::sources() const {
    if (!sourceFiles.isEmpty()) return sourceFiles;
    QStringList all;
    for (const Step& s : load)
        if (s.isFile()) all += s.text;
    return all;
}

QStringList Variant::typedProgram() const {
    static const QRegularExpression numbered("^\\s*\\d+\\s*\\S");
    QStringList lines;
    for (const Step& s : load) {
        if (s.isFile()) return {};
        if (s.kind == Step::Type && s.mode == "pro" && numbered.match(s.text).hasMatch()) lines += s.text;
    }
    return lines;
}

static bool loads(const Variant& v, std::initializer_list<Step::Kind> kinds) {
    return std::any_of(v.load.begin(), v.load.end(), [&](const Step& s) { return std::find(kinds.begin(), kinds.end(), s.kind) != kinds.end(); });
}

bool Variant::basic() const { return loads(*this, {Step::Basic}) || !typedProgram().isEmpty(); }
bool Variant::code() const { return loads(*this, {Step::MachineCode, Step::Assembly}); }
bool Variant::keystrokes() const { return std::any_of(presets.begin(), presets.end(), format::isKeystrokes); }
bool Variant::hasProgram() const { return !sourceFiles.isEmpty() || basic() || code() || keystrokes() || loads(*this, {Step::Store}); }
bool Program::hasProgram() const {
    return std::any_of(variants.begin(), variants.end(), [](const Variant& v) { return v.hasProgram(); });
}

QList<Document> Program::papers(const Variant& v) const { return v.documents + documents; }

QStringList Program::instructionsOf(const Variant& v) const {
    QStringList s{v.instructions, instructions};
    s.removeAll(QString());
    s.removeDuplicates();
    return s;
}

Program::Status Program::status() const {
    int open = 0, checked = 0;
    for (const Variant& v : variants)
        for (const Work::State s : v.work.parts) {
            if (s == Work::Todo) return Todo;
            ++(s == Work::Unchecked ? open : checked);
        }
    return !checked ? New : !open ? Done : Started;
}

namespace {

struct Refused {
    int line;
    QString why;
};

int lineOf(const YamlNode& n) { return n.keyLine ? n.keyLine : n.line; }

[[noreturn]] void refuse(const YamlNode& n, const QString& why) { throw Refused{lineOf(n), why}; }

// The keys of one mapping. Each is asked for once; what nobody asked for is unknown.
class Keys {
public:
    Keys(const YamlNode& node, const QString& what) : node_(node), what_(what) {
        if (!node.isMap()) refuse(node, what + ": keys and values are expected");
    }
    const YamlNode* find(const char* key) {
        known_.insert(QString::fromLatin1(key));
        return node_.find(key);
    }
    const YamlNode& need(const char* key) {
        const YamlNode* n = find(key);
        if (!n) refuse(node_, QString("%1: \"%2\" is missing").arg(what_, key));
        return *n;
    }
    QString text(const char* key) {
        const YamlNode* n = find(key);
        return n ? string(*n, key) : QString();
    }
    QString needText(const char* key) { return string(need(key), key); }
    QStringList list(const char* key) {
        QStringList s;
        if (const YamlNode* n = find(key)) {
            if (!n->isSeq() || n->seq.empty()) refuse(*n, QString("\"%1\" is not a list").arg(key));
            for (const YamlNode& i : n->seq) s += string(i, key);
        }
        return s;
    }
    std::optional<qint64> number(const char* key) {
        const YamlNode* n = find(key);
        if (!n) return {};
        return integer(*n, key);
    }
    static qint64 integer(const YamlNode& n, const QString& key) {
        long v = 0;
        std::string error;
        if (!n.asInt(&v, &error) || v < 0) refuse(n, QString("\"%1\" is not a number").arg(key));
        return v;
    }
    static QString string(const YamlNode& n, const QString& key) {
        std::string s, error;
        if (!n.asString(&s, &error) || s.empty()) refuse(n, QString("\"%1\" has no text").arg(key));
        return QString::fromStdString(s);
    }
    void done() const {
        for (const auto& [key, value] : node_.map)
            if (!known_.contains(QString::fromStdString(key)))
                refuse(value, QString("%1: unknown key \"%2\"").arg(what_, QString::fromStdString(key)));
    }

private:
    const YamlNode& node_;
    QString what_;
    QSet<QString> known_;
};

QList<Picture> pictures(Keys& k, const char* key) {
    QList<Picture> all;
    if (const YamlNode* n = k.find(key)) {
        if (!n->isSeq()) refuse(*n, QString("\"%1\" is not a list").arg(key));
        for (const YamlNode& i : n->seq) {
            Keys p(i, key);
            all.append({p.needText("file"), p.needText("caption")});
            p.done();
        }
    }
    return all;
}

QList<Document> documents(Keys& k) {
    QList<Document> all;
    if (const YamlNode* n = k.find("documents")) {
        if (!n->isSeq()) refuse(*n, "\"documents\" is not a list");
        for (const YamlNode& i : n->seq) {
            Keys d(i, "documents");
            Document doc{d.text("file"), d.text("url"), d.needText("title"), d.list("language")};
            d.done();
            if (doc.file.isEmpty() == doc.url.isEmpty()) refuse(i, "documents: \"file\" or \"url\" is expected");
            if (!doc.url.isEmpty() && !format::isUrl(doc.url)) refuse(i, QString("documents: \"%1\" is not a web address").arg(doc.url));
            if (doc.url.isEmpty() && !format::isPaper(doc.file))
                refuse(i, QString("documents: \"%1\" is not a PDF, Markdown, text or picture file").arg(doc.file));
            all.append(doc);
        }
    }
    return all;
}

void take(Keys& k, const char* key, int& to) { to = int(k.number(key).value_or(0)); }
void take(Keys& k, const char* key, QString& to) { to = k.text(key); }
void take(Keys& k, const char* key, QStringList& to) { to = k.list(key); }

Hardware hardware(const YamlNode& node, const char* what) {
    Keys k(node, what);
    Hardware h;
    const bool needs = QLatin1String(what) == QLatin1String("requires");
    if (needs) k.need("machines");
    format::each(h, [&](const char* key, auto& to) {
        if (needs || qstrcmp(key, "machines") != 0) take(k, key, to);
    });
    k.done();
    return h;
}

Step step(const YamlNode& node) {
    Keys k(node, "load");
    Step s;
    const auto* key = std::find_if(std::begin(format::kSteps), std::end(format::kSteps), [&](const char* one) { return node.has(one); });
    if (key == std::end(format::kSteps)) refuse(node, "load: unknown step");
    s.kind = Step::Kind(key - format::kSteps);
    s.text = k.needText(*key);
    const auto address = [&](const char* key) -> std::optional<quint32> {
        const auto n = k.number(key);
        if (!n) return {};
        if (*n > 0xffffff) refuse(*node.find(key), QString("\"%1\" is larger than 0xFFFFFF").arg(key));
        return quint32(*n);
    };
    switch (s.kind) {
        case Step::MachineCode:
            k.need("address");
            s.address = address("address");
            s.start = address("start");
            break;
        case Step::Assembly:
            s.machine = k.text("machine");
            s.mem = k.text("mem");
            s.mem1 = k.text("mem1");
            s.mem2 = k.text("mem2");
            if (const YamlNode* d = k.find("defines")) {
                if (!d->isMap()) refuse(*d, "\"defines\" has no names");
                for (const auto& [name, value] : d->map)
                    s.defines.append({QString::fromStdString(name), Keys::integer(value, "defines")});
            }
            break;
        case Step::Store: s.as = k.needText("as"); break;
        case Step::Type:
            s.mode = k.needText("mode");
            if (std::find(std::begin(format::kModes), std::end(format::kModes), s.mode) == std::end(format::kModes)) refuse(*node.find("mode"), "\"mode\" is run or pro");
            break;
        default: break;
    }
    k.done();
    return s;
}

QList<Step> steps(Keys& k) {
    const YamlNode& n = k.need("load");
    if (!n.isSeq() || n.seq.empty()) refuse(n, "\"load\" is not a list of steps");
    QList<Step> all;
    for (const YamlNode& i : n.seq) all.append(step(i));
    return all;
}

QString webAddress(Keys& k, const char* key) {
    const QString s = k.text(key);
    if (!s.isEmpty() && !format::isUrl(s)) refuse(*k.find(key), QString("%1: \"%2\" is not a web address").arg(key, s));
    return s;
}

// The keys a variant replaces as a whole, and which of them are there.
void replaceable(Keys& k, Variant& v) {
    if (const QStringList l = k.list("authors"); !l.isEmpty()) v.authors = l;
    if (const QString s = k.text("version"); !s.isEmpty()) v.version = s;
    if (const YamlNode* n = k.find("year")) {
        const qint64 year = Keys::integer(*n, "year");
        if (!format::isYear(year)) refuse(*n, "\"year\" is not a year with four digits");
        v.year = int(year);
    }
    if (const QStringList l = k.list("language"); !l.isEmpty()) v.language = l;
    if (const QString s = webAddress(k, "homepage"); !s.isEmpty()) v.homepage = s;
    if (const QString s = webAddress(k, "download"); !s.isEmpty()) v.download = s;
    if (const QString s = k.text("source"); !s.isEmpty()) v.source = s;
    if (const QString s = k.text("rights"); !s.isEmpty()) v.rights = s;
    if (const YamlNode* n = k.find("requires")) v.needs = hardware(*n, "requires");
    if (const YamlNode* n = k.find("optional")) v.optional = hardware(*n, "optional");
    v.own.clear();
    for (const char* key : format::kReplaced)
        if (k.find(key)) v.own += key;
}

Work work(const YamlNode& node) {
    Keys k(node, "work");
    Work w;
    for (int i = 0; i < Work::kParts; ++i) {
        const char* key = format::kParts[i];
        if (const YamlNode* n = k.find(key)) {
            const auto s = format::stateOf(Keys::string(*n, key));
            if (!s) refuse(*n, QString("\"%1\" is none of %2").arg(key, QStringList(std::begin(format::kStates), std::end(format::kStates)).join(", ")));
            w.parts[i] = *s;
        }
    }
    w.note = k.text("note");
    k.done();
    return w;
}

// The keys that belong to what is loaded.
void loadable(Keys& k, Variant& v) {
    v.presets = k.list("presets");
    if (k.find("load") || v.presets.isEmpty()) v.load = steps(k);
    v.sourceFiles = k.list("source-files");
    v.files = k.list("files");
    v.tested = k.list("tested");
    v.knownProblem = k.text("known-problem");
    if (const YamlNode* n = k.find("work")) v.work = work(*n);
}

QString searched(const Program& p) {
    static const QRegularExpression between("[\\s,;:.()\"/-]+");
    QStringList all{p.tagline, p.abstract};
    for (const Variant& v : p.variants) {
        all += v.name;
        all += v.authors;
        all += v.version;
        if (v.year) all += QString::number(v.year);
        for (const QString& s : v.sources()) all += paths::name(s);
    }
    return ' ' + all.join(' ').toLower().replace(between, " ");
}

Program program(const YamlNode& node) {
    const std::string id = node.isMap() && node.has("id") ? node.find("id")->scalar : "a program";
    Keys k(node, QString::fromStdString(id));
    Program p;
    p.id = k.needText("id");
    p.name = k.needText("name");
    p.tagline = k.needText("tagline");
    p.abstract = k.needText("abstract");
    p.details = k.text("details");
    p.screenshots = pictures(k, "screenshots");
    p.outputs = pictures(k, "outputs");
    p.instructions = k.text("instructions");
    p.documents = documents(k);
    p.category = k.needText("category");
    if (const YamlNode* n = k.find("rating")) {
        const qint64 stars = Keys::integer(*n, "rating");
        if (stars < 1 || stars > 5) refuse(*n, "\"rating\" is not a number from 1 to 5");
        p.rating = int(stars);
    }
    Variant common;
    replaceable(k, common);
    common.own.clear();   // the program's
    if (const YamlNode* n = k.find("variants")) {
        if (!n->isSeq() || n->seq.empty()) refuse(*n, "\"variants\" is not a list");
        QSet<QString> ids;
        for (const YamlNode& i : n->seq) {
            Keys e(i, p.id + ", variant");
            Variant v = common;
            v.id = e.needText("id");
            if (ids.contains(v.id)) refuse(i, QString("%1: the variant \"%2\" is there twice").arg(p.id, v.id));
            ids.insert(v.id);
            v.name = e.needText("name");
            v.tagline = e.text("tagline");
            v.details = e.text("details");
            v.screenshots = pictures(e, "screenshots");
            v.outputs = pictures(e, "outputs");
            v.instructions = e.text("instructions");
            v.documents = documents(e);
            replaceable(e, v);
            loadable(e, v);
            e.done();
            if (v.needs.machines.isEmpty()) refuse(i, QString("%1, %2: \"requires\" is missing").arg(p.id, v.id));
            p.variants.append(v);
        }
    } else {
        loadable(k, common);
        if (common.needs.machines.isEmpty()) refuse(node, p.id + ": \"requires\" is missing");
        p.variants.append(common);
    }
    k.done();
    p.searched = searched(p);
    return p;
}

Catalog catalog(const YamlNode& root) {
    // The version before all other keys: a newer file says so.
    if (!root.isMap() || !root.has("format") || Keys::string(*root.find("format"), "format") != "vintage-program-catalog")
        throw Refused{0, "This is not a program catalog (format: vintage-program-catalog)."};
    std::string error;
    if (!calcu::formats::requireFormatVersion(root, 1, "catalog", &error)) {
        const YamlNode* n = root.find("format-version");
        throw Refused{n ? n->line : 0, QString::fromStdString(error)};
    }
    Keys k(root, "The catalog");
    k.find("format");
    k.find("format-version");
    Catalog c;
    c.id = k.needText("catalog-id");
    if (!format::isId(c.id)) refuse(*k.find("catalog-id"), "\"catalog-id\" has other characters than a-z, 0-9 and -");
    c.name = k.needText("catalog-name");
    c.description = k.text("description");
    if (const YamlNode* n = k.find("folders")) {
        if (!n->isMap()) refuse(*n, "\"folders\" has no paths");
        for (const auto& [key, folder] : n->map) {
            const QString name = QString::fromStdString(key), path = Keys::string(folder, name);
            if (!format::isId(name)) refuse(folder, QString("the folder \"%1\" has other characters than a-z, 0-9 and -").arg(name));
            if (path.isEmpty() || path.startsWith('$')) refuse(folder, QString("the folder \"%1\" has no path of its own").arg(name));
            c.folders.append({name, path});
        }
    }
    if (const YamlNode* n = k.find("categories")) {
        if (!n->isMap()) refuse(*n, "\"categories\" has no headings");
        for (const auto& [id, heading] : n->map)
            c.categories.append({QString::fromStdString(id), Keys::string(heading, QString::fromStdString(id))});
    }
    const YamlNode& programs = k.need("programs");
    if (!programs.isSeq()) refuse(programs, "\"programs\" is not a list");
    QSet<QString> ids;
    for (const YamlNode& i : programs.seq) {
        Program p = program(i);
        if (ids.contains(p.id)) refuse(i, QString("The program \"%1\" is there twice").arg(p.id));
        ids.insert(p.id);
        if (c.heading(p.category).isEmpty())
            refuse(*i.find("category"), QString("%1: the category \"%2\" is not in \"categories\"").arg(p.id, p.category));
        c.programs.append(p);
    }
    k.done();
    return c;
}

}  // namespace

bool Catalog::parse(const QByteArray& text, const QString& file, Catalog* out, QString* error, YamlNode* root) {
    YamlNode own;
    if (!root) root = &own;
    *root = {};
    std::string why;
    if (!calcu::formats::parseYaml(text.toStdString(), root, &why)) {
        *root = {};
        *error = QString::fromStdString(why);
        return false;
    }
    try {
        Catalog c = catalog(*root);
        c.file = QDir::cleanPath(QFileInfo(file).absoluteFilePath());
        *out = std::move(c);
        return true;
    } catch (const Refused& r) {
        *error = r.line ? QString("line %1: %2").arg(r.line).arg(r.why) : r.why;
        return false;
    }
}

QString Catalog::path(const QString& named) const {
    if (named.startsWith("~/")) return QDir::cleanPath(QDir::homePath() + named.mid(1));
    for (const Folder& f : folders)
        if (named.startsWith('$' + f.name + '/')) return QDir::cleanPath(path(f.path) + named.mid(f.name.size() + 1));
    return QDir::cleanPath(QFileInfo(file).dir().absoluteFilePath(named));
}

QString Catalog::named(const QString& path) const {
    const QString full = QDir::cleanPath(QDir::fromNativeSeparators(path));
    const QDir own = QFileInfo(file).dir();
    if (full.startsWith(own.path() + '/')) return own.relativeFilePath(full);
    QString best = own.relativeFilePath(full);
    qsizetype closest = 0;
    for (const Folder& f : folders)
        if (const QString folder = this->path(f.path); folder.size() > closest && full.startsWith(folder + '/')) {
            closest = folder.size();
            best = '$' + f.name + full.mid(closest);
        }
    return best;
}

const Program* Catalog::find(const QString& id) const {
    for (const Program& p : programs)
        if (p.id == id) return &p;
    return nullptr;
}

QStringList Catalog::machines() const {
    QStringList all;
    for (const Program& p : programs)
        for (const Variant& v : p.variants) all += v.needs.machines;
    all.removeDuplicates();
    all.sort();
    return all;
}

QString Catalog::heading(const QString& category) const {
    for (const Category& c : categories)
        if (c.id == category) return c.heading;
    return {};
}
