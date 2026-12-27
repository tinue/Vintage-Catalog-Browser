#include "Preset.hpp"

#include <QDir>
#include <QFileInfo>
#include <cmath>

#include "Format.hpp"
#include "Paths.hpp"
#include "TextFile.hpp"

namespace preset {

namespace {

enum class Family { Lh5801, Pc1600, Sc61860 };

struct Module {
    const char* name;
    int kb;
    bool named = false;   // only taken if the catalog names it
};

// What Calc-U-1600 can connect to the machines of a family.
struct Equipment {
    QStringList printers, interfaces, drives;
    const char* carrier;      // the printer that the drive is part of, or nullptr
    QList<Module> slot[2];    // from the smallest to the largest
};

const Equipment& equipment(Family f) {
    static const QList<Module> small{{"CE-151", 4}, {"CE-155", 8}, {"CE-161", 16}, {"CE-163F", 32}, {"CE-1638", 32}};
    static const Equipment lh5801{{"CE-150"}, {"CE-158"}, {}, nullptr, {small, {}}};
    static const Equipment pc1600{{"CE-150", "CE-1600P"}, {"CE-158"}, {"CE-1600F"}, "CE-1600P",
        {{{"CE-151", 4, true}, {"CE-155", 8, true}, {"CE-161", 16, true}, {"CE-163F", 32, true}, {"CE-1638", 32, true}, {"CE-1600M", 32}},
         {{"CE-161", 16, true}, {"CE-1600M", 32}, {"CE-1601M", 64}}}};
    static const Equipment sc61860{{"CE-126P"}, {}, {"CE-140F"}, nullptr, {}};   // RAM cards: see Model
    return f == Family::Lh5801 ? lh5801 : f == Family::Pc1600 ? pc1600 : sc61860;
}

// What Calc-U-1600 emulates (its products/calc-u-1600/models.json), and how a machine stands after a cold boot.
struct Model {
    const char* name;
    const char* extension;
    const char* group;   // machines with the same firmware share presets
    Family family;
    double ram;          // KB built in
    const char* answer;  // the key that answers the ROM's question, or nullptr
    const char* mode;    // "run", "pro" or, on a calculator, "cal"
    const char* toggle;  // the key from CAL to RUN and between RUN and PRO; nullptr: `run` and `pro`
    int cards;           // slots for RAM cards
    bool needsCard;
    bool diskDrive;
    int smallestCard = 2, largestCard = 32;   // KB
};

const Model models[] = {
    {"PC-1500", "pc1500", "PC-1500", Family::Lh5801, 3.5, nullptr, "pro", "mode", 0, false, false},
    {"PC-1500A", "pc1500a", "PC-1500", Family::Lh5801, 8.5, nullptr, "pro", "mode", 0, false, false},
    {"PC-1500D", "pc1500d", "PC-1500", Family::Lh5801, 3.5, nullptr, "pro", "mode", 0, false, false},
    {"PC-1501", "pc1501", "PC-1500", Family::Lh5801, 8.5, nullptr, "pro", "mode", 0, false, false},
    {"PC-1600", "pc1600", "PC-1600", Family::Pc1600, 16, nullptr, "run", "mode", 0, false, true},
    {"PC-1403H", "pc1403h", "PC-1403", Family::Sc61860, 32, "enter", "cal", "basic", 0, false, true},
    {"PC-1403", "pc1403", "PC-1403", Family::Sc61860, 8, "enter", "cal", "basic", 0, false, true},
    {"PC-1401", "pc1401", "PC-1401", Family::Sc61860, 4, nullptr, "cal", "basic", 0, false, false},
    {"PC-1402", "pc1402", "PC-1401", Family::Sc61860, 10, nullptr, "cal", "basic", 0, false, false},
    {"PC-1421", "pc1421", "PC-1421", Family::Sc61860, 4, nullptr, "cal", "basic", 0, false, false},
    {"PC-1261", "pc1261", "PC-1261", Family::Sc61860, 10, nullptr, "run", nullptr, 0, false, false},
    {"PC-1350", "pc1350", "PC-1350", Family::Sc61860, 4, nullptr, "run", "mode", 1, false, false, 8, 16},
    {"PC-1350J", "pc1350j", "PC-1350", Family::Sc61860, 4, nullptr, "run", "mode", 1, false, false, 8, 16},
    {"PC-1360", "pc1360", "PC-1360", Family::Sc61860, 0, "y", "run", "mode", 2, true, true},
    {"PC-1460", "pc1460", "PC-1460", Family::Sc61860, 0, "y", "cal", "basic", 1, true, true},
    {"PC-1475", "pc1475", "PC-1475", Family::Sc61860, 0, "y", "run", "basic", 2, true, true},
};

const Model* modelNamed(const QString& name) {
    for (const Model& m : models)
        if (name == QLatin1String(m.name)) return &m;
    return nullptr;
}

struct Refused {
    QString why;
};

// The hardware of the preset's header.
class Build {
public:
    Build(const Model& m, const Hardware& h) : m_(m), has_(equipment(m.family)), h_(h) {
        peripherals();
        if (m.family == Family::Sc61860) cards();
        else modules();
    }
    QByteArray lines() const {
        QByteArray s;
        for (const auto& [key, value] : std::initializer_list<QPair<const char*, QString>>{
                 {"printer", printer_}, {"interface", interface_}, {"disk-drive", drive_}})
            if (!value.isEmpty()) s += QByteArray(key) + ": " + value.toUtf8() + '\n';
        for (int i = 0; i < 2; ++i)
            if (!slot_[i].isEmpty()) s += "slot-" + QByteArray::number(i + 1) + ": { name: " + slot_[i].toUtf8() + " }\n";
        return s;
    }

private:
    // The first of the named ones that the emulator has for this machine.
    QString choose(const QStringList& named, const QStringList& has) const {
        for (const QString& n : named)
            if (has.contains(n)) return n;
        throw Refused{QString("Calc-U-1600 has no %1 for the %2.").arg(named.join(" or "), m_.name)};
    }
    void peripherals() {
        if (!h_.printer.isEmpty()) printer_ = choose(h_.printer, has_.printers);
        if (!h_.interface.isEmpty()) interface_ = choose(h_.interface, has_.interfaces);
        if (!h_.diskDrive.isEmpty()) {
            const QString d = choose(h_.diskDrive, m_.diskDrive ? has_.drives : QStringList());
            if (!has_.carrier) drive_ = d;
            else if (printer_.isEmpty() || h_.printer.contains(has_.carrier)) printer_ = has_.carrier;
            else throw Refused{QString("The %1 needs the %2, not the %3.").arg(d, has_.carrier, printer_)};
        }
        if (!interface_.isEmpty() && printer_ == "CE-1600P") throw Refused{"Calc-U-1600 can't connect the CE-158 and the CE-1600P together."};
    }
    int size(int slot) const {
        for (const Module& x : has_.slot[slot])
            if (slot_[slot] == QLatin1String(x.name)) return x.kb;
        return 0;
    }
    // The smallest one with so much, else the largest; empty: there is none for this slot.
    QString module(int slot, double kb) const {
        QString best;
        for (const Module& x : has_.slot[slot]) {
            if (x.named) continue;
            best = x.name;
            if (x.kb >= kb) break;
        }
        return best;
    }
    void modules() {
        const QStringList named[] = {h_.slot1, h_.slot2};
        const int ram[] = {h_.slot1Ram, h_.slot2Ram};
        for (int i = 0; i < 2; ++i)
            if (!named[i].isEmpty()) {
                QStringList has;
                for (const Module& x : has_.slot[i]) has += x.name;
                slot_[i] = choose(named[i], has);
            }
        for (int i = 0; i < 2; ++i) {
            if (size(i) >= ram[i]) continue;
            if (!slot_[i].isEmpty()) throw Refused{QString("The %1 has less than %2 KB.").arg(slot_[i]).arg(ram[i])};
            slot_[i] = module(i, ram[i]);
            if (size(i) < ram[i]) none(ram[i]);
        }
        const auto missing = [&] { return h_.ram - m_.ram - size(0) - size(1); };
        const double wanted = has_.slot[1].isEmpty() && slot_[0].isEmpty() ? missing() : h_.ram;   // of the only module, or in all
        for (int i = 0; i < 2; ++i)
            if (missing() > 0 && slot_[i].isEmpty()) slot_[i] = module(i, missing());
        if (missing() > 0) none(wanted);
    }
    [[noreturn]] void none(double kb) const {
        throw Refused{QString("Calc-U-1600 has no module with %1 KB for the %2.").arg(kb).arg(m_.name)};
    }
    void cards() {
        if (!h_.slot1.isEmpty() || !h_.slot2.isEmpty()) choose(h_.slot1 + h_.slot2, {});
        const int wanted[] = {qMax(h_.slot1Ram, int(std::ceil(h_.ram - m_.ram))), h_.slot2Ram};
        for (int i = 0; i < 2; ++i) {
            int card = i == 0 && m_.needsCard ? 32 : 0;   // the machine doesn't start without one
            if (wanted[i] > card) {
                for (card = m_.smallestCard; card < wanted[i]; card *= 2) {}
                if (card > m_.largestCard || i >= m_.cards) none(wanted[i]);
            }
            if (card) slot_[i] = QString("RAM card %1 KB").arg(card);
        }
    }

    const Model& m_;
    const Equipment& has_;
    const Hardware& h_;
    QString printer_, interface_, drive_, slot_[2];
};

QString shownFile(const Step& s) {
    return paths::name(s.text) + (s.start ? " at " + QString::number(*s.start & 0xffff, 16).toUpper() : QString());
}

// The sections, in the order of the steps.
class Script {
public:
    // `stem`: how the files beside the preset are named.
    Script(const Catalog& c, const Model& m, const QString& stem, Launch* out) : catalog_(c), m_(m), stem_(stem), out_(out), mode_(m.mode) {
        if (m.answer) keys("- key: " + QByteArray(m.answer));
        if (m.family == Family::Lh5801) keys("- type: NEW0");   // the first one
    }
    void add(const Step& s) {
        switch (s.kind) {
            case Step::Note: byHand(s.text, false); break;
            case Step::Store: byHand(QString("Put the file %1 on the drive as %2").arg(paths::name(s.text), s.as), false); break;
            case Step::Type:
                if (s.text.contains("{{") || (waiting_ && (s.mode == "run" || late_))) byHand(s.text, true);   // no preset can type {{
                else type(s.text, s.mode);
                break;
            default: load(s);
        }
    }
    void finish() {
        if (!waiting_) return;
        if (!loaded_) throw Refused{"The catalog names no file that can be loaded before the steps by hand."};
        mode("run");   // for the user
    }
    const QByteArray& text() const { return text_; }

private:
    void byHand(const QString& text, bool typed) {
        waiting_ = true;
        late_ = loaded_;   // a file that follows would replace one the user has yet to use
        out_->byHand.append({text, typed});
    }
    void load(const Step& s) {
        if (late_) {
            file(s);   // is it there?
            byHand("Load " + shownFile(s), false);
            return;
        }
        if (s.kind == Step::MachineCode) code(s);
        else {
            if (s.kind == Step::Assembly) mode("run");   // its .entry starts it
            program(s, file(s));
        }
        loaded_ = true;
        out_->loaded += waiting_ ? paths::name(s.text) : shownFile(s);
    }
    void keys(const QByteArray& line) {
        if (!inKeys_) text_ += "\nkeys:\n";
        inKeys_ = true;
        text_ += "  " + line + '\n';
    }
    void mode(const QString& wanted) {
        if (mode_ == wanted) return;
        if (!m_.toggle) keys("- key: " + wanted.toUtf8());
        else {
            keys("- key: " + QByteArray(m_.toggle));
            if (mode_ == "cal" && wanted == "pro") keys("- key: " + QByteArray(m_.toggle));   // by way of RUN
        }
        mode_ = wanted;
    }
    void type(const QString& line, const QString& in) {
        mode(in);
        keys("- type: " + line.toUtf8());
        out_->loaded += line;
    }
    QByteArray file(const Step& s) const {
        const QString path = catalog_.path(s.text);
        if (!QFileInfo(path).isFile()) throw Refused{QString("The file %1 is missing.").arg(paths::name(path))};
        const char quote = path.contains('"') ? '\'' : '"';   // no escapes in a preset
        if (path.contains(quote)) throw Refused{"A preset can't name a path with both kinds of quotes."};
        return quote + path.toUtf8() + quote;
    }
    void program(const Step& s, const QByteArray& path, std::optional<quint32> address = {}) {
        text_ += "\nprogram:\n  file: " + path + '\n';
        if (address) text_ += "  address: 0x" + QByteArray::number(*address, 16).toUpper() + '\n';
        for (const auto& [key, value] : s.modules())
            if (!value.isEmpty()) text_ += QByteArray("  ") + key + ": " + value.toUtf8() + '\n';
        if (!s.defines.isEmpty()) {
            QByteArrayList all;
            for (const auto& [name, value] : s.defines) all += name.toUtf8() + ": " + QByteArray::number(value);
            text_ += "  defines: { " + all.join(", ") + " }\n";
        }
        inKeys_ = false;
    }
    void code(const Step& s) {
        const QByteArray path = file(s);
        const QByteArray data = files::read(catalog_.path(s.text)).value_or(QByteArray());
        const Header h = header(data);
        const bool near = *s.address <= 0xffff;
        if (!h.there && !near) throw Refused{"A preset can't load code without a header into another bank."};
        bool starts = h.starts;
        if (starts && waiting_ && near) {   // without its header it stays where it is until the user starts it
            const QString name = stem_ + '-' + paths::name(s.text);
            out_->files.append({name, data.mid(h.size)});
            program(s, '"' + name.toUtf8() + '"', s.address);
            starts = false;
        } else {
            if (starts) mode("run");
            program(s, path, h.there ? std::optional<quint32>() : s.address);   // a header has the address, with its bank
        }
        if (!s.start || starts) return;
        if (waiting_) out_->byHand.append({call(*s.start), true});
        else {
            mode("run");
            keys("- type: " + call(*s.start).toUtf8());
        }
    }
    static QString call(quint32 start) {
        const QString at = '&' + QString::number(start & 0xffff, 16).toUpper();
        return start > 0xffff ? QString("CALL #%1,%2").arg(start >> 16).arg(at) : "CALL " + at;
    }

    const Catalog& catalog_;
    const Model& m_;
    const QString stem_;
    Launch* out_;
    QString mode_;
    QByteArray text_;
    bool inKeys_ = false;
    bool waiting_ = false;   // something is left to the user
    bool loaded_ = false;    // a file is in the memory
    bool late_ = false;      // what follows needs what the user does with that file
};

}  // namespace

bool hasTwoSlots(const QString& machine) {
    const Model* m = modelNamed(machine);
    return m && !equipment(m->family).slot[1].isEmpty();
}

Header header(const QByteArray& f) {
    const auto at = [&](int i) { return quint32(quint8(f[i])); };
    if (f.size() >= 16 && f.startsWith(QByteArray::fromHex("ff100000")) && at(15) == 0x0f) {   // PC-1600
        const quint32 start = at(11) | at(12) << 8 | at(13) << 16;
        const quint32 load = at(8) | at(9) << 8 | at(10) << 16;
        const bool starts = start != 0 && (start & 0xffff) != 0xffff;
        // Some headers give the start without its bank.
        return {true, starts, 16, load, starts ? std::optional(start > 0xffff ? start : start | (load & 0xff0000)) : std::nullopt};
    }
    if (f.size() >= 27 && at(0) == 1 && f.mid(2, 3) == "COM") {   // CE-158
        const quint32 start = at(25) << 8 | at(26);
        return {true, start != 0 && start != 0xffff, 27, {}, {}};
    }
    return {};
}

// The file that the catalog names.
static void take(const Catalog& c, const QString& named, Launch* l) {
    l->file = c.path(named);
    if (l->loaded.isEmpty()) l->loaded += paths::name(named);   // there are no steps that say what it does
    if (!QFileInfo(l->file).isFile()) l->refusal = QString("The preset %1 is missing.").arg(paths::name(named));
}

Launch plan(const Catalog& c, const Program& p, const Variant& v, const QString& machine) {
    Launch l;
    // Until there is a preset of our own: all steps, as the catalog has them.
    for (const Step& s : v.load) {
        if (s.kind == Step::Note) l.byHand.append({s.text, false});
        else l.loaded += s.kind == Step::Type ? s.text : shownFile(s);
    }
    if (format::isCalculator(machine)) {
        l.product = Product::CalcU59;
        const QString suffix = '.' + format::calculatorPreset(machine);
        for (const QString& named : v.presets)
            if (named.endsWith(suffix, Qt::CaseInsensitive)) {
                take(c, named, &l);
                return l;
            }
        l.refusal = QString("The catalog names no preset for the %1.").arg(machine);
        return l;
    }
    const Model* m = modelNamed(machine);
    if (!m) {
        l.refusal = QString("Calc-U-1600 does not emulate the %1.").arg(machine);
        return l;
    }
    for (const QString& named : v.presets)
        for (const Model& other : models)
            if (qstrcmp(other.group, m->group) == 0 && named.endsWith(QString('.') + other.extension, Qt::CaseInsensitive)) {
                take(c, named, &l);
                return l;
            }
    if (v.load.isEmpty()) {
        l.refusal = QString("The catalog names no preset for the %1, and no steps.").arg(machine);
        return l;
    }
    try {
        Launch own;
        const QString stem = p.id + (v.id.isEmpty() ? QString() : '-' + v.id);
        const Build build(*m, v.needs);
        Script script(c, *m, stem, &own);
        for (const Step& s : v.load) script.add(s);
        script.finish();
        own.text = "# Made by Vintage Catalog Browser from the catalog's load steps.\nformat-version: 2\nmodel: " + QByteArray(m->name) + '\n' +
                   build.lines() + script.text();
        own.name = stem + '.' + m->extension;
        return own;
    } catch (const Refused& r) {
        l.refusal = r.why;
    }
    return l;
}

bool write(const Launch& l, const QString& folder, QString* preset, QString* error) {
    *preset = l.file;
    if (l.text.isEmpty()) return true;
    const QDir to(folder);
    to.mkpath(".");
    *preset = to.filePath(l.name);
    for (const auto& [name, data] : l.files)
        if (!files::write(to.filePath(name), data, error)) return false;
    return files::write(*preset, l.text, error);
}

}  // namespace preset
