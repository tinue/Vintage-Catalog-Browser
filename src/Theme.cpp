#include "Theme.hpp"

#include <QApplication>
#include <QDirIterator>
#include <QFontDatabase>
#include <QPalette>
#include <QStyle>
#include <QStyleHints>
#include <QWidget>

namespace theme {

namespace {

Colours light() {
    Colours c;
    c.ground = "#bcc1c6"; c.panel = "#dcdfe2"; c.field = "#eef0f2"; c.well = "#cfd3d7"; c.altRow = "#e4e7ea";
    c.statusBar = "#d3d6d9"; c.disabled = "#d0d3d6"; c.hair = "#9a9ea3"; c.edge = "#7f848a";
    c.off = "#767b81";
    c.band = "#443a31"; c.bandInk = "#ecebe7";
    c.fg = "#161616"; c.fg2 = "#2b2f33"; c.fg3 = "#3a3e43";
    c.accent = "#d4683a"; c.accentHi = "#e0784a"; c.accentLo = "#c85e30"; c.accentDeep = "#9e4a22"; c.onAccent = "#151210";
    c.lcd = "#9fb498"; c.lcdInk = "#202818"; c.lcdFrame = "#80858a";
    c.button1 = "#e8eaec"; c.button2 = "#c6c9cc";
    c.running = "#3d6b2f";
    c.selected = "#2b2622"; c.selectedInk = "#ecebe7"; c.bandLine = "#80746a";
    c.link = "#7a2418"; c.key = "#2b2622"; c.keyInk = "#f4f2ee";
    c.warnBg = "#f6e2c0"; c.warnInk = "#5c3900"; c.warnEdge = "#b9812c";
    c.keyword = "#7a2418"; c.string = "#2f5e24"; c.number = "#234e78"; c.found = "#f3d98a";
    c.star = "#d4683a"; c.starEdge = "#9e4a22"; c.todo = "#ee9820"; c.todoInk = "#2b1c00";
    c.bad = "#8f2a22";
    return c;
}

Colours dark() {
    Colours c = light();
    c.ground = "#1c1916"; c.panel = "#2a2521"; c.field = "#36302a"; c.well = "#231f1c"; c.altRow = "#302a25";
    c.statusBar = "#2f2924"; c.disabled = "#2f2a25"; c.hair = "#4f463d"; c.edge = "#5c5249";
    c.off = "#857c71";
    c.fg = "#ecebe7"; c.fg2 = "#d6d0c6";
    c.accentDeep = "#f0a070";
    c.button1 = "#4d453e"; c.button2 = "#38312b";
    c.running = "#7fbf6a";
    c.fg3 = "#b9b2a7";
    c.selected = "#5a3b28"; c.link = "#f0936a"; c.key = "#120f0d";
    c.warnBg = "#3d2e14"; c.warnInk = "#f4c070";
    c.keyword = "#f0a070"; c.string = "#a9d398"; c.number = "#9cc4ea"; c.found = "#6b4e12";
    c.star = c.starEdge = "#e0784a";
    c.bad = "#e8846a";
    return c;
}

bool isDark = false;
Colours current = light();

QString sheet() {
    const Colours& c = current;
    QString s = R"(
#central { background: %ground; }
#band { background: %band; }
#band QLabel { color: %bandInk; }
QPushButton[look] { color: %fg; border: 1px solid %edge; border-radius: 5px; padding: 0 12px; min-height: 26px;
    background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 %button1, stop:1 %button2); }
QPushButton[look]:pressed { background: %button2; }
QPushButton[look]:focus { border: 1px solid %accent; }
QPushButton[look]:disabled { color: %off; background: %disabled; border-color: %hair; }
QPushButton[look="primary"] { color: %onAccent; border-color: %accentDeep; min-height: 42px; padding: 0 22px;
    background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 %accentHi, stop:1 %accentLo); }
QPushButton[look="primary"]:pressed { background: %accentLo; }
QPushButton[look="primary"]:focus { border: 2px solid %accentDeep; }
QPushButton[look="primary"]:disabled { color: %off; background: %disabled; border-color: %hair; }
QPushButton[look="save"] { border: 2px solid %accent; min-height: 24px; }
QPushButton[look="save"]:focus { border: 2px solid %accentDeep; }
QPushButton[look="square"] { padding: 0; min-width: 26px; max-width: 26px; }
QPushButton[look="bare"] { padding: 0; border: 1px solid transparent; background: transparent; min-width: 18px; max-width: 18px; min-height: 20px; }
QPushButton[look="left"], QPushButton[look="right"] { background: transparent; color: %bandInk; border: 1px solid %bandLine;
    padding: 0 14px; min-height: 28px; }
QPushButton[look="left"] { border-top-right-radius: 0; border-bottom-right-radius: 0; border-right: 0; }
QPushButton[look="right"] { border-top-left-radius: 0; border-bottom-left-radius: 0; }
QPushButton[look="left"]:checked, QPushButton[look="right"]:checked { background: %accent; color: %onAccent; }
QPushButton[look="left"]:focus, QPushButton[look="right"]:focus { border: 1px solid %accentHi; }
QPushButton[look="left"]:disabled, QPushButton[look="right"]:disabled { background: transparent; color: %bandLine; }
QPushButton[look="tab"] { background: transparent; border: 0; border-bottom: 3px solid transparent; border-radius: 0;
    padding: 0 14px; min-height: 29px; }
QPushButton[look="tab"][tight="true"] { padding-left: 3px; padding-right: 3px; font-size: 12px; }
QPushButton[look="tab"]:checked { border-bottom-color: %accent; }
QPushButton[look="tab"][weak="true"] { color: %fg3; }
QPushButton[look="tab"]:focus { background: %well; }
QPushButton[look="tab"]:disabled { color: %off; background: transparent; border-color: transparent; }
QListView#programs { background: %field; border: 1px solid %hair; outline: 0; }
QListView#wall { background: transparent; border: 0; outline: 0; }
QTextBrowser#text, QScrollArea#about, QScrollArea#filter, QWidget#inside { background: transparent; border: 0; }
QPlainTextEdit#listing { background: %field; border: 0; color: %fg; }
QLabel#lcd { background: %lcd; color: %lcdInk; border: 4px solid %lcdFrame; border-radius: 6px; padding: 3px 7px;
    selection-background-color: %lcdInk; selection-color: %lcd; }
QLabel#warning, QFrame#alert { background: %warnBg; color: %warnInk; border: 1px solid %warnEdge; border-radius: 4px; padding: 5px 9px; }
QLabel#pill { background: %well; color: %fg; border: 1px solid %hair; border-radius: 4px; padding: 7px 9px; }
QFrame#document { background: %field; border: 1px solid %hair; border-radius: 4px; }
QFrame#alert QLabel { color: %warnInk; }
QFrame#rule { background: %hair; border: 0; }
QLabel#small { color: %fg3; }
QLabel#wrong { color: %bad; }
QLineEdit[bad="true"] { background: %field; color: %fg; border: 1px solid %bad; border-radius: 4px; padding: 2px 0; }
QPlainTextEdit#area { background: %field; color: %fg; border: 1px solid %hair; border-radius: 4px; padding: 4px; }
QPlainTextEdit#area:focus { border-color: %accent; }
QPlainTextEdit#area[bad="true"] { border-color: %bad; }
QFrame#card { background: %well; border: 1px solid %hair; border-radius: 4px; }
QFrame#chip { background: %field; border: 1px solid %edge; border-radius: 4px; min-height: 24px; max-height: 24px; }
QLabel#tagline { color: %fg2; }
QStatusBar { background: %statusBar; color: %fg2; border-top: 1px solid %hair; }
QStatusBar::item { border: 0; }
QStatusBar QLabel { padding: 0 8px; color: %fg2; }
)";
    const std::pair<const char*, QColor> names[] = {
        // Longer names first: %band2 before %band.
        {"%accentDeep", c.accentDeep}, {"%accentHi", c.accentHi}, {"%accentLo", c.accentLo}, {"%accent", c.accent},
        {"%off", c.off}, {"%bad", c.bad},
        {"%bandInk", c.bandInk}, {"%bandLine", c.bandLine}, {"%band", c.band}, {"%button1", c.button1}, {"%button2", c.button2},
        {"%disabled", c.disabled}, {"%edge", c.edge}, {"%warnBg", c.warnBg}, {"%warnInk", c.warnInk}, {"%warnEdge", c.warnEdge},
        {"%fg2", c.fg2}, {"%fg3", c.fg3}, {"%fg", c.fg}, {"%field", c.field}, {"%ground", c.ground}, {"%hair", c.hair},
        {"%lcdFrame", c.lcdFrame}, {"%lcdInk", c.lcdInk}, {"%lcd", c.lcd}, {"%onAccent", c.onAccent},
        {"%statusBar", c.statusBar}, {"%well", c.well}};
    for (const auto& [name, colour] : names) s.replace(name, colour.name());
    return s;
}

void refresh(QApplication& app) {
    current = isDark ? dark() : light();
    // The text beside the native fields; every other role stays the platform's.
    QPalette p;
    for (const auto group : {QPalette::Active, QPalette::Inactive}) p.setColor(group, QPalette::WindowText, current.fg);
    QColor off = current.fg;
    off.setAlphaF(0.45f);
    p.setColor(QPalette::Disabled, QPalette::WindowText, off);
    p.setColor(QPalette::Link, current.link);
    app.setPalette(p);
    app.setStyleSheet(sheet());
    for (QWidget* w : app.allWidgets()) w->update();
}

}  // namespace

const Colours& colours() { return current; }

Colours Colours::onSelected() const {
    Colours c = *this;
    c.fg = c.fg2 = selectedInk;
    c.fg3 = "#d6d0c6"; c.running = "#8fd07a"; c.warnInk = "#f6e2c0";
    c.star = c.starEdge = "#e88a5e";
    return c;
}

QFont body(int px, int weight) {
    QFont f("Archivo");
    f.setPixelSize(px);
    f.setWeight(QFont::Weight(weight));
    return f;
}

QFont heading(int px) {
    QFont f = body(px, QFont::Bold);
    f.setCapitalization(QFont::AllUppercase);
    f.setLetterSpacing(QFont::PercentageSpacing, 107);
    return f;
}

QFont mono(int px, int weight) {
    QFont f("IBM Plex Mono");
    f.setStyleHint(QFont::Monospace);
    f.setPixelSize(px);
    f.setWeight(QFont::Weight(weight));
    return f;
}

void set(QWidget* w, const char* property, const QVariant& value) {
    if (w->property(property) == value) return;
    w->setProperty(property, value);
    w->style()->unpolish(w);
    w->style()->polish(w);
}

static void follow(QApplication& app, bool dark) {
    isDark = dark;
    refresh(app);
}

void setDark(QApplication& app, bool dark) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    app.styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);   // the native controls
#endif
    follow(app, dark);
}

void setAppearance(QApplication& app, const QString& appearance) {
    const bool own = appearance == "light" || appearance == "dark";
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    QStyleHints* hints = app.styleHints();
    hints->setColorScheme(!own ? Qt::ColorScheme::Unknown : appearance == "dark" ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    follow(app, own ? appearance == "dark" : hints->colorScheme() == Qt::ColorScheme::Dark);
#else
    // The native controls stay as the system has them.
    if (own) follow(app, appearance == "dark");
#endif
}

void apply(QApplication& app) {
    QDirIterator fonts(":/fonts");
    while (fonts.hasNext()) QFontDatabase::addApplicationFont(fonts.next());
    app.setFont(body(13));
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    QStyleHints* hints = app.styleHints();
    follow(app, hints->colorScheme() == Qt::ColorScheme::Dark);
    QObject::connect(hints, &QStyleHints::colorSchemeChanged, &app,
                     [&app](Qt::ColorScheme s) { follow(app, s == Qt::ColorScheme::Dark); });
#else
    follow(app, app.palette().color(QPalette::Window).lightness() < 128);
#endif
}

}  // namespace theme
