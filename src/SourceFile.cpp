#include "SourceFile.hpp"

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

QList<SourceFile> SourceFile::presets(const Catalog& c, const Variant& v) {
    QList<SourceFile> all;
    for (int i = 0; i < v.presets.size(); ++i) all.append({Yaml, i, c.path(v.presets[i]), {}});
    return all;
}
