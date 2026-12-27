// What the forms are made of.
#pragma once

#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

#include "Form.hpp"
#include "Theme.hpp"
#include "Widgets.hpp"

class QComboBox;

namespace forms {

Form* about(const Form::Place& place);
Form* text(Form::Kind kind, const Form::Place& place);   // Instructions, Source, Preset
Form* link(Form::Kind kind, const Form::Place& place);   // InstructionsLink, SourceLink
Form* manual(const Form::Place& place);
Form* setup(const Form::Place& place);

inline constexpr auto kSources = "Programs (*.bas *.asm *.bin *.bbin *.bbas);;All files (*)";

QLineEdit* lineEdit(const QString& name, const QString& text, bool mono = false);
// "All editions" or "This edition"; the data is the ID of the variant.
QComboBox* scope(const QString& edition, const QString& now);
QPushButton* small(const QString& sign, const QString& name);
void setWrong(QWidget* w, bool on);
QVBoxLayout* column(QWidget* w = nullptr, int spacing = 3);
QHBoxLayout* row(int spacing = 6);
QVBoxLayout* titled(const QString& title, QWidget* w);
QLabel* hint(const QString& text);
// What is wrong, hidden until there is something.
QLabel* wrongLabel(const QString& text = {});
// True if nothing is wrong.
bool tell(QLabel* l, const QString& why);
// The text as it was typed: toPlainText would turn special spaces into plain ones.
QString typed(const QPlainTextEdit* e);
QString wrongLanguages(const QString& s);
QStringList languageCodes(const QString& s);
// The address and start that a file says itself.
void fromHeader(const QString& file, QString* address, QString* start);

// A text field with its name above, and below it a hint or what is wrong.
class Field : public QWidget {
public:
    // `rows`: 0 for one line.
    Field(const QString& title, const QString& text, int rows, std::function<void()> edited) {
        auto* v = column(this);
        v->addWidget(fieldName(title));
        if (rows) {
            area_ = new QPlainTextEdit(text);
            area_->setObjectName("area");
            area_->setAccessibleName(title);
            area_->setFont(theme::body(13));
            area_->setTabChangesFocus(true);
            area_->setFixedHeight(QFontMetrics(area_->font()).lineSpacing() * rows + 20);
            v->addWidget(area_);
            connect(area_, &QPlainTextEdit::textChanged, this, edited);
        } else {
            line_ = lineEdit(title, text);
            v->addWidget(line_);
            connect(line_, &QLineEdit::textChanged, this, edited);
        }
        hint_ = forms::hint({});
        hint_->hide();
        v->addWidget(hint_);
        v->addStretch();
    }
    QString text() const { return area_ ? typed(area_) : line_->text(); }
    QWidget* editor() const { return area_ ? static_cast<QWidget*>(area_) : line_; }
    void setText(const QString& s) { area_ ? area_->setPlainText(s) : line_->setText(s); }
    void setPlaceholder(const QString& s) { area_ ? area_->setPlaceholderText(s) : line_->setPlaceholderText(s); }
    void setHint(const QString& s) {
        help_ = s;
        tell(wrong_);
    }
    // True if nothing is wrong.
    bool tell(const QString& wrong) {
        wrong_ = wrong;
        theme::setStyle(hint_, wrong.isEmpty() ? "small" : "wrong");
        hint_->setText(wrong.isEmpty() ? help_ : wrong);
        hint_->setVisible(!hint_->text().isEmpty());
        setWrong(editor(), !wrong.isEmpty());
        return wrong.isEmpty();
    }

private:
    QLineEdit* line_ = nullptr;
    QPlainTextEdit* area_ = nullptr;
    QLabel* hint_;
    QString help_, wrong_;
};

}  // namespace forms
