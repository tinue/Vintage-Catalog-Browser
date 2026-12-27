// The files that a program is loaded from: listings and assembly sources, with their line numbers in a column of their own.
#pragma once

#include <QPlainTextEdit>

#include "EditForms.hpp"
#include "Listing.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

class ListingEdit : public QPlainTextEdit {
    Q_OBJECT
public:
    explicit ListingEdit(QWidget* parent = nullptr);
    void show(const Listing& l);
    int find(const QString& text);           // marks the lines with it and shows the first; how many
    bool goTo(const QString& number);        // marks that line and shows it
    QString markedLine() const { return at_; }
    void paintNumbers(QPaintEvent* e);

protected:
    QMimeData* createMimeDataFromSelection() const override;
    void resizeEvent(QResizeEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    QString jumpAt(const QPoint& p) const;   // the line number to go to, or empty
    void mark();
    Listing listing_;
    QString find_, at_;
    QWidget* numbers_;
};

class SourceView : public QWidget {
    Q_OBJECT
public:
    explicit SourceView(QWidget* parent = nullptr);
    // `links`: with the button that names another file. `step`: whose file to show, if it is there.
    void show(const QList<SourceFile>& files, bool links, int step = -1);
    // A text that is only read here.
    void show(const QString& name, const QString& about, const Listing& text);
    std::optional<SourceFile> current() const;
    ListingEdit* listing() const { return edit_; }
    // Why the file can't be edited; empty: it can.
    QString readOnly() const { return readOnly_; }

signals:
    void linkWanted();
    void opened();   // another file is shown

private:
    void open();
    void explain(const QString& title, const QStringList& paragraphs, const QString& button);
    void info();
    QComboBox* files_;
    QList<SourceFile> all_;
    bool links_ = false;
    QLabel *name_, *info_;
    QPushButton* link_;
    QWidget* why_;   // there is nothing to read
    QVBoxLayout* whyRows_;
    QLineEdit* find_;
    ListingEdit* edit_;
    QString about_, readOnly_;
};
