#include "AboutDialog.hpp"

#include <QClipboard>
#include <QGuiApplication>
#include <QPushButton>
#include <QSysInfo>
#include <QVBoxLayout>

#include "BuildId.h"
#include "Links.hpp"
#include "Theme.hpp"
#include "Widgets.hpp"

static constexpr auto kName = "Vintage Catalog Browser";
static constexpr int kWidth = 372;

QString AboutDialog::version() { return APP_VERSION " (" APP_BUILD_ID ")"; }

QString AboutDialog::support() {
    return QString("%1 %2\nSystem: %3, %4\nQt: %5\n")
        .arg(kName, version(), QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture(), qVersion());
}

AboutDialog::AboutDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(QString("About ") + kName);
    auto* rows = new QVBoxLayout(this);
    rows->setContentsMargins(24, 20, 24, 16);
    rows->setSpacing(8);
    auto* icon = new QLabel;
    QPixmap picture(":/vintage-catalog-browser.png");
    const qreal scale = devicePixelRatioF();
    picture = picture.scaled(QSize(80, 80) * scale, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    picture.setDevicePixelRatio(scale);
    icon->setPixmap(picture);
    rows->addWidget(icon, 0, Qt::AlignHCenter);
    const auto add = [rows](const QFont& font, const QString& text) {
        QLabel* l = label("", font, text);
        l->setAlignment(Qt::AlignHCenter);
        l->setTextInteractionFlags(Qt::TextBrowserInteraction);
        l->setOpenExternalLinks(true);
        l->setFixedWidth(kWidth);
        l->setFixedHeight(l->heightForWidth(kWidth));   // else each gets the height of a narrower one
        rows->addWidget(l);
    };
    add(theme::body(20, QFont::Bold), kName);
    add(theme::body(13), "Version " + version());
    add(theme::body(13), "Browses a catalog of programs for vintage pocket computers and calculators and starts them in Calc-U-1600 or Calc-U-59.");
    add(theme::body(13), QString("%1, %2 · Qt %3").arg(QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture(), qVersion()));
    add(theme::body(13), QString("<a href=\"%1\">GitHub</a> · <a href=\"%2\">Report a problem</a>").arg(links::kProject, links::kIssues));
    add(theme::body(12), "Copyright 2026 Martin Erzberger. Free software under the GNU General Public License, version 3 or later. "
                         "Built with Qt, under the GNU Lesser General Public License, version 3. "
                         "Fonts: Archivo and IBM Plex Mono, under the SIL Open Font License 1.1.");
    auto* buttons = new QHBoxLayout;
    QPushButton* copy = button("Copy");
    copy->setAutoDefault(false);
    copy->setToolTip("The version and the system, for a bug report");
    QPushButton* ok = button("OK");
    ok->setDefault(true);
    ok->setFocus();
    buttons->addWidget(copy);
    buttons->addStretch();
    buttons->addWidget(ok);
    connect(copy, &QPushButton::clicked, this, [] { QGuiApplication::clipboard()->setText(support()); });
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    rows->addSpacing(4);
    rows->addLayout(buttons);
    rows->setSizeConstraint(QLayout::SetFixedSize);
}
