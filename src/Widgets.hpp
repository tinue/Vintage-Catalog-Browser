// The design's own parts, painted.
#pragma once

#include <QAbstractButton>
#include <QGroupBox>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <functional>

#include "Catalog.hpp"
#include "Pictures.hpp"

class QComboBox;
class QMenu;
class QScrollArea;
namespace theme { struct Colours; }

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
    // `machines`: those it may show the display of.
    PictureView(const QString& file, const QString& caption, int highest, const QStringList& machines, QWidget* parent = nullptr);
    // One that is in no file yet.
    PictureView(const QImage& picture, const QString& caption, int highest, const QStringList& machines, QWidget* parent = nullptr);
    static bool there(const QString& file);
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return {80, 20}; }

protected:
    bool event(QEvent* e) override;
    void paintEvent(QPaintEvent*) override;

private:
    QSizeF paper(int w) const;
    QSizeF display(const pictures::Glass& g, int w) const;   // with its frame
    pictures::Shown look() const;
    QString file_;
    pictures::Shown pasted_;   // if there is no file
    QStringList machines_;
    int highest_;
};

// A category with its count.
class CategoryButton : public QAbstractButton {
    Q_OBJECT
public:
    // `star`: the favorites, with a star before them and a line below.
    CategoryButton(const QString& heading, bool star = false, QWidget* parent = nullptr);
    void setCount(int n);
    int count() const { return count_; }
    QSize sizeHint() const override { return {180, star_ ? kHigh + 9 : kHigh}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    static constexpr int kHigh = 26;
    int count_ = 0;
    bool star_;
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

// Five stars to rate with: a click sets the rating, one on the same star takes it away. Keys: 0 to 5, arrows, Delete.
class Stars : public QWidget {
    Q_OBJECT
public:
    explicit Stars(QWidget* parent = nullptr);
    void setRating(int stars);
    int rating() const { return rating_; }
    void setBrief(bool on);   // without the words "Not rated"
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }
    QRect star(int n) const;   // from 1 on

signals:
    void rated(int stars);

protected:
    bool event(QEvent*) override;
    void paintEvent(QPaintEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void leaveEvent(QEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void focusInEvent(QFocusEvent*) override;

private:
    int at(const QPoint& p) const;   // 0: beside them
    int rating_ = 0, over_ = 0;
    bool brief_ = false, byKeys_ = false;   // reached with the keyboard: shows the focus
};

// One part of the work with its state, and the menu to change it.
class PartButton : public QAbstractButton {
    Q_OBJECT
public:
    enum Size { Wide, Narrow, Narrowest };   // with the state in words; without; and closer
    explicit PartButton(Work::Part part, QWidget* parent = nullptr);
    void setState(Work::State s);
    void setSize(Size s);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return {24, sizeHint().height()}; }
    QMenu* menu() const { return menu_; }

signals:
    void changed(Work::State s);

protected:
    void paintEvent(QPaintEvent*) override;
    void keyPressEvent(QKeyEvent*) override;

private:
    void open();
    QFont font() const;
    Work::State state_ = Work::Unchecked;
    Size size_ = Wide;
    QMenu* menu_;
};

// The four parts beside each other, as large as there is room.
class PartsRow : public QWidget {
    Q_OBJECT
public:
    explicit PartsRow(QWidget* parent = nullptr);
    void show(const Work& w);
    PartButton* part(Work::Part p) const { return parts_[p]; }

signals:
    void changed(Work::Part p, Work::State s);

protected:
    void resizeEvent(QResizeEvent*) override;

private:
    PartButton* parts_[Work::kParts];
};

// The owner's marks in words and as painted.
namespace mark {
QString word(Work::State s);         // "To do"
QString word(Program::Status s);
QString part(Work::Part p);          // "Documentation"
QString stars(int n);                // "4 stars"
void paint(QPainter& p, const QRectF& box, Work::State s, const theme::Colours& c);
void paint(QPainter& p, const QRectF& box, Program::Status s, const theme::Colours& c);
// The five small ones of a list row.
inline constexpr QSize kStars{59, 11};
void paintStars(QPainter& p, const QPoint& at, int rating, const theme::Colours& c);
}  // namespace mark

// Widgets beside each other, in as many rows as they need.
class FlowLayout : public QLayout {
public:
    FlowLayout(QWidget* parent, int spacing);
    ~FlowLayout() override;
    void addItem(QLayoutItem* i) override { items_ += i; }
    int count() const override { return int(items_.size()); }
    QLayoutItem* itemAt(int i) const override { return items_.value(i); }
    QLayoutItem* takeAt(int i) override { return i >= 0 && i < items_.size() ? items_.takeAt(i) : nullptr; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return arrange({0, 0, w, 0}, false); }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override;
    void setGeometry(const QRect& r) override;

private:
    int arrange(const QRect& r, bool move) const;   // the height
    QList<QLayoutItem*> items_;
};

// What a tab says that has nothing to show, and what to do about it.
QWidget* emptyState(const QString& title, const QStringList& paragraphs, const QList<QPair<QString, std::function<void()>>>& buttons);

// A button of the design: "plain", "primary", "save", "square" and "bare" (a sign), "tab", or "left" and "right" of a pair.
QPushButton* button(const QString& text, const char* look = "plain");
// A label of a named style ("lcd", "small", "wrong", "warning") that wraps.
QLabel* label(const char* style, const QFont& font, const QString& text = {});
// The heading of a field.
QLabel* fieldName(const QString& text);
QWidget* rule();
// A drop-down that is no wider than its layout wants; `letters`: at least so many have room.
QComboBox* choice(const QString& name, int letters = 0);
// Rows that scroll, on the ground of the panel.
QScrollArea* scrollArea(QLayout* rows);
// Takes all widgets out and deletes them later: one may be what was clicked.
void clearLayout(QLayout* layout);
