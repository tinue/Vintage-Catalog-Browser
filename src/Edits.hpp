// Changes to a catalog file. The file is changed as text, so that comments, order and layout of all else stay. What
// comes out has been read again: it differs in the changed keys only.
#pragma once

#include <QStringList>
#include <functional>
#include <optional>

#include "../vendor/Yaml.hpp"
#include "Catalog.hpp"

namespace edits {

// A text has `rawLine` set; without it `scalar` is written as it is, for a number.
using Value = calcu::formats::YamlNode;

struct Change {
    QString program, variant;   // IDs; no variant: a key of the program
    QStringList key;            // "load"; or a key inside of it: "work", "note"
    Value value;                // Null takes the key away
};

// Nothing in them: Null.
Value text(const QString& s);       // one line, cleaned with `line`
Value verbatim(const QString& s);   // one line that is `writable`, or a text of several lines
Value number(qint64 n);
Value list(const QStringList& l);
Value hardware(const Hardware& h);
Value steps(const QList<Step>& l);
Value documents(const QList<Document>& l);
Value pictures(const QList<Picture>& l);

// A line as it can be written: without what no kind of YAML quotes could hold.
QString line(const QString& typed);
// Whether this very line can be written: a path, or what is typed on the pocket computer.
bool writable(const QString& s);

// The changes, for the catalog as it is now. Nothing: it no longer has what they are for.
using Changes = std::function<std::optional<QList<Change>>(const Catalog& now)>;

bool edit(const QByteArray& text, const QString& file, const Changes& changes, QByteArray* out, Catalog* result, QString* error);
bool edit(const QByteArray& text, const QString& file, const QList<Change>& changes, QByteArray* out, Catalog* result, QString* error);
// The same with the file as it is now on disk.
bool save(const QString& file, const Changes& changes, Catalog* result, QString* error);
bool save(const QString& file, const QList<Change>& changes, Catalog* result, QString* error);
// Whether the keys that `changes` replaces are the same in both texts of the catalog.
bool untouched(const QByteArray& before, const QByteArray& now, const QList<Change>& changes);
// The lines of a program as they stand in the text of the catalog, and the number of the first one. Empty: it is not there.
QByteArray entryText(const QByteArray& text, const QString& program, int* firstLine);

// ── What the forms show, and back ─────────────────────────────────────────

// Markdown with each paragraph in one line, and broken into lines again. Lists, tables and code stay.
QString joined(const QString& markdown);
QString wrapped(const QString& markdown, int width);
// Markdown as a value, in lines as long as those of the catalog.
Value prose(const QString& markdown, bool ofVariant);

// All that a catalog can name (catalog.schema.json).
extern const QStringList kMachines;

// The seven fields of `requires` and `optional`, without the machines.
inline const QStringList kHardware{"Memory", "Slot 1", "Slot 2", "Printer", "Interface", "Disk drive", "Other"};
QStringList fields(const Hardware& h);
Hardware hardware(const QStringList& fields);   // the memory is a number, with or without KB, or it counts as none
bool isMemory(const QString& field);

QStringList split(const QString& names);                  // at commas
std::optional<quint32> address(const QString& typed);     // 0x4100, &4100, $4100, 4100
QString hex(std::optional<quint32> address);
// "A=1, B=0x10". Nothing: it is no such list.
std::optional<QList<QPair<QString, qint64>>> defines(const QString& typed);
QString shown(const QList<QPair<QString, qint64>>& defines);
// How Launch would load such a file.
std::optional<Step::Kind> kindOf(const QString& file);
bool isUrl(const QString& s);
bool isPaper(const QString& file);   // one that `documents` may name

}  // namespace edits
