#include "CatalogFile.hpp"

#include <QFile>

#include "TextFile.hpp"

bool CatalogFile::read(const QString& file, CatalogFile* out, QString* error) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        *error = f.errorString();
        return false;
    }
    out->text = f.readAll();
    return Catalog::parse(out->text, file, &out->catalog, error);
}

bool CatalogFile::touched(const QList<edits::Change>& changes) const {
    const auto now = files::read(catalog.file);
    return now && !edits::untouched(text, *now, changes);
}

bool CatalogFile::save(const edits::Changes& changes, CatalogFile* result, QString* error) const {
    const auto now = files::read(catalog.file);
    if (!now) {
        *error = "The catalog file can't be read.";
        return false;
    }
    if (!edits::edit(*now, catalog.file, changes, &result->text, &result->catalog, error)) return false;
    if (result->text == *now || files::write(catalog.file, result->text)) return true;
    *error = "The catalog file can't be written.";
    return false;
}
