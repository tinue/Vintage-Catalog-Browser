#include "SourceFile.hpp"

#include <QFileInfo>

#include "Format.hpp"
#include "Listing.hpp"
#include "TextFile.hpp"

QList<SourceFile> SourceFile::programs(const Catalog& c, const Variant& v) {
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

// The format of a needed file, by its name and what is in it.
static SourceFile::Format formatOf(const QString& file) {
    const QByteArray data = files::read(file).value_or(QByteArray());   // a missing one says so
    if (data.contains('\0')) return SourceFile::Binary;
    const QString suffix = QFileInfo(file).suffix().toLower();
    if (suffix == "yaml" || suffix == "yml" || suffix.startsWith("pc") || format::isKeystrokes(file)) return SourceFile::Yaml;
    if (suffix == "asm") return SourceFile::Assembly;
    if (suffix == "bas" && Listing::is(data)) return SourceFile::Basic;
    return SourceFile::Plain;
}

QList<SourceFile> SourceFile::presets(const Catalog& c, const Variant& v) {
    QList<SourceFile> all;
    for (int i = 0; i < v.presets.size(); ++i) all.append({Yaml, i, c.path(v.presets[i]), {}});
    for (const QString& named : v.files) {
        const QString file = c.path(named);
        all.append({formatOf(file), int(all.size()), file, {}, true});
    }
    return all;
}
