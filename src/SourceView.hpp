// The BASIC listings of a program, with their line numbers in a column of their own.
#pragma once

#include <QPlainTextEdit>

#include "Listing.hpp"

class QComboBox;
class QLabel;
class QLineEdit;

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
    void show(const QStringList& files);
    ListingEdit* listing() const { return edit_; }

private:
    void open(const QString& file);
    void info();
    QComboBox* files_;
    QLabel *name_, *info_;
    QLineEdit* find_;
    ListingEdit* edit_;
    QString about_;
};
