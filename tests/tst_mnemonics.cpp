#include "testconfig.h"
#include "uitour.h"

#include <QTabBar>
#include <QTranslator>

// Alt letters: no two items of a menu, a dialog or an options page share the
// letter after "&" (Alt+letter then only cycles between them). Runs once per
// language (PNQT_TEST_LANGUAGE, set by CMake), because options and commands
// take their texts when they are created.
//
// Translations must have no clashes. English still has some (several come
// from PN's own menus); they are listed but only fail with
// PNQT_MNEMONICS_STRICT set.

class TstMnemonics : public QObject {
    Q_OBJECT
    QTranslator m_tr;

    // The Alt letters (&x) of one menu or one window, with the texts that use
    // each; two texts with the same letter are a clash (Alt+x then only
    // cycles between them).
    static QString mnemonic(const QString &text)
    {
        for (int i = 0; i + 1 < text.size(); ++i) {
            if (text.at(i) != QLatin1Char('&'))
                continue;
            if (text.at(i + 1) == QLatin1Char('&')) {
                ++i;
                continue;
            }
            return text.at(i + 1).toLower();
        }
        return {};
    }

    static void clashes(const QStringList &texts, const QString &where, QStringList *out)
    {
        // File > New lists the schemes in submenus &A ... &Z (as in PN); an
        // item beside them may share a letter with one of those.
        static const QRegularExpression letterGroup(QStringLiteral("^&[A-Za-z]$"));
        QMap<QString, QStringList> byLetter;
        for (const QString &t : texts) {
            if (letterGroup.match(t).hasMatch())
                continue;
            const QString m = mnemonic(t);
            if (!m.isEmpty())
                byLetter[m] << t;
        }
        for (auto it = byLetter.cbegin(); it != byLetter.cend(); ++it)
            if (it.value().size() > 1)
                *out << where + ": " + it.key() + " in " + it.value().join(QStringLiteral(" | "));
    }

    static void menuClashes(QMenu *m, const QString &where, QStringList *out)
    {
        QStringList texts;
        for (QAction *a : m->actions()) {
            if (a->isSeparator() || !a->isVisible())
                continue;
            texts << a->text();
            if (a->menu())
                menuClashes(a->menu(), where + " > " + QString(a->text()).remove('&'), out);
        }
        clashes(texts, where, out);
    }

    static void windowClashes(QWidget *top, const QString &where, QStringList *out)
    {
        QStringList texts;
        for (QWidget *c : top->findChildren<QWidget *>()) {
            if (!c->isVisibleTo(top) || c->window() != top)
                continue;
            if (auto *b = qobject_cast<QAbstractButton *>(c))
                texts << b->text();
            else if (auto *l = qobject_cast<QLabel *>(c); l && l->buddy())
                texts << l->text();
            else if (auto *g = qobject_cast<QGroupBox *>(c); g && g->isCheckable())
                texts << g->title();
            else if (auto *tb = qobject_cast<QTabBar *>(c))
                for (int i = 0; i < tb->count(); ++i)
                    texts << tb->tabText(i);
        }
        clashes(texts, where, out);
    }

    // All menus, dialogs and options pages of a main window built with the
    // current translation.
    static QStringList allClashes()
    {
        QStringList out;
        auto *mw = new MainWindow;
        mw->show();
        QTemporaryDir tmp;
        mw->openFiles({UiTour::writeExample(tmp.path())});
        QApplication::processEvents();
        QStringList bar;
        for (QAction *a : mw->menuBar()->actions()) {
            bar << a->text();
            if (a->menu()) {
                emit a->menu()->aboutToShow();   // menus filled on demand
                menuClashes(a->menu(), QString(a->text()).remove('&'), &out);
            }
        }
        clashes(bar, QStringLiteral("menu bar"), &out);
        UiTour::forEachDialog(mw, mw, QDir::tempPath(), [&](QWidget *dlg, const QString &name) {
            if (auto *prefs = qobject_cast<Prefs::PreferencesDialog *>(dlg)) {
                for (const Prefs::Page &p : Prefs::Registry::instance().pages()) {
                    prefs->showPage(p.id);
                    QApplication::processEvents();
                    windowClashes(dlg, "options " + p.id, &out);
                }
            } else {
                windowClashes(dlg, name, &out);
            }
        });
        delete mw;
        out.removeDuplicates();
        return out;
    }

private slots:
    void initTestCase()
    {
        const QString lang = qEnvironmentVariable("PNQT_TEST_LANGUAGE");
        if (!lang.isEmpty() && lang != QLatin1String("en")) {
            QVERIFY(m_tr.load(QStringLiteral(":/i18n/pnqt_%1.qm").arg(lang)));
            QCoreApplication::installTranslator(&m_tr);
        }
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
    }

    void unique()
    {
        const QString lang = qEnvironmentVariable("PNQT_TEST_LANGUAGE", QStringLiteral("en"));
        const QStringList out = allClashes();
        for (const QString &c : out)
            qInfo("same Alt letter: %s", qPrintable(c));
        if (lang == QLatin1String("en") && !qEnvironmentVariableIsSet("PNQT_MNEMONICS_STRICT"))
            return;
        QVERIFY2(out.isEmpty(), qPrintable(QString::number(out.size()) + " clashes, listed above"));
    }
};

QTEST_MAIN(TstMnemonics)
#include "tst_mnemonics.moc"
