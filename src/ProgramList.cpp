#include "ProgramList.hpp"

#include <QPainter>
#include <QStyledItemDelegate>

#include "Pictures.hpp"
#include "Theme.hpp"
#include "Widgets.hpp"

void ProgramModel::show(const Catalog* c, const QList<const Program*>& programs, const QString& machine) {
    beginResetModel();
    catalog_ = c;
    programs_ = programs;
    machine_ = machine;
    endResetModel();
}

QString ProgramModel::displayOf(const Catalog& c, const Program& p, const QString& machine) {
    QList<Picture> all;
    for (int i : p.variantsFor(machine)) all += p.variants[i].screenshots;
    for (const Picture& x : all + p.screenshots)
        if (const QString file = c.path(x.file); pictures::get(file).display) return file;
    return {};
}

QVariant ProgramModel::data(const QModelIndex& i, int role) const {
    const Program* p = at(i.row());
    if (!p) return {};
    switch (role) {
        case Qt::DisplayRole: return p->name;
        case Qt::ToolTipRole: return p->tagline;
        case Qt::AccessibleDescriptionRole: return QString("%1. %2. %3").arg(p->tagline, mark::word(p->status()), mark::stars(p->rating));
        case Status: return p->status();
        case Rating: return p->rating;
        case Display: return displayOf(*catalog_, *p, machine_);
        default: return {};
    }
}

int ProgramModel::rowOf(const QString& id) const {
    for (int i = 0; i < programs_.size(); ++i)
        if (programs_[i]->id == id) return i;
    return -1;
}

namespace {

class RowDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {200, 50}; }
    void paint(QPainter* p, const QStyleOptionViewItem& o, const QModelIndex& i) const override {
        const bool on = o.state & QStyle::State_Selected;
        const auto c = on ? theme::colours().onSelected() : theme::colours();
        p->save();
        p->fillRect(o.rect, on ? c.selected : i.row() % 2 ? c.altRow : c.field);
        QRect in = o.rect.adjusted(8, 6, -8, -6);
        mark::paint(*p, QRectF(in.left(), o.rect.center().y() - 6, 14, 14), Program::Status(i.data(ProgramModel::Status).toInt()), c);
        in.setLeft(in.left() + 22);
        if (const QString file = i.data(ProgramModel::Display).toString(); !file.isEmpty()) {
            const QRect box(in.right() - 161, o.rect.center().y() - 18, 162, 38);
            p->setRenderHint(QPainter::Antialiasing);
            p->setPen(Qt::NoPen);
            p->setBrush(c.lcd);
            p->drawRoundedRect(box, 3, 3);
            pictures::paintDots(*p, box.adjusted(3, 3, -3, -3), pictures::get(file).image);
            in.setRight(box.left() - 12);
        }
        const auto line = [&](const QFont& f, const QRect& r, const QString& s) {
            p->setFont(f);
            p->drawText(r, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(f).elidedText(s, Qt::ElideRight, r.width()));
        };
        p->setPen(on ? c.selectedInk : c.fg);
        line(theme::body(14, QFont::DemiBold), {in.left(), in.top(), in.width(), 20}, i.data().toString());
        if (const int rating = i.data(ProgramModel::Rating).toInt()) {
            mark::paintStars(*p, {in.right() + 1 - mark::kStars.width(), in.top() + 24}, rating, c);
            in.setRight(in.right() - mark::kStars.width() - 8);
        }
        line(theme::body(12), {in.left(), in.top() + 20, in.width(), 18}, i.data(Qt::ToolTipRole).toString());
        p->restore();
    }
};

class WallDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    // 2 x 156 dots, 4 inside and 4 frame; the name; the gap to the next one
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {328 + 18, 80 + 26 + 14}; }
    void paint(QPainter* p, const QStyleOptionViewItem& o, const QModelIndex& i) const override {
        const auto& c = theme::colours();
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        const QRect box(o.rect.left() + 4, o.rect.top() + 4, 328, 80);
        const bool here = o.state & QStyle::State_HasFocus;
        p->setPen(QPen(here ? c.accent : c.lcdFrame, 4));
        p->setBrush(c.lcd);
        p->drawRoundedRect(QRectF(box).adjusted(2, 2, -2, -2), 5, 5);
        pictures::paintDots(*p, box.adjusted(8, 8, -8, -8), pictures::get(i.data(ProgramModel::Display).toString()).image);
        const QFont f = theme::body(13, QFont::DemiBold);
        p->setFont(f);
        p->setPen(c.fg);
        p->drawText(QRect(box.left(), box.bottom() + 5, box.width(), 20), Qt::AlignLeft | Qt::AlignVCenter,
                    QFontMetrics(f).elidedText(i.data().toString(), Qt::ElideRight, box.width()));
        p->restore();
    }
};

}  // namespace

ProgramList::ProgramList(Look look, QWidget* parent) : QListView(parent) {
    setEditTriggers(NoEditTriggers);
    setVerticalScrollMode(ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setUniformItemSizes(true);
    if (look == Rows) {
        setObjectName("programs");
        setAccessibleName("Programs");
        setItemDelegate(new RowDelegate(this));
        return;
    }
    setObjectName("wall");
    setAccessibleName("Displays");
    setItemDelegate(new WallDelegate(this));
    setViewMode(IconMode);
    setMovement(Static);
    setResizeMode(Adjust);
}
