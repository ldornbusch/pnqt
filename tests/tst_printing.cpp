#include "testconfig.h"
#include "app/PageSetupDialog.h"
#include "editor/EditorChild.h"
#include "editor/Exporter.h"
#include "editor/Printing.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "settings/Settings.h"

#include <ScintillaEditBase.h>

#include <QComboBox>
#include <QDir>
#include <QLineEdit>
#include <QMenu>
#include <QPrinter>
#include <QRadioButton>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

// File > Print, Page Setup, Export As RTF / HTML (B in docs/missing-features.md).
class TstPrinting : public QObject {
    Q_OBJECT

    static EditorChild *cppDocument(int lines)
    {
        auto *e = new EditorChild;
        QByteArray text = "// a < b && c > d { braces } \xc3\xa4\n";
        for (int i = 0; i < lines; ++i)
            text += "int value" + QByteArray::number(i) + " = " + QByteArray::number(i * 7) + ";\t// line\n";
        e->editor()->send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(text.constData()));
        e->setScheme(QStringLiteral("cpp"));
        return e;
    }

private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
    }

    void fields()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("a.cpp"));
        QCOMPARE(Printing::expandFields(QStringLiteral("%f %p/%P %% %x"), path, 2, 5), QStringLiteral("a.cpp 2/5 % %x"));
        QCOMPARE(Printing::expandFields(QStringLiteral("%d"), path, 1, 1), QDir::toNativeSeparators(dir.path()));
        QVERIFY(!Printing::expandFields(QStringLiteral("%c %t"), QString(), 1, 1).trimmed().isEmpty());
        QCOMPARE(Printing::expandFields(QStringLiteral("[%f%D%T]"), QString(), 1, 1), QStringLiteral("[]"));
    }

    void pageSetupSettings()
    {
        Settings::ini().remove(QStringLiteral("print"));
        Printing::PageSetup s = Printing::PageSetup::load();
        QCOMPARE(s.header, QStringLiteral("Programmer's Notepad - %f"));   // PN's defaults
        QCOMPARE(s.footer, QStringLiteral("Page %p, %c - %t"));
        QCOMPARE(s.layout.margins(QPageLayout::Millimeter), QMarginsF(10, 10, 10, 10));
        s.layout = QPageLayout(QPageSize(QPageSize::A5), QPageLayout::Landscape, QMarginsF(5, 6, 7, 8), QPageLayout::Millimeter);
        s.header = QStringLiteral("H %f");
        s.footer.clear();
        s.save();
        const Printing::PageSetup t = Printing::PageSetup::load();
        QCOMPARE(t.layout.pageSize().id(), QPageSize::A5);
        QCOMPARE(t.layout.orientation(), QPageLayout::Landscape);
        QCOMPARE(t.layout.margins(QPageLayout::Millimeter), QMarginsF(5, 6, 7, 8));
        QCOMPARE(t.header, QStringLiteral("H %f"));
        QVERIFY(t.footer.isEmpty());
        Settings::ini().remove(QStringLiteral("print"));
    }

    void printToPdf()
    {
        // Night mode must not print white on black: the copy uses the light theme.
        ThemeManager::instance().setMode(ThemeManager::Mode::Night);
        EditorChild *e = cppDocument(300);
        const auto copy = Printing::styledCopy(e, true);
        const QColor back = QColor::fromRgb(QRgb(copy->send(SCI_STYLEGETBACK, STYLE_DEFAULT)));
        QVERIFY2(back.lightness() > 128, qPrintable(back.name()));
        ThemeManager::instance().setMode(ThemeManager::Mode::Light);

        QTemporaryDir dir;
        Printing::PageSetup setup = Printing::PageSetup::load();
        auto pdf = [&](const QString &name, int from, int to, qint64 start, qint64 end) {
            QPrinter printer(QPrinter::HighResolution);
            printer.setOutputFormat(QPrinter::PdfFormat);
            printer.setOutputFileName(dir.filePath(name));
            printer.setPageLayout(setup.layout);
            printer.setFromTo(from, to);
            return Printing::print(&printer, copy.get(), start, end, setup, QStringLiteral("/tmp/demo.cpp"));
        };
        const qint64 length = copy->send(SCI_GETLENGTH);
        const int all = pdf(QStringLiteral("all.pdf"), 0, 0, 0, length);
        if (qEnvironmentVariableIsSet("PNQT_SHOTS"))
            QFile::copy(dir.filePath(QStringLiteral("all.pdf")), qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/print.pdf"));
        QVERIFY2(all >= 3, qPrintable(QString::number(all)));   // 300 lines on A4/Letter
        QFile f(dir.filePath(QStringLiteral("all.pdf")));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.read(4) == "%PDF");
        QCOMPARE(pdf(QStringLiteral("two.pdf"), 2, 2, 0, length), 1);
        QCOMPARE(pdf(QStringLiteral("range.pdf"), 2, 99, 0, length), all - 1);
        QCOMPARE(pdf(QStringLiteral("sel.pdf"), 0, 0, 0, copy->send(SCI_POSITIONFROMLINE, 3)), 1);
        // No header and footer: more lines per page, so not more pages.
        setup.header.clear();
        setup.footer.clear();
        QVERIFY(pdf(QStringLiteral("plain.pdf"), 0, 0, 0, length) <= all);
        delete e;
    }

    void exportHtml()
    {
        EditorChild *e = cppDocument(3);
        const auto copy = Printing::styledCopy(e, false);
        const QString html = Exporter::toHtml(copy.get(), 0, copy->send(SCI_GETLENGTH), QStringLiteral("a <b>.cpp"));
        QVERIFY(html.startsWith(QStringLiteral("<!DOCTYPE html>")));
        QVERIFY(html.contains(QStringLiteral("<title>a &lt;b&gt;.cpp</title>")));
        QVERIFY(html.contains(QStringLiteral("<pre class=\"code\">")));
        QVERIFY(html.contains(QStringLiteral("a &lt; b &amp;&amp; c &gt; d")));
        QVERIFY(html.contains(QStringLiteral("<span class=\"s")));   // keywords, comments, numbers
        QVERIFY(html.contains(QStringLiteral("tab-size: ")));
        QVERIFY(html.contains(QString::fromUtf8("\xc3\xa4")));
        const QString frag = Exporter::toHtmlFragment(copy.get(), 0, 10);
        QVERIFY(frag.startsWith(QStringLiteral("<pre style=")));
        QVERIFY(frag.contains(QStringLiteral("<span style=")));
        delete e;
    }

    // A font name longer than any fixed buffer (a theme file can carry one).
    void exportWithALongFontName()
    {
        EditorChild *e = cppDocument(3);
        const auto copy = Printing::styledCopy(e, false);
        const QByteArray name(600, 'F');
        for (int s = 0; s <= STYLE_DEFAULT; ++s)
            copy->send(SCI_STYLESETFONT, s, reinterpret_cast<sptr_t>(name.constData()));
        const QString html = Exporter::toHtml(copy.get(), 0, copy->send(SCI_GETLENGTH), QStringLiteral("a.cpp"));
        QVERIFY(html.contains(QString::fromLatin1(name)));
        delete e;
    }

    void exportRtf()
    {
        EditorChild *e = cppDocument(3);
        const auto copy = Printing::styledCopy(e, false);
        const QByteArray rtf = Exporter::toRtf(copy.get(), 0, copy->send(SCI_GETLENGTH));
        QVERIFY(rtf.startsWith("{\\rtf1"));
        QVERIFY(rtf.contains("{\\fonttbl"));
        QVERIFY(rtf.contains("{\\colortbl;"));
        QVERIFY(rtf.contains("\\{ braces \\}"));
        QVERIFY(rtf.contains("\\u228?"));   // ä
        QVERIFY(rtf.contains("\\tab "));
        QVERIFY(rtf.contains("\\par\n"));
        QVERIFY(rtf.trimmed().endsWith('}'));
        QCOMPARE(rtf.count('{') - rtf.count("\\{"), rtf.count('}') - rtf.count("\\}"));
        delete e;
    }

    void pageSetupDialog()
    {
        Printing::PageSetup s = Printing::PageSetup::load();
        s.header = QStringLiteral("X");
        PageSetupDialog dlg(s);
        dlg.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dlg));
        auto *header = dlg.findChild<QLineEdit *>(QStringLiteral("pageSetup.header"));
        auto *fieldsButton = dlg.findChild<QToolButton *>(QStringLiteral("pageSetup.headerFields"));
        QVERIFY(header && fieldsButton && fieldsButton->menu());
        QVERIFY(!fieldsButton->toolTip().isEmpty());
        header->setCursorPosition(1);
        for (QAction *a : fieldsButton->menu()->actions())
            if (a->text().contains(QStringLiteral("(%P)")))
                a->trigger();
        QCOMPARE(header->text(), QStringLiteral("X%P"));
        dlg.findChild<QRadioButton *>(QStringLiteral("pageSetup.landscape"))->setChecked(true);
        auto *paper = dlg.findChild<QComboBox *>(QStringLiteral("pageSetup.paper"));
        paper->setCurrentIndex(paper->findData(int(QPageSize::Legal)));
        const Printing::PageSetup out = dlg.setup();
        QCOMPARE(out.header, QStringLiteral("X%P"));
        QCOMPARE(out.layout.orientation(), QPageLayout::Landscape);
        QCOMPARE(out.layout.pageSize().id(), QPageSize::Legal);
        QVERIFY(qAbs(out.layout.margins(QPageLayout::Millimeter).left() - s.layout.margins(QPageLayout::Millimeter).left()) < 0.1);
        if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
            QTest::qWait(50);
            dlg.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/page-setup.png"));
        }
    }
};

QTEST_MAIN(TstPrinting)
#include "tst_printing.moc"
