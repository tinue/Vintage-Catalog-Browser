// The documents of a program. A PDF is also shown here, if Qt was built with its PDF module.
#pragma once

#include "Catalog.hpp"

#include <QWidget>

class QVBoxLayout;

class ManualView : public QWidget {
    Q_OBJECT
public:
    explicit ManualView(QWidget* parent = nullptr);
    void show(const Catalog& c, const QList<Document>& documents);

private:
    void showPdf(const QString& file);
    QVBoxLayout* rows_;
    QWidget* pdf_ = nullptr;
};
