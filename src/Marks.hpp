// The owner's marks (catalog-format.md §3.3): rating, launches and work. The one thing this program writes into a
// catalog. The file is changed as text, so that comments, order and layout stay.
#pragma once

#include <QStringList>

#include "Catalog.hpp"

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

// A note as it can be written: one line, without what no kind of YAML quotes could hold.
QString line(const QString& typed);

// Makes the change in the values. False if there is no such program or variant.
bool apply(Catalog& catalog, const Change& change);

// Makes the change in the text of a catalog. What comes out has been read again: it differs in this mark only.
// On failure false, with the reason.
bool edit(const QByteArray& text, const QString& file, const Change& change, QByteArray* out, Catalog* result, QString* error);

// The same with the file as it is now on disk.
bool save(const QString& file, const Change& change, Catalog* result, QString* error);

}  // namespace marks
