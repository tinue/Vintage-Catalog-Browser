// The programs that pass the filter: as a list, or as a wall of their displays.
#pragma once

#include <QAbstractListModel>
#include <QListView>

#include "Catalog.hpp"

class ProgramModel : public QAbstractListModel {
    Q_OBJECT
public:
    // The file of the picture of the display, or empty, and the machines it may be of; the marks
    enum { Display = Qt::UserRole, Machines, Status, Rating };
    using QAbstractListModel::QAbstractListModel;
    // `machine`: its variants' pictures count (§3.2).
    void show(const Catalog* c, const QList<const Program*>& programs, const QString& machine);
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : int(programs_.size()); }
    QVariant data(const QModelIndex& i, int role) const override;
    const Program* at(int row) const { return programs_.value(row); }
    int rowOf(const QString& id) const;
    const QList<const Program*>& programs() const { return programs_; }
    static QString displayOf(const Catalog& c, const Program& p, const QString& machine);

private:
    const Catalog* catalog_ = nullptr;
    QList<const Program*> programs_;
    QString machine_;
};

class ProgramList : public QListView {
    Q_OBJECT
public:
    enum Look { Rows, Wall };
    explicit ProgramList(Look look, QWidget* parent = nullptr);
};
