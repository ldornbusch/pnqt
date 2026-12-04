#include "editor/Printing.h"

#include "editor/EditorChild.h"
#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/StyleApplier.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <ScintillaEditBase.h>

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFontMetricsF>
#include <QLocale>
#include <QPageSize>
#include <QPainter>
#include <QPrinter>
#include <QPrinterInfo>
#include <QSettings>

namespace Printing {

namespace {

QPageSize defaultPageSize()
{
    const QPrinterInfo info = QPrinterInfo::defaultPrinter();
    if (!info.isNull() && info.defaultPageSize().isValid())
        return info.defaultPageSize();
    return QPageSize(QLocale().measurementSystem() == QLocale::ImperialUSSystem ? QPageSize::Letter : QPageSize::A4);
}

// The page size by its key ("A4", "Letter"), as saved.
QPageSize pageSizeByKey(const QString &key)
{
    for (int id = 0; id <= int(QPageSize::LastPageSize); ++id)
        if (QPageSize::key(QPageSize::PageSizeId(id)) == key)
            return QPageSize(QPageSize::PageSizeId(id));
    return QPageSize();
}

} // namespace

PageSetup PageSetup::load()
{
    QSettings &ini = Settings::ini();
    ini.beginGroup(QStringLiteral("print"));
    PageSetup s;
    const QString key = ini.value(QStringLiteral("paper")).toString();
    QPageSize size = key.isEmpty() ? defaultPageSize() : pageSizeByKey(key);
    if (!size.isValid())
        size = defaultPageSize();
    // PN: 10 mm on each side.
    const QMarginsF margins(ini.value(QStringLiteral("marginLeft"), 10.0).toDouble(),
                            ini.value(QStringLiteral("marginTop"), 10.0).toDouble(),
                            ini.value(QStringLiteral("marginRight"), 10.0).toDouble(),
                            ini.value(QStringLiteral("marginBottom"), 10.0).toDouble());
    const auto orientation = ini.value(QStringLiteral("orientation")).toString() == QLatin1String("landscape")
                                 ? QPageLayout::Landscape
                                 : QPageLayout::Portrait;
    s.layout = QPageLayout(size, orientation, margins, QPageLayout::Millimeter);
    s.header = ini.value(QStringLiteral("header"), QStringLiteral("Programmer's Notepad - %f")).toString();
    s.footer = ini.value(QStringLiteral("footer"), QStringLiteral("Page %p, %c - %t")).toString();
    s.printer = ini.value(QStringLiteral("printer")).toString();
    ini.endGroup();
    return s;
}

void PageSetup::save() const
{
    QSettings &ini = Settings::ini();
    ini.beginGroup(QStringLiteral("print"));
    ini.setValue(QStringLiteral("paper"), QPageSize::key(layout.pageSize().id()));
    ini.setValue(QStringLiteral("orientation"),
                 layout.orientation() == QPageLayout::Landscape ? QStringLiteral("landscape") : QStringLiteral("portrait"));
    const QMarginsF m = layout.margins(QPageLayout::Millimeter);
    ini.setValue(QStringLiteral("marginLeft"), m.left());
    ini.setValue(QStringLiteral("marginTop"), m.top());
    ini.setValue(QStringLiteral("marginRight"), m.right());
    ini.setValue(QStringLiteral("marginBottom"), m.bottom());
    ini.setValue(QStringLiteral("header"), header);
    ini.setValue(QStringLiteral("footer"), footer);
    ini.setValue(QStringLiteral("printer"), printer);
    ini.endGroup();
}

QString expandFields(const QString &format, const QString &filePath, int page, int pages)
{
    const QFileInfo fi(filePath);
    const QDateTime modified = filePath.isEmpty() ? QDateTime() : fi.lastModified();
    const QDateTime now = QDateTime::currentDateTime();
    const QLocale locale;
    QString user = qEnvironmentVariable("USER");
    if (user.isEmpty())
        user = qEnvironmentVariable("USERNAME");
    QString out;
    for (int i = 0; i < format.size(); ++i) {
        if (format[i] != QLatin1Char('%') || i + 1 >= format.size()) {
            out += format[i];
            continue;
        }
        switch (format[++i].unicode()) {
        case 'f': out += fi.fileName(); break;
        case 'd': out += filePath.isEmpty() ? QString() : QDir::toNativeSeparators(fi.absolutePath()); break;
        case 'D': out += modified.isValid() ? locale.toString(modified.date(), QLocale::ShortFormat) : QString(); break;
        case 'T': out += modified.isValid() ? locale.toString(modified.time(), QLocale::ShortFormat) : QString(); break;
        case 'c': out += locale.toString(now.date(), QLocale::ShortFormat); break;
        case 't': out += locale.toString(now.time(), QLocale::ShortFormat); break;
        case 'u': out += user; break;
        case 'p': out += QString::number(page); break;
        case 'P': out += QString::number(pages); break;
        case '%': out += QLatin1Char('%'); break;
        default: out += QLatin1Char('%') + format[i]; break;
        }
    }
    return out;
}

std::unique_ptr<ScintillaEditBase> styledCopy(EditorChild *child, bool lineNumbers)
{
    ScintillaEditBase *src = child->editor();
    auto copy = std::make_unique<ScintillaEditBase>();
    copy->setAttribute(Qt::WA_DontShowOnScreen);
    copy->send(SCI_SETCODEPAGE, SC_CP_UTF8);
    const sptr_t length = src->send(SCI_GETLENGTH);
    const char *text = reinterpret_cast<const char *>(src->send(SCI_GETCHARACTERPOINTER));
    copy->send(SCI_APPENDTEXT, length, reinterpret_cast<sptr_t>(text));
    copy->send(SCI_SETTABWIDTH, src->send(SCI_GETTABWIDTH));
    copy->send(SCI_SETUSETABS, src->send(SCI_GETUSETABS));

    const SchemeRegistry &reg = SchemeRegistry::instance();
    const ThemeManager &tm = ThemeManager::instance();
    const Theme *light = reg.theme(tm.lightThemeName());
    if (!light)
        light = tm.currentTheme();
    const Scheme *scheme = child->viewOptions().highlighting && child->scheme() ? child->scheme() : reg.plainText();
    if (scheme && light)
        StyleApplier::apply(copy.get(), *scheme, *light);
    copy->send(SCI_COLOURISE, 0, -1);

    // Only the line number margin is printed (Scintilla prints no other).
    for (int m = 0; m < int(copy->send(SCI_GETMARGINS)); ++m)
        copy->send(SCI_SETMARGINWIDTHN, m, 0);
    if (lineNumbers) {
        copy->send(SCI_SETMARGINTYPEN, 0, SC_MARGIN_NUMBER);
        copy->send(SCI_SETMARGINWIDTHN, 0, 40);   // > 0; Scintilla measures the print width itself
    }
    copy->send(SCI_SETPRINTCOLOURMODE, SC_PRINT_COLOURONWHITE);
    copy->send(SCI_SETPRINTWRAPMODE, SC_WRAP_WORD);
    copy->send(SCI_SETPRINTMAGNIFICATION, 0);
    return copy;
}

int print(QPrinter *printer, ScintillaEditBase *copy, qint64 start, qint64 end, const PageSetup &setup,
          const QString &filePath)
{
    // Header and footer: small sans-serif text (PN: Arial 9 / 8 pt).
    QFont headerFont = QFont(QStringLiteral("Sans Serif"));
    headerFont.setStyleHint(QFont::SansSerif);
    headerFont.setPointSizeF(9);
    QFont footerFont = headerFont;
    footerFont.setPointSizeF(8);
    const QFontMetricsF hm(headerFont, printer), fm(footerFont, printer);
    const double headerH = setup.header.isEmpty() ? 0 : hm.height();
    const double footerH = setup.footer.isEmpty() ? 0 : fm.height();

    // Painter coordinates start at the paintable rectangle (inside the margins).
    const QRect paint = printer->pageLayout().paintRectPixels(printer->resolution());
    const QRect page(0, 0, paint.width(), paint.height());
    QRect body = page;
    if (headerH > 0)
        body.setTop(int(headerH * 1.5));
    if (footerH > 0)
        body.setBottom(page.bottom() - int(footerH * 1.5));

    Sci_RangeToFormatFull fr;
    fr.hdc = static_cast<QPaintDevice *>(printer);
    fr.hdcTarget = static_cast<QPaintDevice *>(printer);
    fr.rc = {body.left(), body.top(), body.right(), body.bottom()};
    fr.rcPage = {page.left(), page.top(), page.right(), page.bottom()};

    QPainter painter;
    if (!painter.begin(printer))
        return -1;

    // First the page count (for %P), without drawing.
    int pages = 0;
    for (qint64 pos = start; pos < end; ++pages) {
        fr.chrg = {pos, end};
        const qint64 next = copy->send(SCI_FORMATRANGEFULL, 0, reinterpret_cast<sptr_t>(&fr));
        if (next <= pos)
            break;
        pos = next;
    }
    pages = qMax(pages, 1);

    const int from = printer->fromPage() > 0 ? printer->fromPage() : 1;
    const int to = printer->toPage() > 0 ? printer->toPage() : pages;
    int printed = 0;
    qint64 pos = start;
    for (int p = 1; p <= qMin(to, pages); ++p) {
        const bool draw = p >= from;
        if (draw && printed > 0)
            printer->newPage();
        if (draw && headerH > 0) {
            painter.save();
            painter.setFont(headerFont);
            painter.setPen(Qt::black);
            const double base = headerH;   // text sits on the rule
            painter.drawText(QPointF(5, base - hm.descent()),
                             hm.elidedText(expandFields(setup.header, filePath, p, pages), Qt::ElideRight, page.width() - 10));
            painter.drawLine(QPointF(0, headerH * 1.25), QPointF(page.width(), headerH * 1.25));
            painter.restore();
        }
        fr.chrg = {pos, end};
        painter.save();
        const qint64 next = copy->send(SCI_FORMATRANGEFULL, draw ? 1 : 0, reinterpret_cast<sptr_t>(&fr));
        painter.restore();
        if (draw && footerH > 0) {
            painter.save();
            painter.setFont(footerFont);
            painter.setPen(Qt::black);
            const double top = body.bottom() + footerH * 0.5;
            painter.drawLine(QPointF(0, body.bottom() + footerH * 0.25), QPointF(page.width(), body.bottom() + footerH * 0.25));
            painter.drawText(QPointF(5, top + fm.ascent()),
                             fm.elidedText(expandFields(setup.footer, filePath, p, pages), Qt::ElideRight, page.width() - 10));
            painter.restore();
        }
        if (draw)
            ++printed;
        if (next <= pos)
            break;
        pos = next;
    }
    copy->send(SCI_FORMATRANGEFULL, 0, 0);   // free Scintilla's print cache
    painter.end();
    return printed;
}

} // namespace Printing
