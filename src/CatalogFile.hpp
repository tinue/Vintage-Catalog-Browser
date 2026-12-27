// The file of a catalog as it was read or written last: its text, and the values in just that text.
#pragma once

#include <QByteArray>

#include "Catalog.hpp"
#include "Edits.hpp"

struct CatalogFile {
    QByteArray text;
    Catalog catalog;

    // On failure false, with a reason that names the line.
    static bool read(const QString& file, CatalogFile* out, QString* error);
    // Whether somebody else has changed on the disk what `changes` replaces.
    bool touched(const QList<edits::Change>& changes) const;
    // Makes the changes in the file as it is now on disk; `result` is what it says then.
    bool save(const edits::Changes& changes, CatalogFile* result, QString* error) const;
    bool save(const QList<edits::Change>& changes, CatalogFile* result, QString* error) const;
};
