#pragma once

#include <QMainWindow>

#include "CatalogFile.hpp"
#include "Filter.hpp"
#include "Form.hpp"
#include "Marks.hpp"
#include "Settings.hpp"

class DetailPanel;
class Dot;
class Emulator;
class FilterPanel;
class Panel;
class ProgramList;
class ProgramModel;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(Emulator* emulator, const QString& settings, QWidget* parent = nullptr);   // takes it over; the file
    // What was open the last time.
    void restore();
    // On failure the open catalog stays, and the reason is given.
    bool open(const QString& file, QString* error);
    void openOrTell(const QString& file);

    const Catalog& catalog() const { return open_.catalog; }
    const Filter& filter() const { return filter_; }
    void setFilter(const Filter& f);
    void select(QString id);   // a copy: it may come from a catalog that is read again
    void setWall(bool on);
    bool reading() const { return reading_; }
    DetailPanel* detail() const { return detail_; }
    ProgramModel* programs() const { return model_; }

    static constexpr int kReaderWidth = 470;

protected:
    void closeEvent(QCloseEvent* e) override;
    void changeEvent(QEvent* e) override;

private:
    void buildMenu();
    void showActions();   // what the menu offers now
    void choose();
    void showRecent();
    void take(CatalogFile file);   // shows it from now on; no form is open
    void showPrograms();
    void showEmulators();
    void showState();   // of the emulator that the program is for
    void launch();
    void mark(const marks::Change& c);
    void edit(Form::Kind kind);
    void save();
    void warn(const QString& what, const QString& why);
    bool replaceChanged(const QString& what);   // asks
    void showSelected();                        // in the list
    void showChanged();
    void showNone(bool favorites);
    void setReading(bool on);

    struct Launched { QString catalog, program, variant; };
    Emulator* emulator_;
    Settings settings_;
    CatalogFile open_;
    Filter filter_;
    QString selected_;
    bool wall_ = false, reading_ = false;
    std::optional<marks::Change> unsaved_;
    QHash<QString, Launched> launches_;   // by the preset given to the emulator
    QByteArray browsing_;   // the window's place before it became the reader

    QMenu* recent_;
    QAction *reload_, *save_, *folder_, *find_, *clear_, *viewList_, *viewWall_;
    QList<std::pair<QAction*, QPushButton*>> pressed_;   // items that press a button of the detail panel
    QMenu* rating_;
    QStackedWidget* pages_;
    QWidget* band_;
    QLineEdit* search_;
    QPushButton *asList_, *asWall_;
    QLabel *title_, *none_, *rest_, *file_, *state_;
    FilterPanel* filterPanel_;
    Panel *listPanel_, *wallPanel_;
    ProgramModel *model_, *wallModel_;
    ProgramList *list_, *wallView_;
    QWidget* noneBox_;
    QLabel* noneHint_;
    QPushButton* noneClear_;
    DetailPanel* detail_ = nullptr;
    Dot* dot_;
};
