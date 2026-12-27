#include "ManualView.hpp"

#include <QDesktopServices>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QUrl>
#ifdef HAVE_PDF
#include <QPdfDocument>
#include <QPdfView>
#endif

#include "Paths.hpp"
#include "Text.hpp"
#include "Theme.hpp"
#include "Widgets.hpp"

#ifdef Q_OS_MACOS
static constexpr auto kOpen = "Open in Preview";
#else
static constexpr auto kOpen = "Open";
#endif

ManualView::ManualView(QWidget* parent) : QWidget(parent) {
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(0, 12, 0, 10);
    v->setSpacing(10);
    rows_ = new QVBoxLayout;
    rows_->setSpacing(6);
    v->addLayout(rows_);
#ifdef HAVE_PDF
    auto* view = new QPdfView(this);
    view->setDocument(new QPdfDocument(view));
    view->setPageMode(QPdfView::PageMode::MultiPage);
    view->setZoomMode(QPdfView::ZoomMode::FitToWidth);
    view->setAccessibleName("Manual");
    pdf_ = view;
    v->addWidget(view, 1);
#endif
    v->addStretch(0);
}

void ManualView::showPdf(const QString& file) {
#ifdef HAVE_PDF
    auto* view = static_cast<QPdfView*>(pdf_);
    view->document()->close();
    view->setVisible(!file.isEmpty() && view->document()->load(file) == QPdfDocument::Error::None);
#else
    Q_UNUSED(file)
#endif
}

void ManualView::show(const Catalog& c, const QList<Document>& documents) {
    clearLayout(rows_);
    QStringList pdfs;
    for (const Document& d : documents)
        if (d.file.endsWith(".pdf", Qt::CaseInsensitive)) pdfs += c.path(d.file);
    for (const Document& d : documents) {
        const bool web = !d.url.isEmpty();
        const QString file = web ? QString() : c.path(d.file);
        const bool there = web || QFileInfo(file).isFile();
        auto* row = new QFrame;
        row->setObjectName("document");
        auto* h = new QHBoxLayout(row);
        h->setContentsMargins(10, 8, 10, 8);
        auto* words = new QVBoxLayout;
        words->setSpacing(2);
        words->addWidget(label("", theme::body(13, QFont::DemiBold),
                               d.title + (d.language.isEmpty() ? QString() : ", " + text::languages(d.language, " and "))));
        words->addWidget(label("small", theme::mono(12), web ? d.url : paths::name(file) + (there ? "" : " is missing")));
        h->addLayout(words, 1);
        if (pdf_ && !web && pdfs.size() > 1 && pdfs.contains(file)) {
            auto* here = button("Show");
            here->setEnabled(there);
            connect(here, &QPushButton::clicked, this, [this, file] { showPdf(file); });
            h->addWidget(here);
        }
        auto* open = button(web ? "Open in browser" : kOpen);
        open->setEnabled(there);
        connect(open, &QPushButton::clicked, this, [url = web ? QUrl(d.url) : QUrl::fromLocalFile(file)] { QDesktopServices::openUrl(url); });
        h->addWidget(open);
        rows_->addWidget(row);
    }
    showPdf(pdfs.value(0));
}
