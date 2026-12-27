#include "Form.hpp"

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QRegularExpression>

#include "FormParts.hpp"

QString stepName(Step::Kind kind) {
    static const char* const names[] = {"Load BASIC", "Load code", "Assemble", "Copy to drive", "Type", "You do"};
    return names[kind];
}

Form* Form::create(Kind kind, const Place& place) {
    switch (kind) {
        case About: return forms::about(place);
        case Instructions:
        case Source:
        case Preset: return forms::text(kind, place);
        case InstructionsLink:
        case SourceLink: return forms::link(kind, place);
        case Manual: return forms::manual(place);
        case Setup: return forms::setup(place);
    }
    return nullptr;
}

bool Form::complete() {
    tried_ = true;
    return check();
}

void Form::edited() {
    if (tried_) check();
    emit changed();
}

QScrollArea* Form::scrolled(QLayout* rows) {
    auto* outside = new QVBoxLayout(this);
    outside->setContentsMargins(0, 0, 0, 0);
    rows->setContentsMargins(0, 12, 14, 12);
    QScrollArea* area = scrollArea(rows);
    outside->addWidget(area);
    return area;
}

QString Form::besideProgram() const {
    static const QRegularExpression suffix("\\.[^./]*$");
    for (const Step& s : edition().load)
        if (s.isFile()) return QString(s.text).remove(suffix);
    if (!edition().presets.isEmpty()) return QString(edition().presets.first()).remove(suffix);
    return program().id;
}

QString Form::wrongFile(const QString& typed, const QStringList& named) const {
    if (typed.isEmpty()) return "Choose a file.";
    if (named.contains(typed)) return {};
    if (typed.contains('\\')) return "A path has / between its parts.";
    if (!edits::writable(typed)) return "The catalog can't hold this name.";
    return QFileInfo(place_.catalog->path(typed)).isFile() ? "" : "There is no such file.";
}

QString Form::choose(const QString& now, const QString& what) {
    const QString file = now.isEmpty() || now.contains("://") ? QString() : place_.catalog->path(now);
    const QString folder = QFileInfo(file).dir().exists() && !file.isEmpty() ? file : QFileInfo(place_.catalog->file).path();
    const QString chosen = QFileDialog::getOpenFileName(this, "Choose a File", folder, what);
    return chosen.isEmpty() ? QString() : place_.catalog->named(chosen);
}
