#include "testconfig.h"
#include "uitour.h"
#include "app/Translation.h"
#include "help/HelpIndex.h"
#include "settings/Settings.h"

#include <QHeaderView>
#include <QTabBar>
#include <QTabWidget>
#include <QTextDocument>
#include <QTranslator>
#include <QXmlStreamReader>

using namespace Help;

// Is the whole interface translatable? A translator that knows exactly the
// texts in translations/pnqt_de.ts marks each of them as ‹text›; then every
// menu, command, dialog, pane and options page is opened and each visible text
// must carry the mark. A text without it is either not passed through tr()
// or looked up under another context than lupdate filed it under.

namespace {

class MarkTranslator : public QTranslator
{
public:
    bool loadTs(const QString &path)
    {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            return false;
        QXmlStreamReader xml(&f);
        QString context;
        while (!xml.atEnd()) {
            xml.readNext();
            if (!xml.isStartElement())
                continue;
            if (xml.name() == QLatin1String("name"))
                context = xml.readElementText();
            else if (xml.name() == QLatin1String("source"))
                m_known.insert(context + QChar(0x1f) + xml.readElementText());
        }
        return !m_known.isEmpty();
    }
    bool isEmpty() const override { return false; }
    QString translate(const char *context, const char *source, const char *, int) const override
    {
        const QString s = QString::fromUtf8(source);
        if (!m_known.contains(QString::fromUtf8(context) + QChar(0x1f) + s))
            return {};
        return QStringLiteral("‹") + s + QStringLiteral("›");
    }
    int size() const { return int(m_known.size()); }

private:
    QSet<QString> m_known;
};

QString plainText(const QString &t)
{
    if (!Qt::mightBeRichText(t))
        return t;
    QTextDocument d;
    d.setHtml(t);
    return d.toPlainText();
}

} // namespace

class TstI18n : public QObject {
    Q_OBJECT
    MainWindow *w = nullptr;
    MarkTranslator *m_marks = nullptr;
    QMap<QString, QStringList> m_untranslated;   // text -> where
    QSet<QString> m_schemeTitles;                // language and theme names (data)

    // Texts that are not words of the interface: names, numbers, shortcuts,
    // paths, data shown as it is.
    static bool isData(const QString &t)
    {
        static const QRegularExpression letters(QStringLiteral("[A-Za-z]{2}"));
        // Colours, sizes, dates (formatted by the locale) and file extensions.
        static const QRegularExpression sizeOrColour(QStringLiteral(
            "^(#[0-9a-fA-F]{6}|[0-9.,]+ (bytes|KiB|MiB|GiB|KB|MB)|.*\\b[0-9]{4}\\b.*[0-9]{1,2}:[0-9]{2}.*|[a-z]{1,4})$"));
        if (sizeOrColour.match(t).hasMatch())
            return true;
        if (!t.contains(letters))
            return true;
        static const QRegularExpression data(QStringLiteral(
            "^(PN-Qt|Programmer's Notepad|Qt|MCP|ANSI|UTF-[0-9].*|CR|LF|CR\\+LF|INS|OVR|REC|ctags|GitHub|Google|"
            "[A-Z]?[a-z]*\\.[a-z0-9]+|/.*|~/.*|[A-Za-z]:\\\\.*|\\*\\..*|https?://.*|[%$].*|.*\\.(cpp|h|txt|pnproj|ppg|toml|md)|"
            "(Ctrl|Alt|Shift|Meta)\\+.*|F[0-9]+|English|Deutsch)$"));
        return data.match(t.trimmed()).hasMatch();
    }

    void note(const QString &text, const QString &where)
    {
        const QString t = plainText(text).remove(QLatin1Char('&')).trimmed();
        if (t.isEmpty() || t.contains(QStringLiteral("‹")) || isData(t) || m_schemeTitles.contains(t))
            return;
        m_untranslated[t] << where;
    }

    void noteMenu(QMenu *m, const QString &where)
    {
        for (QAction *a : m->actions()) {
            if (a->isSeparator())
                continue;
            note(a->text(), where + " > " + a->text());
            if (a->menu())
                noteMenu(a->menu(), where + " > " + a->text());
        }
    }

    void noteWidget(QWidget *top, const QString &where)
    {
        note(top->windowTitle(), where + " (title)");
        // Theme names (the Styles page shows them as column headers) are data.
        for (QComboBox *c : top->findChildren<QComboBox *>())
            if (c->objectName().endsWith(QLatin1String("theme")) || c->objectName().endsWith(QLatin1String("Theme")))
                for (int i = 0; i < c->count(); ++i)
                    m_schemeTitles.insert(c->itemText(i));
        for (QWidget *c : top->findChildren<QWidget *>()) {
            if (!c->isVisibleTo(top))
                continue;
            // Qt's own texts (standard buttons, the file dialog) come from
            // Qt's translations; only what PN-Qt adds there counts.
            if (auto *b = qobject_cast<QPushButton *>(c))
                if (auto *box = qobject_cast<QDialogButtonBox *>(b->parentWidget()))
                    if (box->standardButton(b) != QDialogButtonBox::NoButton)
                        continue;
            if (c->objectName().startsWith(QLatin1String("qt_")))   // inside Qt's widgets
                continue;
            if (qobject_cast<QFileDialog *>(top) && c->objectName() != QLatin1String("open.encoding")
                && c->objectName() != QLatin1String("saveAs.format") && !c->property("pnqtAdded").toBool())
                continue;
            const QString at = where + " / " + (c->objectName().isEmpty() ? QString::fromLatin1(c->metaObject()->className())
                                                                          : c->objectName());
            note(c->toolTip(), at + " (tooltip)");
            if (auto *l = qobject_cast<QLabel *>(c))
                note(l->text(), at);
            else if (auto *b = qobject_cast<QAbstractButton *>(c))
                note(b->text(), at);
            else if (auto *g = qobject_cast<QGroupBox *>(c))
                note(g->title(), at);
            else if (auto *e = qobject_cast<QLineEdit *>(c))
                note(e->placeholderText(), at + " (placeholder)");
            else if (auto *tb = qobject_cast<QTabBar *>(c))
                for (int i = 0; i < tb->count(); ++i)
                    note(tb->tabText(i), at);
            else if (auto *h = qobject_cast<QHeaderView *>(c)) {
                if (h->model())
                    for (int i = 0; i < h->count(); ++i)
                        note(h->model()->headerData(i, h->orientation()).toString(), at + " (header)");
            }
        }
    }

private slots:
    void initTestCase()
    {
        // Before anything translatable exists: options, commands, schemes.
        m_marks = new MarkTranslator;
        QVERIFY(m_marks->loadTs(QStringLiteral(QT_TESTCASE_SOURCEDIR "/../translations/pnqt_de.ts")));
        QCoreApplication::installTranslator(m_marks);
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
        for (const Scheme *sc : SchemeRegistry::instance().schemes())
            m_schemeTitles.insert(sc->title);
        w = new MainWindow;
        w->show();
        QVERIFY(QTest::qWaitForWindowExposed(w));
    }

    void everythingTranslatable()
    {
        QTemporaryDir tmp;
        w->openFiles({UiTour::writeExample(tmp.path())});
        QApplication::processEvents();
        for (QAction *a : w->commands())
            if (a->objectName().startsWith("view.windows.") && a->isCheckable() && !a->isChecked())
                a->trigger();
        if (!w->command("view.output")->isChecked())
            w->command("view.output")->trigger();
        QApplication::processEvents();
        // Menus and commands.
        for (QAction *a : w->menuBar()->actions())
            if (a->menu())
                noteMenu(a->menu(), a->text());
        for (QAction *a : w->commands())
            note(a->property("pnqtDescription").toString(), "command " + a->objectName() + " (description)");
        // The main window with its bars and panes.
        noteWidget(w, QStringLiteral("main window"));
        for (QDockWidget *d : w->findChildren<QDockWidget *>())
            note(d->windowTitle(), "pane " + d->objectName());
        // Every dialog and every options page.
        UiTour::forEachDialog(w, this, QDir::tempPath(), [&](QWidget *dlg, const QString &name) {
            if (auto *prefs = qobject_cast<Prefs::PreferencesDialog *>(dlg)) {
                for (const Prefs::Page &p : Prefs::Registry::instance().pages()) {
                    prefs->showPage(p.id);
                    QApplication::processEvents();
                    noteWidget(dlg, "options " + p.id);
                }
            } else {
                noteWidget(dlg, name);
            }
        });
        qInfo("%d texts in the translation file", m_marks->size());
        for (auto it = m_untranslated.cbegin(); it != m_untranslated.cend(); ++it)
            qInfo("untranslatable: \"%s\"  at %s", qPrintable(it.key()), qPrintable(it.value().first()));
        QVERIFY2(m_untranslated.isEmpty(), qPrintable(QString::number(m_untranslated.size()) + " untranslatable texts, listed above"));
    }

    // The translations are compiled in; a language without translated texts
    // yet is not used (English instead of half German).
    void languages()
    {
        QVERIFY(QFile::exists(QStringLiteral(":/i18n/pnqt_de.qm")));
        Settings::ini().setValue(QStringLiteral("interface/language"), QStringLiteral("en"));
        QCOMPARE(Translation::language(), QStringLiteral("en"));
        Settings::ini().setValue(QStringLiteral("interface/language"), QStringLiteral("xx"));
        QCOMPARE(Translation::language().isEmpty(), false);
        QTranslator de;
        QVERIFY(de.load(QStringLiteral(":/i18n/pnqt_de.qm")));
        Settings::ini().setValue(QStringLiteral("interface/language"), QStringLiteral("de"));
        QCOMPARE(Translation::language(), de.isEmpty() ? QStringLiteral("en") : QStringLiteral("de"));
        // The help follows the same rule, at once.
        Help::Index help;
        help.load();
        QCOMPARE(help.language(), Translation::language());
        Settings::ini().remove(QStringLiteral("interface/language"));
    }

    void cleanupTestCase()
    {
        delete w;
        QCoreApplication::removeTranslator(m_marks);
        delete m_marks;
    }
};

QTEST_MAIN(TstI18n)
#include "tst_i18n.moc"
