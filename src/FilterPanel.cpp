#include "FilterPanel.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QScrollArea>
#include <QVBoxLayout>

#include "Text.hpp"
#include "Theme.hpp"

FilterPanel::FilterPanel(QWidget* parent) : Panel("Filter", parent) {
    setFixedWidth(226);
    auto* all = new QVBoxLayout(this);
    all->setContentsMargins(12, 14, 6, 12);
    auto* v = new QVBoxLayout;
    v->setContentsMargins(0, 0, 6, 0);
    v->setSpacing(4);
    const auto combo = [&](const QString& name, QVBoxLayout* to) {
        to->addWidget(fieldName(name));
        QComboBox* c = choice(name);
        to->addWidget(c);
        connect(c, &QComboBox::activated, this, &FilterPanel::edited);
        return c;
    };
    machine_ = combo("Machine", v);
    v->addSpacing(8);
    v->addWidget(fieldName("Category"));
    categories_ = new QVBoxLayout;
    categories_->setSpacing(0);
    v->addLayout(categories_);
    v->addSpacing(8);
    kind_ = combo("Type of program", v);
    v->addSpacing(8);
    language_ = combo("Language", v);
    v->addSpacing(8);
    auto* pair = new QHBoxLayout;
    pair->setSpacing(8);
    v->addLayout(pair);
    v->addSpacing(8);
    const auto half = [&](const QString& name) {
        auto* column = new QVBoxLayout;
        column->setSpacing(4);
        pair->addLayout(column, 1);
        QComboBox* c = combo(name, column);
        c->setAttribute(Qt::WA_LayoutUsesWidgetRect);
        return c;
    };
    rating_ = half("Rating");
    rating_->addItem("Any", 0);
    rating_->addItem("5 stars", 5);
    for (int n = 4; n > 0; --n) rating_->addItem(QString("At least %1").arg(n), n);
    rating_->addItem("Not rated", Filter::kNotRated);
    status_ = half("Status");
    status_->addItem("Any", -1);
    for (const auto s : {Program::New, Program::Started, Program::Todo, Program::Done}) status_->addItem(mark::word(s), int(s));
    v->addWidget(fieldName("Only programs"));
    const auto check = [&](const QString& text, bool Filter::*wanted) {
        auto* c = new QCheckBox(text);
        v->addWidget(c);
        connect(c, &QCheckBox::clicked, this, &FilterPanel::edited);
        checks_.append({c, wanted});
    };
    check("that need no extras", &Filter::bare);
    check("with pictures", &Filter::pictures);
    check("with instructions", &Filter::help);
    check("without problems", &Filter::sound);
    check("never launched", &Filter::neverLaunched);
    check("with their own preset", &Filter::ownPreset);
    v->addStretch();
    all->addWidget(scrollArea(v), 1);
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
        auto* b = new CategoryButton(heading, id == Filter::kFavorites);
        categories_->addWidget(b);
        buttons_.append({id, b});
        connect(b, &QAbstractButton::clicked, this, &FilterPanel::edited);
    };
    add(Filter::kFavorites, "Favorites");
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

void FilterPanel::show(const Filter& f, const Filter::Launched& launched) {
    shown_ = f;
    if (!catalog_) return;
    const auto machines = f.perMachine(*catalog_, launched);
    machine_->clear();
    machine_->addItem("All machines", QString());
    for (const QString& m : catalog_->machines()) machine_->addItem(QString("%1 (%2)").arg(m).arg(machines.value(m)), m);
    machine_->setCurrentIndex(qMax(0, machine_->findData(f.machine)));
    const auto categories = f.perCategory(*catalog_, launched);
    for (const auto& [id, b] : buttons_) {
        b->setCount(categories.value(id));
        b->setChecked(id == f.category);
    }
    const auto kinds = f.perKind(*catalog_, launched);
    kind_->clear();
    kind_->addItem("Any", Filter::Any);
    // Those in the middle are part of the one above them.
    for (const auto& [k, name] : std::initializer_list<QPair<Filter::Kind, const char*>>{{Filter::WithProgram, "With a program"},
             {Filter::Basic, "\u2003BASIC"}, {Filter::Code, "\u2003Machine code"},
             {Filter::Keystrokes, "\u2003Keystroke program"}, {Filter::PresetOnly, "Preset only"}})
        kind_->addItem(QString("%1 (%2)").arg(QString::fromUtf8(name)).arg(kinds.value(k)), k);
    kind_->setCurrentIndex(kind_->findData(f.kind));
    language_->setCurrentIndex(qMax(0, language_->findData(f.language)));
    for (const auto& [box, wanted] : checks_) box->setChecked(f.*wanted);
    rating_->setCurrentIndex(rating_->findData(f.rating));
    status_->setCurrentIndex(status_->findData(f.status ? int(*f.status) : -1));
    clear_->setEnabled(f != Filter{});
}

void FilterPanel::edited() {
    Filter f = shown_;
    f.machine = machine_->currentData().toString();
    f.kind = Filter::Kind(kind_->currentData().toInt());
    f.language = language_->currentData().toString();
    for (const auto& [id, b] : buttons_)
        if (b->isChecked()) f.category = id;
    for (const auto& [box, wanted] : checks_) f.*wanted = box->isChecked();
    f.rating = rating_->currentData().toInt();
    const int status = status_->currentData().toInt();
    f.status = status < 0 ? std::nullopt : std::optional(Program::Status(status));
    emit changed(f);
}
