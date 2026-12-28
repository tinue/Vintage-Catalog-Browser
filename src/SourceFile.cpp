#include "SourceFile.hpp"

#include <QFileInfo>

#include "Format.hpp"
#include "Listing.hpp"
#include "TextFile.hpp"

// The format of a file that a list names, by its name and what is in it.
static SourceFile::Format formatOf(const QString& file) {
    const auto data = files::read(file);   // a missing one says so
    const QString suffix = QFileInfo(file).suffix().toLower();
    if (suffix == "bin") return SourceFile::Code;
    if (suffix == "bas") return !data || Listing::is(*data) ? SourceFile::Basic : SourceFile::Tokenized;
    if (data && data->contains('\0')) return SourceFile::Binary;
    if (suffix == "yaml" || suffix == "yml" || suffix.startsWith("pc") || format::isKeystrokes(file)) return SourceFile::Yaml;
    if (suffix == "asm") return SourceFile::Assembly;
    return SourceFile::Plain;
}

static QList<SourceFile> listed(const Catalog& c, const QStringList& names, SourceFile::Role role) {
    QList<SourceFile> all;
    for (int i = 0; i < names.size(); ++i) {
        const QString file = c.path(names[i]);
        all.append({role == SourceFile::Preset ? SourceFile::Yaml : formatOf(file), i, file, {}, role});
    }
    return all;
}

QList<SourceFile> SourceFile::programs(const Catalog& c, const Variant& v) {
    if (!v.sourceFiles.isEmpty()) return listed(c, v.sourceFiles, Listed);
    QList<SourceFile> all;
    for (int i = 0; i < v.load.size(); ++i) {
        const Step& s = v.load[i];
        const QString file = c.path(s.text);
        if (s.kind == Step::Assembly) all.append({Assembly, i, file, {}});
        else if (s.kind == Step::MachineCode) all.append({Code, i, file, {}});
        else if (s.kind == Step::Basic) {
            const auto data = files::read(file);
            all.append({!data || Listing::is(*data) ? Basic : Tokenized, i, file, {}});   // a missing one says so
        }
    }
    if (const QStringList typed = v.typedProgram(); !typed.isEmpty()) all.append({Typed, 0, {}, typed});
    return all;
}

QList<SourceFile> SourceFile::presets(const Catalog& c, const Variant& v) { return listed(c, v.presets, Preset); }

QList<SourceFile> SourceFile::related(const Catalog& c, const Variant& v) { return listed(c, v.files, Related); }
