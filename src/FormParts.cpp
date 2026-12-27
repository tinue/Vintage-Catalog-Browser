#include "FormParts.hpp"

#include <QComboBox>
#include <QFile>
#include <QTextDocument>

#include "Preset.hpp"
#include "Text.hpp"

namespace forms {

QLineEdit* lineEdit(const QString& name, const QString& text, bool mono) {
    auto* e = new QLineEdit(text);
    e->setAccessibleName(name);
    if (mono) e->setFont(theme::mono(12));
    e->setMinimumHeight(26);
    e->setTextMargins(5, 0, 5, 0);
    e->setMinimumWidth(60);
    e->setCursorPosition(0);
    return e;
}

QComboBox* scope(const QString& edition, const QString& now) {
    auto* b = choice("For", 9);
    b->addItem("All editions", QString());
    b->addItem("This edition", edition);
    b->setCurrentIndex(b->findData(now));
    return b;
}

QPushButton* small(const QString& sign, const QString& name) {
    auto* b = button(sign, "square");
    b->setAccessibleName(name);
    b->setToolTip(name);
    return b;
}

void setWrong(QWidget* w, bool on) { theme::set(w, "bad", on); }

QVBoxLayout* column(QWidget* w, int spacing) {
    auto* v = w ? new QVBoxLayout(w) : new QVBoxLayout;
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(spacing);
    return v;
}

QHBoxLayout* row(int spacing) {
    auto* h = new QHBoxLayout;
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(spacing);
    return h;
}

QVBoxLayout* titled(const QString& title, QWidget* w) {
    auto* v = column();
    v->addWidget(fieldName(title));
    v->addWidget(w);
    return v;
}

QLabel* hint(const QString& text) { return label("small", theme::body(12), text); }

QLabel* wrongLabel(const QString& text) {
    QLabel* l = label("wrong", theme::body(12), text);
    l->hide();
    return l;
}

bool tell(QLabel* l, const QString& why) {
    l->setText(why);
    l->setVisible(!why.isEmpty());
    return why.isEmpty();
}

QString typed(const QPlainTextEdit* e) {
    QString s = e->document()->toRawText();
    return s.replace(QChar(QChar::ParagraphSeparator), '\n').replace(QChar(QChar::LineSeparator), '\n');
}

QString wrongLanguages(const QString& s) {
    for (const QString& l : edits::split(s))
        if (text::languageCode(l).isEmpty()) return QString("“%1” is not a language. For example English, German").arg(l);
    return {};
}

QStringList languageCodes(const QString& s) {
    QStringList all;
    for (const QString& l : edits::split(s)) all += text::languageCode(l);
    all.removeDuplicates();
    return all;
}

void fromHeader(const QString& file, QString* address, QString* start) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return;
    const preset::Header h = preset::header(f.read(64));
    if (!h.address) return;
    *address = edits::hex(h.address);
    *start = edits::hex(h.start);
}

}  // namespace forms
