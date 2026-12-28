#include "Format.hpp"

#include <QFileInfo>
#include <QRegularExpression>

namespace format {

const QList<QByteArray> kEntry{"id", "name", "tagline", "abstract", "details", "screenshots", "outputs", "instructions", "documents",
    "category", "authors", "version", "year", "language", "homepage", "download", "source", "rights", "requires", "optional", "source-files", "presets", "files", "rating", "tested",
    "known-problem", "work", "load", "variants"};

const QStringList kMachines{"PC-1500", "PC-1500A", "PC-1500D", "PC-1501", "PC-1600", "PC-1245", "PC-1250", "PC-1250A", "PC-1251",
    "PC-1252", "PC-1253", "PC-1255", "PC-1260", "PC-1261", "PC-1262", "PC-1350", "PC-1350J", "PC-1360", "PC-1360K", "PC-1365",
    "PC-1365K", "PC-1401", "PC-1402", "PC-1403", "PC-1403H", "PC-1421", "PC-1425", "PC-1450", "PC-1460", "PC-1475", "PC-2500",
    "EL-5500II", "EL-5500III", "EL-5510", "EL-5520",
    "TI-58", "TI-58C", "TI-59"};

const QStringList kPapers{"pdf", "md", "txt", "png", "jpg", "jpeg"};

static QString suffix(const QString& file) { return QFileInfo(file).suffix().toLower(); }

bool isCalculator(const QString& machine) { return machine.startsWith("TI-"); }
QString calculatorPreset(const QString& machine) { return QString(machine).remove('-').toLower(); }
bool isKeystrokes(const QString& preset) { return QStringList{"ti58", "ti58c", "ti59"}.contains(suffix(preset)); }

std::optional<Step::Kind> kindOf(const QString& file) {
    static const QRegularExpression code("^(bin|\\w*ml)$");
    const QString s = suffix(file);
    if (s == "asm") return Step::Assembly;
    if (s == "bas" || s == "bbin" || s == "bbas") return Step::Basic;
    if (code.match(s).hasMatch()) return Step::MachineCode;
    return {};
}

bool isOnDrive(const QString& name) {
    static const QRegularExpression drive("^(S[123]|X|Y):[^:/]+$");
    return drive.match(name).hasMatch();
}

QString stateName(Work::State s) { return s ? kStates[s - Work::Ok] : QString(); }

std::optional<Work::State> stateOf(const QString& name) {
    for (int s = Work::Ok; s <= Work::GivenUp; ++s)
        if (stateName(Work::State(s)) == name) return Work::State(s);
    return {};
}

bool isId(const QString& s) {
    static const QRegularExpression id("^[a-z0-9]+(-[a-z0-9]+)*\\z");
    return id.match(s).hasMatch();
}

bool isPaper(const QString& file) { return kPapers.contains(suffix(file)); }

bool isUrl(const QString& s) {
    static const QRegularExpression url("^https?://[^\\s/]+\\.\\S+$", QRegularExpression::CaseInsensitiveOption);
    return url.match(s).hasMatch();
}

}  // namespace format
