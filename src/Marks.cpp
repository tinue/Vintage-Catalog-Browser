#include "Marks.hpp"

#include "Format.hpp"

bool marks::apply(Catalog& catalog, const Change& c) {
    for (Program& p : catalog.programs) {
        if (p.id != c.program) continue;
        if (c.what == Change::Rating) {
            p.rating = c.stars;
            return true;
        }
        for (Variant& v : p.variants) {
            if (v.id != c.variant) continue;
            if (c.what == Change::State) v.work.parts[c.part] = c.state;
            else v.work.note = c.note;
            return true;
        }
    }
    return false;
}

// What is to be written.
static edits::Change written(const marks::Change& c) {
    using marks::Change;
    edits::Change e{c.program, c.what == Change::Rating ? QString() : c.variant, {}, {}};
    switch (c.what) {
        case Change::Rating:
            e.key = {"rating"};
            if (c.stars) e.value = edits::number(c.stars);
            break;
        case Change::State:
            e.key = {"work", format::kParts[c.part]};
            e.value = edits::text(format::stateName(c.state));
            break;
        case Change::Note:
            e.key = {"work", "note"};
            e.value = edits::text(c.note);
            break;
    }
    return e;
}

edits::Changes marks::changes(const Change& c) {
    return [c](const Catalog& now) -> std::optional<QList<edits::Change>> {
        Catalog then = now;
        if (!apply(then, c)) return {};
        return QList{written(c)};
    };
}
