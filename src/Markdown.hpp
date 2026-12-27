// Instructions: Markdown as a document in the look of the design.
#pragma once

#include <QStringList>

class QTextDocument;

namespace markdown {

// Fills `out` with the files, one after the other. The first heading of each is left out: it is the program's
// name. A Mermaid diagram stays as its source. False if a file can't be read; its name goes to `missing`.
bool show(const QStringList& files, QTextDocument* out, QString* missing);
void show(const QString& text, const QString& folder, QTextDocument* out);

}  // namespace markdown
