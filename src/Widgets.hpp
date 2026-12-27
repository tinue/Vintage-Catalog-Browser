// The design's own parts, painted.
#pragma once

#include <QAbstractButton>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>

class QLayout;

// A group box with its title on the frame.
class Panel : public QGroupBox {
    Q_OBJECT
public:
    explicit Panel(const QString& title = {}, QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent*) override;
};

// A picture with its caption's text for screen readers: a display in its frame, or a print on paper.
class PictureView : public QWidget {
    Q_OBJECT
public:
    PictureView(const QString& file, const QString& caption, int highest, QWidget* parent = nullptr);
    static bool there(const QString& file);
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return {80, 20}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QSizeF paper(int w) const;
    QString file_;
    int highest_;
};

// A category with its count.
class CategoryButton : public QAbstractButton {
    Q_OBJECT
public:
    CategoryButton(const QString& heading, QWidget* parent = nullptr);
    void setCount(int n);
    int count() const { return count_; }
    QSize sizeHint() const override { return {180, 26}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    int count_ = 0;
};

// One edition of a program.
class EditionCard : public QAbstractButton {
    Q_OBJECT
public:
    EditionCard(const QString& name, const QString& tagline, const QString& needs, QWidget* parent = nullptr);
    QSize sizeHint() const override { return {300, tagline_.isEmpty() ? 34 : 50}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QString tagline_, needs_;
};

// The dot of the status bar.
class Dot : public QWidget {
    Q_OBJECT
public:
    explicit Dot(QWidget* parent = nullptr);
    void setOn(bool on);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    bool on_ = false;
};

// A button of the design: "plain", "primary", "tab", or "left" and "right" of a pair.
QPushButton* button(const QString& text, const char* look = "plain");
// A label of a named style ("lcd", "small", "pill", "warning") that wraps.
QLabel* label(const char* style, const QFont& font, const QString& text = {});
// The heading of a field.
QLabel* fieldName(const QString& text);
QWidget* rule();
// Takes all widgets out and deletes them later: one may be what was clicked.
void clearLayout(QLayout* layout);
