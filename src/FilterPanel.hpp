// The column at the left.
#pragma once

#include "Filter.hpp"
#include "Widgets.hpp"

class QCheckBox;
class QComboBox;
class QVBoxLayout;

class FilterPanel : public Panel {
    Q_OBJECT
public:
    explicit FilterPanel(QWidget* parent = nullptr);
    void setCatalog(const Catalog* c);
    // Shows it, with the counts it leads to.
    void show(const Filter& f);

signals:
    void changed(const Filter& f);   // by the user; `search` is as it was shown
    void cleared();

private:
    void edited();
    const Catalog* catalog_ = nullptr;
    Filter shown_;
    QComboBox *machine_, *kind_, *language_, *rating_, *status_;
    QVBoxLayout* categories_;
    QList<QPair<QString, CategoryButton*>> buttons_;
    QCheckBox *bare_, *pictures_, *help_, *sound_, *neverLaunched_, *ownPreset_;
    QPushButton* clear_;
};
