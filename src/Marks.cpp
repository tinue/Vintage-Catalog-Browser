#include "Marks.hpp"

#include <climits>

#include "Edits.hpp"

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

// What is to be written, for a catalog in which the change is made.
static edits::Change written(const Catalog& then, const marks::Change& c) {
    using marks::Change;
    edits::Change e{c.program, c.what == Change::Rating ? QString() : c.variant, {}, {}};
    switch (c.what) {
        case Change::Rating:
            e.key = {"rating"};
            if (c.stars) e.value = edits::number(c.stars);
            break;
        case Change::Launch:
            e.key = {"launched"};
            for (const Variant& v : then.find(c.program)->variants)
                if (v.id == c.variant) e.value = edits::number(v.launched);
            break;
        case Change::State:
            e.key = {"work", marks::kParts[c.part]};
            if (c.state) e.value = edits::text(marks::kStates[c.state - 1]);
            break;
        case Change::Note:
            e.key = {"work", "note"};
            e.value = edits::text(c.note);
            break;
    }
    return e;
}

static edits::Changes changes(const marks::Change& c) {
    return [&c](const Catalog& now) -> std::optional<QList<edits::Change>> {
        Catalog then = now;
        if (!marks::apply(then, c)) return {};
        return QList{written(then, c)};
    };
}

bool marks::edit(const QByteArray& text, const QString& file, const Change& c, QByteArray* out, Catalog* result, QString* error) {
    return edits::edit(text, file, changes(c), out, result, error);
}

bool marks::save(const QString& file, const Change& c, Catalog* result, QString* error) {
    return edits::save(file, changes(c), result, error);
}
