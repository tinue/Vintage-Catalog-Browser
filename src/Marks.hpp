// The owner's marks (catalog-format.md §3.3): rating, launches and work. Each is written into the catalog at once.
#pragma once

#include <QStringList>

#include "Catalog.hpp"
#include "Edits.hpp"

namespace marks {

// As the file spells them; the states from Work::Ok on.
inline constexpr const char* kParts[Work::kParts] = {"launch", "program", "documentation", "pictures"};
inline const QStringList kStates{"ok", "todo", "fixed", "given-up"};

struct Change {
    enum What { Rating, Launch, State, Note };
    What what = Rating;
    QString program, variant;   // IDs; no variant: the program has none, or it is the rating
    int stars = 0;              // of Rating; 0 takes it away
    Work::Part part = {};       // of State
    Work::State state = {};
    QString note;               // of Note, as `line` makes it
};

// A note as it can be written.
using edits::line;

// Makes the change in the values. False if there is no such program or variant.
bool apply(Catalog& catalog, const Change& change);

// Makes the change in the text of a catalog. On failure false, with the reason.
bool edit(const QByteArray& text, const QString& file, const Change& change, QByteArray* out, Catalog* result, QString* error);

// The same with the file as it is now on disk.
bool save(const QString& file, const Change& change, Catalog* result, QString* error);

}  // namespace marks
