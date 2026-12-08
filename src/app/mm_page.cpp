#include "app/mm_page.h"

#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

#include <vector>

namespace styxmtr::app::mmpage {

namespace {

// The window does not read in anything larger (like MAX_SHOW_BYTES).
constexpr qsizetype kMaxShowBytes = 4'000'000;

// No script, no connection to the outside; images only embedded.
const QString kCsp = QStringLiteral(
    "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; img-src data:; "
    "style-src 'unsafe-inline'\">");

// Bulletins light with dark text, fixed and not following the colour scheme: the
// files bring their own dark colours for headings (#1a639b).
const QString kBulletinStyle = QStringLiteral("<style>:root{color-scheme:light}"
                                              "body{background:#fff;color:#1b1b1b;margin:0;padding:16px 20px;"
                                              "font:15px/1.55 'Segoe UI',system-ui,sans-serif}"
                                              "main{max-width:48em}h2{margin:0 0 .6em}"
                                              "h3{color:#1a639b;margin:1.4em 0 .4em}p{margin:0 0 .8em}"
                                              "ul{margin:0 0 .8em;padding-left:1.4em}li{margin:.15em 0}"
                                              "hr{border:0;border-top:1px solid #ccc;margin:1.2em 0}</style>");

// From this length on, a line is part of running text (FLOW_LINE).
constexpr int kFlowLine = 66;

QString escape(const QString& text) {
    QString out = text.toHtmlEscaped();
    return out;
}

QString decode(const QByteArray& data) {
    // Like Python: UTF-8 first, otherwise Latin-1.
    const QString utf8 = QString::fromUtf8(data);
    return utf8.contains(QChar::ReplacementCharacter) ? QString::fromLatin1(data) : utf8;
}

QString stripActive(QString html) {
    static const QRegularExpression script(QStringLiteral("<script\\b[\\s\\S]*?</script\\s*>"),
                                           QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression handler(QStringLiteral("\\son[a-z]+\\s*=\\s*(\"[^\"]*\"|'[^']*'|[^\\s>]+)"),
                                            QRegularExpression::CaseInsensitiveOption);
    html.remove(script);
    html.remove(handler);
    return html;
}

QString joinFlow(const QStringList& lines) {
    QString out;
    for (const QString& line : lines) {
        const QString piece = line.trimmed();
        if (out.isEmpty()) {
            out = piece;
        } else if (out.endsWith(QLatin1Char('-')) && out.size() >= 2 && out.at(out.size() - 2).isLetter()) {
            out += piece; // PDF- + file
        } else {
            out += QLatin1Char(' ') + piece;
        }
    }
    return out;
}

QString paragraph(const QStringList& lines) {
    for (const QString& line : lines) {
        QString right = line;
        while (!right.isEmpty() && right.back().isSpace()) {
            right.chop(1);
        }
        if (right.size() >= kFlowLine) {
            return QStringLiteral("<p>") + escape(joinFlow(lines)) + QStringLiteral("</p>");
        }
    }
    QStringList parts;
    for (const QString& line : lines) {
        parts << escape(line.trimmed());
    }
    return QStringLiteral("<p>") + parts.join(QStringLiteral("<br>")) + QStringLiteral("</p>");
}

QStringList block(const QStringList& lines) {
    static const QRegularExpression underline(QStringLiteral("^-{5,}\\s*$"));
    static const QRegularExpression item(QStringLiteral("^- +(.*)$"));
    static const QRegularExpression rule(QStringLiteral("^\\s*-{2,}\\s*$"));
    QStringList out;
    QStringList plain;
    QStringList items;
    const auto flushPlain = [&] {
        if (!plain.isEmpty()) {
            out << paragraph(plain);
            plain.clear();
        }
    };
    const auto flushItems = [&] {
        if (!items.isEmpty()) {
            QString list = QStringLiteral("<ul>");
            for (const QString& i : items) {
                list += QStringLiteral("<li>") + escape(i) + QStringLiteral("</li>");
            }
            out << list + QStringLiteral("</ul>");
            items.clear();
        }
    };
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString& line = lines.at(i);
        const QString following = i + 1 < lines.size() ? lines.at(i + 1) : QString();
        if (!line.trimmed().isEmpty() && underline.match(following).hasMatch()) {
            flushPlain();
            flushItems();
            out << QStringLiteral("<h3>") + escape(line.trimmed()) + QStringLiteral("</h3>");
            ++i;
            continue;
        }
        if (rule.match(line).hasMatch()) {
            flushPlain();
            flushItems();
            out << QStringLiteral("<hr>");
            continue;
        }
        const QRegularExpressionMatch m = item.match(line);
        if (m.hasMatch()) {
            flushPlain();
            items << m.captured(1).trimmed();
        } else if (!items.isEmpty() && line.startsWith(QStringLiteral("  ")) && !line.trimmed().isEmpty()) {
            items.last() += QLatin1Char(' ') + line.trimmed(); // continuation of a list item
        } else {
            flushItems();
            plain << line;
        }
    }
    flushPlain();
    flushItems();
    return out;
}

// The header line of a bulletin (~D:0:QO-100 DX Club News~): for the DX Club the
// title becomes the heading, for the other kinds it is dropped.
QString bulletinBody(const QString& name, const QString& text) {
    static const QRegularExpression head(QStringLiteral("^~([A-Z]):\\d+:(.*)~\\s*$"),
                                         QRegularExpression::MultilineOption);
    static const QRegularExpression rundspruch(QStringLiteral("^DLRS\\d+\\.blt$"),
                                               QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression firstP(QStringLiteral("<p\\b[^>]*>"), QRegularExpression::CaseInsensitiveOption);
    QString body;
    qsizetype last = 0;
    auto it = head.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        body += text.mid(last, m.capturedStart() - last);
        if (m.captured(1) == QLatin1String("D")) {
            body += QStringLiteral("<h2>") + escape(m.captured(2)) + QStringLiteral("</h2>");
        }
        last = m.capturedEnd();
    }
    body += text.mid(last);
    if (rundspruch.match(name).hasMatch()) {
        const QRegularExpressionMatch opener = firstP.match(body);
        if (opener.hasMatch()) {
            body = body.left(opener.capturedStart()) + bulletinTextToHtml(body.mid(opener.capturedEnd()));
        }
    }
    return stripActive(body);
}

} // namespace

QString kindOf(const QString& name) {
    const QString suffix = QFileInfo(name).suffix().toLower();
    if (suffix == QLatin1String("html") || suffix == QLatin1String("htm")) {
        return QStringLiteral("html");
    }
    static const QStringList images = {QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"),
                                       QStringLiteral("gif"), QStringLiteral("bmp"),  QStringLiteral("webp")};
    if (images.contains(suffix)) {
        return QStringLiteral("image");
    }
    if (suffix == QLatin1String("blt")) {
        return QStringLiteral("bulletin");
    }
    return QStringLiteral("text");
}

QString bulletinTextToHtml(const QString& text) {
    QString normal = text;
    normal.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
    std::vector<QStringList> blocks(1);
    for (const QString& line : normal.split(QLatin1Char('\n'))) {
        if (!line.trimmed().isEmpty()) {
            QString right = line;
            while (!right.isEmpty() && right.back().isSpace()) {
                right.chop(1);
            }
            blocks.back() << right;
        } else if (!blocks.back().isEmpty()) {
            blocks.emplace_back();
        }
    }
    QStringList parts;
    for (const QStringList& lines : blocks) {
        if (!lines.isEmpty()) {
            parts << block(lines);
        }
    }
    return parts.join(QLatin1Char('\n'));
}

QString page(const QString& name, const QByteArray& raw) {
    const QByteArray data = raw.left(kMaxShowBytes);
    const QString kind = kindOf(name);
    const QString title = escape(name);
    if (kind == QLatin1String("image")) {
        const QString suffix = QFileInfo(name).suffix().toLower();
        const QString type = suffix == QLatin1String("jpg") ? QStringLiteral("image/jpeg")
                                                            : QStringLiteral("image/") + suffix;
        return kCsp + QStringLiteral("<title>") + title +
               QStringLiteral("</title><body style=\"margin:0\"><img alt=\"") + title +
               QStringLiteral("\" src=\"data:") + type + QStringLiteral(";base64,") +
               QString::fromLatin1(data.toBase64()) + QStringLiteral("\"></body>");
    }
    const QString text = decode(data);
    if (kind == QLatin1String("html")) {
        return kCsp + stripActive(text);
    }
    static const QRegularExpression bulletinTag(
        QStringLiteral("<\\s*/?\\s*(?:h[1-6]|p|br|hr|a|b|i|u|em|strong|div|span|font|table|tr|td|ul|ol|li|img)\\b"),
        QRegularExpression::CaseInsensitiveOption);
    if (kind == QLatin1String("bulletin") && bulletinTag.match(text).hasMatch()) {
        return kCsp + QStringLiteral("<meta charset=\"utf-8\"><title>") + title + QStringLiteral("</title>") +
               kBulletinStyle + QStringLiteral("<body><main>") + bulletinBody(name, text) +
               QStringLiteral("</main></body>");
    }
    return kCsp + QStringLiteral("<meta charset=\"utf-8\"><title>") + title +
           QStringLiteral("</title><pre style=\"font:13px/1.4 Consolas,monospace;white-space:pre-wrap;margin:12px\">") +
           escape(text) + QStringLiteral("</pre>");
}

} // namespace styxmtr::app::mmpage
