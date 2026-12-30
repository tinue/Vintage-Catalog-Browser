// For checks on a whole catalog, without a window:
//   catalog-tool json <catalog>               what the program read, as JSON (tools/compare_catalog.py)
//   catalog-tool presets <catalog> <folder>   the preset of each variant and machine, and `launches.json`: how
//                                             each is launched, or why not (tools/run_presets.py)
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>

#include "CatalogFile.hpp"
#include "Format.hpp"
#include "Preset.hpp"
#include "TextFile.hpp"

static QJsonArray list(const QStringList& l) { return QJsonArray::fromStringList(l); }

static QJsonArray pictures(const QList<Picture>& l) {
    QJsonArray a;
    for (const Picture& p : l) a.append(QJsonObject{{"file", p.file}, {"caption", p.caption}});
    return a;
}

static QJsonArray documents(const QList<Document>& l) {
    QJsonArray a;
    for (const Document& d : l)
        a.append(QJsonObject{d.url.isEmpty() ? qMakePair(QString("file"), QJsonValue(d.file)) : qMakePair(QString("url"), QJsonValue(d.url)),
                             {"title", d.title}, {"language", list(d.language)}});
    return a;
}

static QJsonValue json(int n) { return n; }
static QJsonValue json(const QString& s) { return s; }
static QJsonValue json(const QStringList& l) { return list(l); }

static QJsonObject hardware(const Hardware& h) {
    QJsonObject o;
    format::each(h, [&](const char* key, const auto& value) { o[key] = json(value); });
    return o;
}

static QJsonObject step(const Step& s) {
    QJsonObject o{{format::kSteps[s.kind], s.text}};
    if (s.address) o["address"] = qint64(*s.address);
    if (s.start) o["start"] = qint64(*s.start);
    for (const auto& [key, value] : QList<QPair<const char*, QString>>{{"mode", s.mode}, {"as", s.as}} + s.modules())
        if (!value.isEmpty()) o[key] = value;
    QJsonObject defines;
    for (const auto& [name, value] : s.defines) defines[name] = value;
    if (!defines.isEmpty()) o["defines"] = defines;
    return o;
}

static QJsonObject work(const Work& w) {
    QJsonObject o;
    for (int i = 0; i < Work::kParts; ++i)
        if (w.parts[i]) o[format::kParts[i]] = format::stateName(w.parts[i]);
    if (!w.note.isEmpty()) o["note"] = w.note;
    return o;
}

static QJsonObject json(const Catalog& c) {
    QJsonArray folders, categories, programs;
    for (const Folder& x : c.folders) folders.append(QJsonArray{x.name, x.path});
    for (const Category& x : c.categories) categories.append(QJsonArray{x.id, x.heading});
    for (const Program& p : c.programs) {
        QJsonArray variants;
        for (const Variant& v : p.variants) {
            QJsonArray load;
            for (const Step& s : v.load) load.append(step(s));
            variants.append(QJsonObject{{"id", v.id}, {"name", v.name}, {"tagline", v.tagline}, {"details", v.details},
                {"instructions", v.instructions}, {"screenshots", pictures(v.screenshots)}, {"outputs", pictures(v.outputs)},
                {"documents", documents(v.documents)}, {"authors", list(v.authors)}, {"language", list(v.language)}, {"version", v.version}, {"year", v.year},
                {"homepage", v.homepage}, {"download", v.download}, {"source", v.source}, {"rights", v.rights}, {"requires", hardware(v.needs)}, {"optional", hardware(v.optional)},
                {"load", load}, {"presets", list(v.presets)}, {"source-files", list(v.sourceFiles)}, {"files", list(v.files)}, {"tested", list(v.tested)}, {"known-problem", v.knownProblem},
                {"work", work(v.work)}});
        }
        programs.append(QJsonObject{{"id", p.id}, {"name", p.name}, {"tagline", p.tagline}, {"abstract", p.abstract},
            {"details", p.details}, {"instructions", p.instructions}, {"category", p.category},
            {"screenshots", pictures(p.screenshots)}, {"outputs", pictures(p.outputs)}, {"documents", documents(p.documents)},
            {"variants", variants}, {"rating", p.rating}});
    }
    return {{"catalog-id", c.id}, {"catalog-name", c.name}, {"description", c.description}, {"folders", folders}, {"categories", categories}, {"programs", programs}};
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    const QStringList a = app.arguments().mid(1);
    if (!(a.size() == 2 && a[0] == "json") && !(a.size() == 3 && a[0] == "presets")) {
        fputs("usage: catalog-tool json <catalog> | presets <catalog> <folder>\n", stderr);
        return 2;
    }
    CatalogFile f;
    QString error;
    if (!CatalogFile::read(a[1], &f, &error)) {
        fprintf(stderr, "%s: %s\n", qPrintable(a[1]), qPrintable(error));
        return 1;
    }
    const Catalog& c = f.catalog;
    if (a[0] == "json") {
        fputs(QJsonDocument(json(c)).toJson().constData(), stdout);
        return 0;
    }
    const QDir folder(a[2]);
    if (!folder.mkpath(".")) return 1;
    QJsonArray launches;
    for (const Program& p : c.programs)
        for (const Variant& v : p.variants)
            for (const QString& m : v.needs.machines) {
                const Launch l = preset::plan(c, p, v, m);
                QString file;
                if (!preset::write(l, folder.path(), &file, &error)) return 1;
                launches.append(QJsonObject{{"program", p.id}, {"variant", v.id}, {"machine", m}, {"preset", file},
                    {"generated", !l.text.isEmpty()}, {"refusal", l.refusal}, {"tested", list(v.tested)},
                    {"other", v.needs.other}, {"known-problem", v.knownProblem}});
            }
    return files::write(folder.filePath("launches.json"), QJsonDocument(launches).toJson()) ? 0 : 1;
}
