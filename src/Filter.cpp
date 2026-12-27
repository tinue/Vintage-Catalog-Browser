#include "Filter.hpp"

#include <QCollator>
#include <QHash>
#include <QRegularExpression>
#include <algorithm>

// Each word has to be somewhere in the name, or start a word of the rest.
static bool found(const Program& p, const QString& search) {
    static const QRegularExpression blanks("[\\s.-]+");
    const QStringList words = search.toLower().split(blanks, Qt::SkipEmptyParts);
    if (words.isEmpty()) return true;
    const QString name = p.name.toLower();
    return std::all_of(words.begin(), words.end(), [&](const QString& w) { return name.contains(w) || p.searched.contains(' ' + w); });
}

bool Filter::isOf(const Program& p, Kind kind) {
    const auto any = [&](auto&& test) { return std::any_of(p.variants.begin(), p.variants.end(), test); };
    switch (kind) {
        case Any: break;
        case WithProgram: return p.hasProgram();
        case Basic: return any([](const Variant& v) { return v.basic(); });
        case Code: return any([](const Variant& v) { return v.code(); });
        case Keystrokes: return any([](const Variant& v) { return v.keystrokes(); });
        case PresetOnly: return !p.hasProgram();
    }
    return true;
}

bool Filter::passes(const Program& p, const Launched& launched, Skip skip) const {
    const auto any = [&](auto&& test) { return std::any_of(p.variants.begin(), p.variants.end(), test); };
    if (skip != Category && !category.isEmpty() && (category == kFavorites ? !p.favorite() : p.category != category)) return false;
    if (skip != Machine && !machine.isEmpty() && !any([&](const Variant& v) { return v.runsOn(machine); })) return false;
    if (skip != Type && !isOf(p, kind)) return false;
    if (!language.isEmpty() && !any([&](const Variant& v) { return v.language.contains(language); })) return false;
    if (bare && !any([](const Variant& v) { return v.needs.bare(); })) return false;
    if (pictures && !any([&](const Variant& v) { return !p.pictures(v).isEmpty(); })) return false;
    if (help && !any([&](const Variant& v) { return !p.instructionsOf(v).isEmpty() || !p.papers(v).isEmpty(); })) return false;
    if (sound && !any([](const Variant& v) { return v.knownProblem.isEmpty(); })) return false;
    if (neverLaunched && launched.contains(p.id)) return false;
    if (ownPreset && !any([](const Variant& v) { return !v.presets.isEmpty(); })) return false;
    if (rating == kNotRated ? p.rating > 0 : p.rating < rating) return false;
    if (status && p.status() != *status) return false;
    return found(p, search);
}

QList<const Program*> Filter::apply(const Catalog& c, const Launched& launched) const {
    QList<const Program*> all;
    for (const Program& p : c.programs)
        if (passes(p, launched)) all += &p;
    QCollator order{QLocale(QLocale::German)};
    order.setNumericMode(true);
    order.setCaseSensitivity(Qt::CaseInsensitive);
    std::stable_sort(all.begin(), all.end(), [&](const Program* a, const Program* b) { return order.compare(a->name, b->name) < 0; });
    return all;
}

QHash<QString, int> Filter::perCategory(const Catalog& c, const Launched& launched) const {
    QHash<QString, int> n;
    for (const Program& p : c.programs)
        if (passes(p, launched, Category)) {
            ++n[p.category], ++n[QString()];
            if (p.favorite()) ++n[kFavorites];
        }
    return n;
}

QHash<Filter::Kind, int> Filter::perKind(const Catalog& c, const Launched& launched) const {
    QHash<Kind, int> n;
    for (const Program& p : c.programs)
        if (passes(p, launched, Type))
            for (const Kind k : {Any, WithProgram, Basic, Code, Keystrokes, PresetOnly}) n[k] += isOf(p, k);
    return n;
}

QHash<QString, int> Filter::perMachine(const Catalog& c, const Launched& launched) const {
    QHash<QString, int> n;
    for (const Program& p : c.programs) {
        if (!passes(p, launched, Machine)) continue;
        QStringList machines;
        for (const Variant& v : p.variants) machines += v.needs.machines;
        machines.removeDuplicates();
        for (const QString& m : machines) ++n[m];
    }
    return n;
}
