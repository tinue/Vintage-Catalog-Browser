// About: the version with its build, and what a bug report needs.
#pragma once

#include <QDialog>

class AboutDialog : public QDialog {
    Q_OBJECT
public:
    explicit AboutDialog(QWidget* parent = nullptr);
    // "0.9.0 (pre-7fb686d)"; tools/build-id.cmake says what is in the parentheses.
    static QString version();
    // What Copy puts on the clipboard.
    static QString support();
};
