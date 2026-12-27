#include "CatalogFile.hpp"

#include "TextFile.hpp"

bool CatalogFile::read(const QString& file, CatalogFile* out, QString* error) {
    const auto data = files::read(file, error);
    if (!data) return false;
    out->text = *data;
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

bool CatalogFile::save(const QList<edits::Change>& changes, CatalogFile* result, QString* error) const {
    return save([&](const Catalog&) { return std::optional(changes); }, result, error);
}
