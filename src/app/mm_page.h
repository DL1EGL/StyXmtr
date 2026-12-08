// Files of the multimedia beacon as a page for the display window - like PlutoTRX
// (LogRunner api/_mmbeacon.py page() and api/_bulletin_text.py).
//
// The window shows content received over the air. It therefore never goes in as
// an address, but as HTML text from which scripts and event attributes have been
// removed, preceded by a Content-Security-Policy that blocks any loading of
// further resources. A text without HTML is shown preformatted; a .blt bulletin
// with HTML tags is a page, light with dark text.
#pragma once

#include <QByteArray>
#include <QString>

namespace styxmtr::app::mmpage {

// image, html, bulletin (.blt) or text - by file extension, like _kind().
QString kindOf(const QString& name);

// The file as a complete HTML page, defused and locked down.
QString page(const QString& name, const QByteArray& data);

// Plain text of a DL bulletin structured and escaped (headings, paragraphs,
// lists, separators) - like _bulletin_text.to_html.
QString bulletinTextToHtml(const QString& text);

// The page that runs as the live display (HSModem counterpart).
inline const char* const kLivePage = "qo100info.html";

} // namespace styxmtr::app::mmpage
