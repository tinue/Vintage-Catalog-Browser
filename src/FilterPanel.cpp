#include "FilterPanel.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "Text.hpp"
#include "Theme.hpp"

FilterPanel::FilterPanel(QWidget* parent) : Panel("Filter", parent) {
    setFixedWidth(226);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(12, 14, 6, 12);
    auto* scroll = new QScrollArea;
    scroll->setObjectName("filter");
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* inside = new QWidget;
    inside->setObjectName("inside");
    inside->setAttribute(Qt::WA_StyledBackground);
    auto* v = new QVBoxLayout(inside);
    v->setContentsMargins(0, 0, 6, 0);
    v->setSpacing(4);
    const auto combo = [&](const QString& name) {
        v->addWidget(fieldName(name));
        auto* c = new QComboBox;
        c->setAccessibleName(name);
        c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        v->addWidget(c);
        connect(c, &QComboBox::activated, this, &FilterPanel::edited);
        return c;
    };
    machine_ = combo("Machine");
    v->addSpacing(8);
    v->addWidget(fieldName("Category"));
    categories_ = new QVBoxLayout;
    categories_->setSpacing(0);
    v->addLayout(categories_);
    v->addSpacing(8);
    kind_ = combo("Type of program");
    kind_->addItems({"Any", "BASIC", "Machine code"});
    v->addSpacing(8);
    language_ = combo("Language");
    v->addSpacing(8);
    v->addWidget(fieldName("Only programs"));
    const auto check = [&](const QString& text) {
        auto* c = new QCheckBox(text);
        v->addWidget(c);
        connect(c, &QCheckBox::clicked, this, &FilterPanel::edited);
        return c;
    };
    bare_ = check("that need no extras");
    pictures_ = check("with pictures");
    help_ = check("with instructions");
    sound_ = check("without problems");
    v->addStretch();
    scroll->setWidget(inside);
    all->addWidget(scroll, 1);
    clear_ = button("Clear filters");
    connect(clear_, &QPushButton::clicked, this, &FilterPanel::cleared);
    auto* below = new QHBoxLayout;
    below->setContentsMargins(0, 4, 6, 0);
    below->addWidget(clear_);
    all->addLayout(below);
}

void FilterPanel::setCatalog(const Catalog* c) {
    catalog_ = c;
    clearLayout(categories_);
    buttons_.clear();
    const auto add = [&](const QString& id, const QString& heading) {
        auto* b = new CategoryButton(heading);
        categories_->addWidget(b);
        buttons_.append({id, b});
        connect(b, &QAbstractButton::clicked, this, &FilterPanel::edited);
    };
    add({}, "All");
    for (const Category& x : c->categories) add(x.id, x.heading);
    QStringList languages;
    for (const Program& p : c->programs)
        for (const Variant& v : p.variants) languages += v.language;
    languages.removeDuplicates();
    std::sort(languages.begin(), languages.end(), [](const QString& a, const QString& b) { return text::language(a) < text::language(b); });
    language_->clear();
    language_->addItem("Any", QString());
    for (const QString& l : languages) language_->addItem(text::language(l), l);
}

void FilterPanel::show(const Filter& f) {
    shown_ = f;
    if (!catalog_) return;
    const auto machines = f.perMachine(*catalog_);
    machine_->clear();
    machine_->addItem("All machines", QString());
    for (const QString& m : catalog_->machines()) machine_->addItem(QString("%1 (%2)").arg(m).arg(machines.value(m)), m);
    machine_->setCurrentIndex(qMax(0, machine_->findData(f.machine)));
    const auto categories = f.perCategory(*catalog_);
    for (const auto& [id, b] : buttons_) {
        b->setCount(categories.value(id));
        b->setChecked(id == f.category);
    }
    kind_->setCurrentIndex(f.kind);
    language_->setCurrentIndex(qMax(0, language_->findData(f.language)));
    bare_->setChecked(f.bare);
    pictures_->setChecked(f.pictures);
    help_->setChecked(f.help);
    sound_->setChecked(f.sound);
    clear_->setEnabled(f != Filter{});
}

void FilterPanel::edited() {
    Filter f = shown_;
    f.machine = machine_->currentData().toString();
    f.kind = Filter::Kind(kind_->currentIndex());
    f.language = language_->currentData().toString();
    for (const auto& [id, b] : buttons_)
        if (b->isChecked()) f.category = id;
    f.bare = bare_->isChecked();
    f.pictures = pictures_->isChecked();
    f.help = help_->isChecked();
    f.sound = sound_->isChecked();
    emit changed(f);
}
