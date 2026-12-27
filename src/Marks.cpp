#include "Marks.hpp"

#include <QFile>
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

// What is to be written, for the catalog as it is now.
static edits::Change written(const Catalog& now, const marks::Change& c) {
    using marks::Change;
    edits::Change e{c.program, c.what == Change::Rating ? QString() : c.variant, {}, {}};
    switch (c.what) {
        case Change::Rating:
            e.key = {"rating"};
            if (c.stars) e.value = edits::number(c.stars);
            break;
        case Change::Launch:
            e.key = {"launched"};
            for (const Variant& v : now.find(c.program)->variants)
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
    return edits::edit(text, file, {written(expected, c)}, out, result, error);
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
    if (after == before || edits::write(file, after)) return true;
    *error = "The catalog file can't be written.";
    return false;
}
