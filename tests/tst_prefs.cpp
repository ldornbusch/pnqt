#include "testconfig.h"
#include <QTabWidget>
#include <QComboBox>
#include "schemes/Scheme.h"
#include "prefs/SchemeOptionsPage.h"
#include <QTemporaryDir>
#include <QApplication>
#include <QTimer>
#include <QPushButton>
#include "prefs/PairListPage.h"

#include "editor/EditorChild.h"
#include "prefs/PreferencesDialog.h"
#include "prefs/Registry.h"
#include "prefs/StylesPage.h"
#include "prefs/ColourPair.h"
#include <QToolButton>
#include "schemes/Theme.h"
#include "schemes/ThemeManager.h"
#include "schemes/SchemeRegistry.h"
#include "settings/Settings.h"
#include "schemes/StyleApplier.h"
#include <Scintilla.h>
#include <ScintillaEditBase.h>

#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QSet>
#include <QSpinBox>
#include <QTreeWidget>
#include <QSignalSpy>
#include <QtTest>

using namespace Prefs;

class TestPrefs : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        Settings::ini().clear();
    }

    // No option is stored in a group called "general": Qt's INI format
    // writes that as [%General] and reads it back as "General/...", so on
    // Linux such a value was gone after a restart.
    void noOptionInTheGeneralGroup()
    {
        for (const Option &o : Registry::instance().options()) {
            QVERIFY2(!o.key.startsWith(QLatin1String("general/"), Qt::CaseInsensitive), qPrintable(o.key));
            QVERIFY2(o.key.contains(QLatin1Char('/')), qPrintable(o.key));
        }
        QCOMPARE(Registry::instance().option(QStringLiteral("general.fullPath"))->key, QStringLiteral("app/full_path"));
    }

    // Every option id the code asks for is a declared option: a typo would
    // otherwise read as "off" or 0.
    void everyOptionIdInTheCodeExists()
    {
        static const QRegularExpression use(
            QStringLiteral("Prefs::(?:flag|number|text|value)\\(\\s*QStringLiteral\\(\"([^\"]+)\"\\)"));
        int found = 0;
        QDirIterator it(QString::fromUtf8(PNQT_SOURCE_DIR) + QStringLiteral("/src"), {QStringLiteral("*.cpp"), QStringLiteral("*.h")}, QDir::Files,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            QFile f(it.next());
            QVERIFY(f.open(QIODevice::ReadOnly));
            const QString code = QString::fromUtf8(f.readAll());
            auto m = use.globalMatch(code);
            while (m.hasNext()) {
                const QString id = m.next().captured(1);
                if (id.contains(QLatin1Char('%')))
                    continue;   // completed at run time (one option per theme)
                ++found;
                QVERIFY2(Registry::instance().option(id), qPrintable(QStringLiteral("%1 uses the unknown option \"%2\"").arg(f.fileName(), id)));
            }
        }
        QVERIFY2(found > 80, qPrintable(QString::number(found)));
    }

    // A settings file from before: the General page's values are taken over.
    void oldGeneralValuesAreTakenOver()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("pnqt.ini"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("[%General]\nfull_path=true\nmaximize_new=false\nbackups=true\n\n"
                    "[app]\nbackups=false\n\n[view]\nminimap=true\n");
        }
        {
            QSettings s(path, QSettings::IniFormat);
            Settings::migrate(s);
            QCOMPARE(s.value(QStringLiteral("app/full_path")).toString(), QStringLiteral("true"));
            QCOMPARE(s.value(QStringLiteral("app/maximize_new")).toString(), QStringLiteral("false"));
            // A value already stored under the new name wins.
            QCOMPARE(s.value(QStringLiteral("app/backups")).toString(), QStringLiteral("false"));
            QCOMPARE(s.value(QStringLiteral("view/minimap")).toString(), QStringLiteral("true"));
            for (const QString &key : s.allKeys())
                QVERIFY2(!key.startsWith(QLatin1String("general/"), Qt::CaseInsensitive), qPrintable(key));
        }
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray text = f.readAll();
        QVERIFY2(!text.contains("General"), text.constData());
        QVERIFY2(text.contains("[app]"), text.constData());
    }

    // Every declaration is consistent: ids/keys unique, pages exist,
    // defaults are valid values, enabledBy points at a Bool option.
    void declarations()
    {
        Registry &r = Registry::instance();
        QVERIFY(r.options().size() > 40);
        QSet<QString> ids, keys, pages;
        for (const Page &p : r.pages()) {
            QVERIFY2(!pages.contains(p.id), qPrintable(p.id));
            pages.insert(p.id);
            if (!p.parent.isEmpty())
                QVERIFY2(r.page(p.parent), qPrintable(p.id));
        }
        for (const Option &o : r.options()) {
            QVERIFY2(!ids.contains(o.id), qPrintable(o.id));
            QVERIFY2(!keys.contains(o.key), qPrintable(o.key));
            ids.insert(o.id);
            keys.insert(o.key);
            QVERIFY2(pages.contains(o.page), qPrintable(o.id));
            QVERIFY2(o.def.isValid(), qPrintable(o.id));
            QCOMPARE(r.value(o.id), o.def);   // nothing stored yet
            QVERIFY2(r.isDefault(o.id), qPrintable(o.id));
            if (o.type == Type::Choice) {
                bool found = false;
                for (const Choice &c : o.allChoices())
                    found = found || c.value == o.def;
                QVERIFY2(found, qPrintable(o.id));
            }
            if (o.type == Type::Int)
                QVERIFY2(o.def.toInt() >= o.min && o.def.toInt() <= o.max, qPrintable(o.id));
            if (!o.enabledBy.isEmpty()) {
                // A Bool option, or "choiceId=value|value" with real values.
                const int eq = int(o.enabledBy.indexOf('='));
                const Option *by = r.option(eq > 0 ? o.enabledBy.left(eq) : o.enabledBy);
                QVERIFY2(by, qPrintable(o.id));
                if (eq < 0) {
                    QVERIFY2(by->type == Type::Bool, qPrintable(o.id));
                } else {
                    QVERIFY2(by->type == Type::Choice, qPrintable(o.id));
                    for (const QString &v : o.enabledBy.mid(eq + 1).split('|')) {
                        bool known = false;
                        for (const Choice &c : by->allChoices())
                            known = known || c.value.toString() == v;
                        QVERIFY2(known, qPrintable(o.id + ": " + v));
                    }
                }
            }
            QVERIFY2(!o.plainLabel().contains(QLatin1Char('&')), qPrintable(o.id));
        }
    }

    void setResetAndSignal()
    {
        Registry &r = Registry::instance();
        QSignalSpy spy(&r, &Registry::changed);
        r.setValue(QStringLiteral("editor.tabWidth"), 8);
        QCOMPARE(r.number(QStringLiteral("editor.tabWidth")), 8);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("editor.tabWidth"));
        r.setValue(QStringLiteral("editor.tabWidth"), 8);   // unchanged: no signal
        QCOMPARE(spy.count(), 1);
        QCOMPARE(Settings::ini().value(QStringLiteral("editor/tab_width")).toInt(), 8);

        r.setValue(QStringLiteral("editor.tabWidth"), 99);   // clamped
        QCOMPARE(r.number(QStringLiteral("editor.tabWidth")), 16);
        r.setValue(QStringLiteral("editor.lineEndings"), QStringLiteral("bogus"));   // not a choice: default
        QCOMPARE(r.value(QStringLiteral("editor.lineEndings")), r.option(QStringLiteral("editor.lineEndings"))->def);

        r.reset(QStringLiteral("editor.tabWidth"));
        QCOMPARE(r.number(QStringLiteral("editor.tabWidth")), 4);
        QVERIFY(!Settings::ini().contains(QStringLiteral("editor/tab_width")));
    }

    // Values written by the earlier ad-hoc code (strings in the ini) still read.
    void oldKeys()
    {
        Settings::ini().setValue(QStringLiteral("window/tabs"), QStringLiteral("false"));
        QCOMPARE(flag(QStringLiteral("general.tabs")), false);
        Settings::ini().setValue(QStringLiteral("files/mru_size"), QStringLiteral("12"));
        QCOMPARE(number(QStringLiteral("general.mruSize")), 12);
        Settings::ini().remove(QStringLiteral("window/tabs"));
        Settings::ini().remove(QStringLiteral("files/mru_size"));
    }

    void dynamicChoices()
    {
        const Option *o = Registry::instance().option(QStringLiteral("files.defaultScheme"));
        QVERIFY(o);
        bool cpp = false;
        for (const Choice &c : o->allChoices())
            cpp = cpp || c.value == QStringLiteral("cpp");
        QVERIFY(cpp);
        Registry::instance().setValue(o->id, QStringLiteral("cpp"));
        QCOMPARE(text(o->id), QStringLiteral("cpp"));
        Registry::instance().reset(o->id);
    }

    // Every page builds; every option has a control with its id; disabled
    // controls say why.
    void dialogPages()
    {
        PreferencesDialog dlg;
        for (const Page &p : Registry::instance().pages())
            QVERIFY2(dlg.pageWidget(p.id), qPrintable(p.id));
        for (const Option &o : Registry::instance().options()) {
            QWidget *w = dlg.control(o.id);
            QVERIFY2(w, qPrintable(o.id));
            QCOMPARE(w->objectName(), o.id);
            if (!w->isEnabled())
                QVERIFY2(!w->toolTip().isEmpty(), qPrintable(o.id));
            if (!o.unavailable.isEmpty()) {
                QVERIFY2(!w->isEnabled(), qPrintable(o.id));
                QCOMPARE(w->toolTip(), o.unavailable);
            }
        }
        auto *tabs = qobject_cast<QCheckBox *>(dlg.control(QStringLiteral("general.tabs")));
        QWidget *bottom = dlg.control(QStringLiteral("general.tabsBottom"));
        QVERIFY(tabs && bottom);
        QVERIFY(bottom->isEnabled());
        tabs->setChecked(false);
        QVERIFY(!bottom->isEnabled());
        QVERIFY(bottom->toolTip().contains(QStringLiteral("Show Tabs")));
        // Chains: the characters need "Autocomplete After", which needs "Enable Autocomplete".
        auto *when = dlg.control(QStringLiteral("autocomplete.when"));
        auto *chars = dlg.control(QStringLiteral("autocomplete.chars"));
        when->findChildren<QRadioButton *>().last()->click();   // Autocomplete After
        QVERIFY(chars->isEnabled());
        qobject_cast<QCheckBox *>(dlg.control(QStringLiteral("autocomplete.enabled")))->setChecked(false);
        QVERIFY(!chars->isEnabled());
        QVERIFY(chars->toolTip().contains(QStringLiteral("Enable Autocomplete")));
        dlg.reject();   // back on
        QVERIFY(flag(QStringLiteral("general.tabs")));
    }

    // PN's list pages (Files > File Types): Add / Edit / Remove save at once.
    void pairListPage()
    {
        QList<FileAssoc::Pair> stored;
        PairListSpec spec{QStringLiteral("t"), QStringLiteral("T"), {}, QStringLiteral("A"), QStringLiteral("B"),
                          QStringLiteral("a"), QStringLiteral("b"), false, [&stored] { return stored; },
                          [&stored](const QList<FileAssoc::Pair> &l) { stored = l; },
                          [] { return QList<FileAssoc::Pair>{{QStringLiteral("x"), QStringLiteral("y")}}; }, {}};
        QWidget parent;
        QWidget *page = Prefs::pairListPage(spec).create(&parent);
        auto *list = page->findChild<QTreeWidget *>(QStringLiteral("t.list"));
        QVERIFY(list);
        QVERIFY(!page->findChild<QPushButton *>(QStringLiteral("t.remove"))->isEnabled());
        QTimer::singleShot(0, [] {
            QWidget *d = QApplication::activeModalWidget();
            QVERIFY(d && d->objectName() == QStringLiteral("t.editor"));
            d->findChild<QLineEdit *>(QStringLiteral("t.editor.first"))->setText(QStringLiteral(".cpp"));
            d->findChild<QLineEdit *>(QStringLiteral("t.editor.second"))->setText(QStringLiteral(".h"));
            qobject_cast<QDialog *>(d)->accept();
        });
        page->findChild<QPushButton *>(QStringLiteral("t.add"))->click();
        QCOMPARE(stored, (QList<FileAssoc::Pair>{{QStringLiteral(".cpp"), QStringLiteral(".h")}}));
        QCOMPARE(list->topLevelItemCount(), 1);
        page->findChild<QPushButton *>(QStringLiteral("t.reset"))->click();
        QCOMPARE(stored.first().first, QStringLiteral("x"));
        list->setCurrentItem(list->topLevelItem(0));
        page->findChild<QPushButton *>(QStringLiteral("t.remove"))->click();
        QVERIFY(stored.isEmpty());
    }

    // Cancel in the Options dialog also puts a list page back as it was,
    // like the option pages; OK keeps the change.
    void pairListPageCancel()
    {
        const QList<FileAssoc::Pair> start{{QStringLiteral("a"), QStringLiteral("b")}};
        QList<FileAssoc::Pair> stored = start;
        PairListSpec spec{QStringLiteral("c"), QStringLiteral("C"), {}, QStringLiteral("A"), QStringLiteral("B"),
                          QStringLiteral("a"), QStringLiteral("b"), false, [&stored] { return stored; },
                          [&stored](const QList<FileAssoc::Pair> &l) { stored = l; },
                          [] { return QList<FileAssoc::Pair>{{QStringLiteral("x"), QStringLiteral("y")}}; }, {}};
        const Prefs::CustomPage before = Prefs::PreferencesDialog::customPage(QStringLiteral("files"));
        Prefs::PreferencesDialog::setCustomPage(QStringLiteral("files"), Prefs::pairListPage(spec));
        for (const bool ok : {false, true}) {
            stored = start;
            PreferencesDialog dlg;
            QWidget *page = dlg.pageWidget(QStringLiteral("files"));
            QVERIFY(page);
            page->findChild<QPushButton *>(QStringLiteral("c.reset"))->click();
            QCOMPARE(stored.first().first, QStringLiteral("x"));   // saved at once
            if (ok)
                dlg.accept();
            else
                dlg.reject();
            QCOMPARE(stored.first().first, ok ? QStringLiteral("x") : QStringLiteral("a"));
        }
        Prefs::PreferencesDialog::setCustomPage(QStringLiteral("files"), before);
    }

    void changeAndCancel()
    {
        Registry &r = Registry::instance();
        {
            PreferencesDialog dlg;
            auto *spin = qobject_cast<QSpinBox *>(dlg.control(QStringLiteral("editor.tabWidth")));
            QVERIFY(spin);
            spin->setValue(7);
            QCOMPARE(r.number(QStringLiteral("editor.tabWidth")), 7);   // applied at once
            auto *night = dlg.control(QStringLiteral("view.nightMode"))->findChild<QRadioButton *>(
                QStringLiteral("view.nightMode.night"));
            QVERIFY(night);
            night->setChecked(true);
            QCOMPARE(r.text(QStringLiteral("view.nightMode")), QStringLiteral("night"));
            dlg.reject();
        }
        QCOMPARE(r.number(QStringLiteral("editor.tabWidth")), 4);
        QVERIFY(!Settings::ini().contains(QStringLiteral("editor/tab_width")));   // was unset: unset again
        QCOMPARE(r.text(QStringLiteral("view.nightMode")), QStringLiteral("system"));
        {
            PreferencesDialog dlg;
            qobject_cast<QSpinBox *>(dlg.control(QStringLiteral("editor.tabWidth")))->setValue(6);
            dlg.accept();
        }
        QCOMPARE(r.number(QStringLiteral("editor.tabWidth")), 6);
        {
            PreferencesDialog dlg;
            dlg.showPage(QStringLiteral("editor"));
            dlg.resetPage();
            QCOMPARE(r.number(QStringLiteral("editor.tabWidth")), 4);
            dlg.accept();
        }
    }

    void search()
    {
        PreferencesDialog dlg;
        dlg.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dlg));
        // A synonym: "dark" finds night mode on Fonts and Colours.
        dlg.setSearchText(QStringLiteral("dark"));
        QVERIFY(!dlg.results().isEmpty());
        QCOMPARE(dlg.currentPage(), QStringLiteral("styles"));
        QCOMPARE(dlg.results().at(dlg.currentResult()).target, QStringLiteral("view.nightMode"));
        QVERIFY(dlg.control(QStringLiteral("view.nightMode"))->property("pnqtHit").toBool());
        // Pages without hits are hidden; hit counts in the tree.
        int visible = 0;
        for (QTreeWidgetItemIterator it(dlg.tree()); *it; ++it)
            if (!(*it)->isHidden()) {
                ++visible;
                if ((*it)->data(0, Qt::UserRole).toString() == QLatin1String("styles"))
                    QVERIFY((*it)->text(0).contains(QStringLiteral("(")));
            }
        QVERIFY(visible < 5);

        // Several words must all match; Down goes to the next result, Enter focuses it.
        dlg.setSearchText(QStringLiteral("tab width"));
        QCOMPARE(dlg.results().size(), 1);
        QCOMPARE(dlg.results().first().target, QStringLiteral("editor.tabWidth"));
        dlg.searchBox()->setFocus();
        QTest::keyClick(dlg.searchBox(), Qt::Key_Return);
        QVERIFY(dlg.isVisible());   // Enter jumps, does not close the dialog
        QCOMPARE(QApplication::focusWidget(), dlg.control(QStringLiteral("editor.tabWidth")));

        dlg.setSearchText(QStringLiteral("eol"));
        const int n = int(dlg.results().size());
        QVERIFY(n >= 2);
        const int before = dlg.currentResult();
        dlg.searchBox()->setFocus();
        QTest::keyClick(dlg.searchBox(), Qt::Key_Down);
        QCOMPARE(dlg.currentResult(), (before + 1) % n);
        QTest::keyClick(dlg.searchBox(), Qt::Key_Escape);
        QVERIFY(dlg.searchBox()->text().isEmpty());
        QVERIFY(dlg.isVisible());
        QVERIFY(dlg.results().isEmpty());
        for (QTreeWidgetItemIterator it(dlg.tree()); *it; ++it)
            QVERIFY(!(*it)->isHidden());

        dlg.setSearchText(QStringLiteral("xyzzy"));
        QVERIFY(dlg.results().isEmpty());

        if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
            dlg.setSearchText(QStringLiteral("line"));
            QTest::qWait(50);
            dlg.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/prefs-search.png"));
            dlg.setSearchText(QString());
            dlg.showPage(QStringLiteral("editor.visualHelp"));
            QTest::qWait(50);
            dlg.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/prefs-visual.png"));
            dlg.showPage(QStringLiteral("general"));
            QTest::qWait(50);
            dlg.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/prefs-general.png"));
            dlg.showPage(QStringLiteral("session"));
            QTest::qWait(50);
            dlg.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/prefs-session.png"));
        }
        dlg.reject();
    }

    void styles()
    {
        ThemeManager::instance().init();
        const QString file = StylesPage::userFile(QStringLiteral("light"));
        QFile::remove(file);
        SchemeRegistry::instance().load();
        const QColor original = *SchemeRegistry::instance().theme("light")->resolve("keyword").fg;
        {
            StylesPage page;
            page.setTheme(QStringLiteral("light"));
            QVERIFY(page.selectRole(QStringLiteral("keyword")));
            page.setRoleValue(QStringLiteral("fg"), QColor(0x12, 0x34, 0x56));
            QVERIFY(QFile::exists(file));
            const Theme *t = SchemeRegistry::instance().theme("light");
            QCOMPARE(*t->resolve("keyword").fg, QColor(0x12, 0x34, 0x56));
            QCOMPARE(page.selectedRole(), QStringLiteral("keyword"));   // kept after the reload
            // Light and night side by side: the arrows copy across.
            QCOMPARE(page.themeName(StylesPage::Night), QStringLiteral("night"));
            const QString nightFile = StylesPage::userFile(QStringLiteral("night"));
            QFile::remove(nightFile);
            page.copyColour(QStringLiteral("fg"), true, true);   // Shift+click: exact
            QCOMPARE(*SchemeRegistry::instance().theme("night")->resolve("keyword").fg, QColor(0x12, 0x34, 0x56));
            page.copyColour(QStringLiteral("fg"), true, false);   // adjusted: readable on the dark background
            const Theme *nt = SchemeRegistry::instance().theme("night");
            const QColor adapted = *nt->resolve("keyword").fg;
            QVERIFY(adapted != QColor(0x12, 0x34, 0x56));
            QVERIFY(ColourPair::contrast(adapted, *nt->resolve("default").bg) >= 4.5);
            QVERIFY(qAbs(adapted.toHsl().hslHue() - QColor(0x12, 0x34, 0x56).toHsl().hslHue()) <= 2);   // same hue
            QCOMPARE(page.current(), StylesPage::Night);
            QVERIFY(page.findChild<QToolButton *>("styles.copy.fg.toNight")->toolTip().contains("Shift+click"));
            QFile::remove(nightFile);
            SchemeRegistry::instance().load();
            page.setTheme(QStringLiteral("light"));
            QVERIFY(page.selectRole(QStringLiteral("keyword")));
            page.setRoleValue(QStringLiteral("bold"), false);
            QCOMPARE(*SchemeRegistry::instance().theme("light")->resolve("keyword").bold, false);
            page.setRoleValue(QStringLiteral("bold"), true);
            QCOMPARE(*SchemeRegistry::instance().theme("light")->resolve("keyword").bold, true);
            page.setRoleValue(QStringLiteral("bold"), QVariant());   // inherit: from "default"
            QVERIFY(!SchemeRegistry::instance().theme("light")->roles.value("keyword").bold.has_value());
            // Other roles and sections survive the rewrite.
            QCOMPARE(*SchemeRegistry::instance().theme("light")->resolve("comment").fg, QColor("#008000"));
            QVERIFY(SchemeRegistry::instance().theme("light")->editor.contains("caret"));
            page.setFont(QString(), 14);
            QCOMPARE(SchemeRegistry::instance().theme("light")->fontSize, 14);
            // PN's per-style font, inherited by sub-roles.
            QVERIFY(page.selectRole(QStringLiteral("comment")));
            page.setRoleFont(QStringLiteral("Serif"), 13);
            const RoleStyle doc = SchemeRegistry::instance().theme("light")->resolve("comment.doc");
            QCOMPARE(doc.font.value_or(QString()), QStringLiteral("Serif"));
            QCOMPARE(doc.size.value_or(0), 13.0);
            page.setRoleFont(QString(), 0);
            QVERIFY(!SchemeRegistry::instance().theme("light")->resolve("comment").font.has_value());
            QVERIFY(page.selectRole(QStringLiteral("keyword")));
            page.resetRole();
            QCOMPARE(*SchemeRegistry::instance().theme("light")->resolve("keyword").fg, original);
            page.resetTheme();
            QVERIFY(!QFile::exists(file));
            QCOMPARE(SchemeRegistry::instance().theme("light")->fontSize, 10);
            // PN's presets: save as a new theme, load a theme file.
            const QString mine = page.saveThemeAs(QStringLiteral("My Light"));
            QCOMPARE(mine, QStringLiteral("my-light"));
            QVERIFY(SchemeRegistry::instance().theme(mine));
            QCOMPARE(SchemeRegistry::instance().theme(mine)->title, QStringLiteral("My Light"));
            QCOMPARE(page.themeName(), mine);
            QTemporaryDir dir;
            QVERIFY(QFile::copy(StylesPage::userFile(mine), dir.filePath("other.toml")));
            QFile::remove(StylesPage::userFile(mine));
            SchemeRegistry::instance().load();
            QVERIFY(!SchemeRegistry::instance().theme(mine));
            QCOMPARE(page.importTheme(dir.filePath("other.toml")), mine);
            QVERIFY(SchemeRegistry::instance().theme(mine));
            QFile::remove(StylesPage::userFile(mine));
            SchemeRegistry::instance().load();
        }
        // Cancel in the dialog puts the files back.
        PreferencesDialog::setCustomPage(QStringLiteral("styles.edit"), StylesPage::customPage());
        {
            PreferencesDialog dlg;
            auto *page = dlg.pageWidget(QStringLiteral("styles.edit"))->findChild<StylesPage *>();
            QVERIFY(page);
            page->setTheme(QStringLiteral("light"));
            page->setFont(QString(), 15);
            QVERIFY(QFile::exists(file));
            if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
                dlg.show();
                dlg.showPage(QStringLiteral("styles.edit"));
                page->selectRole(QStringLiteral("comment.doc"));
                QTest::qWait(50);
                dlg.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/prefs-styles.png"));
            }
            // The search finds styles and selects them.
            dlg.setSearchText(QStringLiteral("string escape"));
            QVERIFY(!dlg.results().isEmpty());
            QCOMPARE(dlg.currentPage(), QStringLiteral("styles.edit"));
            QCOMPARE(page->selectedRole(), QStringLiteral("string.escape"));
            // A theme saved under a new name, one loaded from elsewhere.
            QVERIFY(!page->saveThemeAs(QStringLiteral("Cancelled")).isEmpty());
            QTemporaryDir dir;
            QVERIFY(TextFile::writeAtomic(dir.filePath("loaded.toml"),
                                          "[theme]\nname = \"loaded\"\n[roles]\ndefault = { fg = \"#000000\" }\n"));
            QCOMPARE(page->importTheme(dir.filePath("loaded.toml")), QStringLiteral("loaded"));
            QVERIFY(QFile::exists(StylesPage::userFile("cancelled")));
            dlg.reject();
        }
        QVERIFY(!QFile::exists(file));
        QCOMPARE(SchemeRegistry::instance().theme("light")->fontSize, 10);
        // ... and the new themes are gone again.
        QVERIFY(!QFile::exists(StylesPage::userFile("cancelled")));
        QVERIFY(!QFile::exists(StylesPage::userFile("loaded")));
        QVERIFY(!SchemeRegistry::instance().theme("cancelled"));
        QVERIFY(!SchemeRegistry::instance().theme("loaded"));
    }

    // A font or colour set on the Styles page shows in open editors at
    // once, not only after the next change of mode.
    void stylesReachEditors()
    {
        ThemeManager::instance().init();
        ThemeManager::instance().setMode(ThemeManager::Mode::Light);
        const QString file = StylesPage::userFile(QStringLiteral("light"));
        QFile::remove(file);
        SchemeRegistry::instance().load();
        EditorChild e;
        auto font = [&e] {
            char name[64] = {};
            e.editor()->send(SCI_STYLEGETFONT, STYLE_DEFAULT, reinterpret_cast<sptr_t>(name));
            return QString::fromUtf8(name);
        };
        auto keywordColour = [&e] { return int(e.editor()->send(SCI_STYLEGETFORE, 5)); };   // SCE_C_WORD
        e.setScheme(QStringLiteral("cpp"));
        QVERIFY(font() != QLatin1String("Serif"));
        QSignalSpy reloaded(&SchemeRegistry::instance(), &SchemeRegistry::reloaded);
        {
            StylesPage page;
            page.setTheme(QStringLiteral("light"));
            page.setFont(QStringLiteral("Serif"), 17);
            QCOMPARE(reloaded.count(), 1);
            QCOMPARE(font(), QStringLiteral("Serif"));
            QCOMPARE(int(e.editor()->send(SCI_STYLEGETSIZE, STYLE_DEFAULT)), 17);
            QVERIFY(page.selectRole(QStringLiteral("keyword")));
            page.setRoleValue(QStringLiteral("fg"), QColor(0x12, 0x34, 0x56));
            QCOMPARE(keywordColour(), 0x563412);   // Scintilla: 0xBBGGRR
            page.resetTheme();
            QVERIFY(font() != QLatin1String("Serif"));
        }
        QVERIFY(!QFile::exists(file));
    }

    // Light and night options side by side, arrows copy across.
    void lightNightPairs()
    {
        ThemeManager::instance().init();
        Registry &reg = Registry::instance();
        PreferencesDialog dlg;
        dlg.resize(820, 600);
        dlg.show();
        dlg.showPage(QStringLiteral("styles"));
        QVERIFY(dlg.findChild<QWidget *>("colors.night.caret"));
        QVERIFY(!dlg.findChild<QLabel *>("colors.night.caret.label"));   // one label for the pair
        reg.setValue(QStringLiteral("colors.light.caret"), QStringLiteral("#102030"));
        auto *toNight = dlg.findChild<QToolButton *>("colors.light.caret.toNight");
        QVERIFY(toNight);
        QVERIFY(toNight->toolTip().contains("Shift+click"));
        toNight->click();
        const QColor adapted(reg.value(QStringLiteral("colors.night.caret")).toString());
        QVERIFY(adapted.isValid());
        const Theme *night = SchemeRegistry::instance().theme(ThemeManager::instance().nightThemeName());
        QVERIFY(ColourPair::contrast(adapted, *night->resolve("default").bg) >= 4.5);
        QTest::mouseClick(toNight, Qt::LeftButton, Qt::ShiftModifier);
        QCOMPARE(reg.value(QStringLiteral("colors.night.caret")).toString(), QStringLiteral("#102030"));
        // Empty (the theme's colour) copies as empty.
        reg.setValue(QStringLiteral("colors.night.selection_bg"), QStringLiteral("#333333"));
        dlg.findChild<QToolButton *>("colors.light.selection_bg.toNight")->click();
        QCOMPARE(reg.value(QStringLiteral("colors.night.selection_bg")).toString(), QString());
        // Window Background: pairs too.
        dlg.showPage(QStringLiteral("styles.background"));
        QVERIFY(dlg.findChild<QWidget *>("background.night.mode"));
        auto *bgArrow = dlg.findChild<QToolButton *>("background.light.color1.toNight");
        QVERIFY(bgArrow);
        QVERIFY(!bgArrow->isEnabled());   // "Gradient from the theme": no own colours
        QVERIFY(!bgArrow->toolTip().contains("Shift+click"));
        if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
            dlg.showPage(QStringLiteral("styles"));
            QTest::qWait(50);
            dlg.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/prefs-base-styles.png"));
            dlg.showPage(QStringLiteral("styles.background"));
            QTest::qWait(50);
            dlg.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/prefs-background.png"));
        }
        dlg.reject();
        for (const char *id : {"colors.light.caret", "colors.night.caret", "colors.night.selection_bg"})
            reg.reset(QString::fromLatin1(id));
    }

    // Fonts and Colours > Advanced: per-scheme keywords, style roles, indentation.
    void schemeOptions()
    {
        const QString file = SchemeOptionsPage::userFile(QStringLiteral("cpp"));
        QFile::remove(file);
        SchemeRegistry::instance().load();
        SchemeOptionsPage page;
        page.setScheme(QStringLiteral("cpp"));
        QCOMPARE(page.tabs()->count(), 3);
        if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
            page.resize(560, 460);
            page.show();
            for (int t = 0; t < 2; ++t) {
                page.tabs()->setCurrentIndex(t);
                QTest::qWait(30);
                page.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/prefs-advanced-%1.png").arg(t));
            }
        }
        auto *sets = page.findChild<QComboBox *>(QStringLiteral("advanced.keywordSet"));
        QVERIFY(sets->count() >= 2);
        QVERIFY(sets->itemText(0).contains(QStringLiteral("Primary")));
        page.setKeywords(0, QStringLiteral("zeta alpha  mid"));
        QVERIFY(QFile::exists(file));
        QCOMPARE(SchemeRegistry::instance().scheme("cpp")->keywords[0], QStringLiteral("zeta alpha mid"));
        page.sortKeywords();
        QCOMPARE(SchemeRegistry::instance().scheme("cpp")->keywords[0], QStringLiteral("alpha mid zeta"));
        // The rest of the scheme survives the rewrite.
        QVERIFY(SchemeRegistry::instance().scheme("cpp")->extensions.contains(QStringLiteral("cpp")));
        page.setStyleRole(5, QStringLiteral("string"));
        QCOMPARE(SchemeRegistry::instance().scheme("cpp")->styles.value(5), QStringLiteral("string"));
        page.setIndentation(QStringLiteral("spaces"), 2);
        QCOMPARE(SchemeRegistry::instance().scheme("cpp")->useTabs, std::optional<bool>(false));
        QCOMPARE(SchemeRegistry::instance().scheme("cpp")->tabWidth, 2);
        QVERIFY(page.findChild<QRadioButton *>(QStringLiteral("advanced.indent.spaces"))->isChecked());
        page.setIndentation(QStringLiteral("none"), 2);
        QVERIFY(!SchemeRegistry::instance().scheme("cpp")->useTabs);

        // Own colours for this language, light and night (PN: colours per scheme).
        ThemeManager::instance().init();
        // Fetched each time: saving the scheme reloads the registry.
        auto lightTheme = [] { return SchemeRegistry::instance().theme(ThemeManager::instance().lightThemeName()); };
        auto nightTheme = [] { return SchemeRegistry::instance().theme(ThemeManager::instance().nightThemeName()); };
        page.tabs()->setCurrentIndex(0);
        auto *own = page.findChild<QCheckBox *>(QStringLiteral("advanced.ownColours"));
        auto *styleTree = page.findChild<QTreeWidget *>(QStringLiteral("advanced.styles"));
        for (int i = 0; i < styleTree->topLevelItemCount(); ++i)
            if (styleTree->topLevelItem(i)->data(0, Qt::UserRole).toInt() == 5)
                styleTree->setCurrentItem(styleTree->topLevelItem(i));
        QVERIFY(!own->isChecked());
        QVERIFY(!page.findChild<QPushButton *>(QStringLiteral("advanced.light.fg"))->isEnabled());
        page.setOwnColours(5, true);   // starts from the role's colours
        const Scheme *cpp = SchemeRegistry::instance().scheme("cpp");
        QCOMPARE(*cpp->colours[0].value(5).fg, *lightTheme()->resolve("string").fg);
        QCOMPARE(*cpp->colours[1].value(5).fg, *nightTheme()->resolve("string").fg);
        QVERIFY(own->isChecked());
        page.setStyleColour(5, false, QStringLiteral("fg"), QColor("#aa00aa"));
        cpp = SchemeRegistry::instance().scheme("cpp");
        QCOMPARE(*cpp->colours[0].value(5).fg, QColor("#aa00aa"));
        {
            ScintillaEditBase sci;
            StyleApplier::apply(&sci, *cpp, *lightTheme());
            QCOMPARE(sptr_t(sci.send(SCI_STYLEGETFORE, 5)), sptr_t(0xaa00aa));   // BGR of #aa00aa
            StyleApplier::apply(&sci, *cpp, *nightTheme());
            QCOMPARE(QColor::fromRgb(int(sci.send(SCI_STYLEGETFORE, 5) & 0xff), int((sci.send(SCI_STYLEGETFORE, 5) >> 8) & 0xff),
                                     int((sci.send(SCI_STYLEGETFORE, 5) >> 16) & 0xff)),
                     *nightTheme()->resolve("string").fg);
        }
        page.copyStyleColour(5, QStringLiteral("fg"), true, false);
        cpp = SchemeRegistry::instance().scheme("cpp");
        QVERIFY(ColourPair::contrast(*cpp->colours[1].value(5).fg, *nightTheme()->resolve("default").bg) >= 4.5);
        page.copyStyleColour(5, QStringLiteral("fg"), true, true);
        QCOMPARE(*SchemeRegistry::instance().scheme("cpp")->colours[1].value(5).fg, QColor("#aa00aa"));
        QVERIFY(page.findChild<QToolButton *>(QStringLiteral("advanced.copy.fg.toNight"))->isEnabled());
        if (qEnvironmentVariableIsSet("PNQT_SHOTS")) {
            page.resize(560, 520);
            page.show();
            QTest::qWait(30);
            page.grab().save(qEnvironmentVariable("PNQT_SHOTS") + QStringLiteral("/prefs-advanced-colours.png"));
        }
        page.setOwnColours(5, false);
        QVERIFY(!SchemeRegistry::instance().scheme("cpp")->colours[0].contains(5));
        QVERIFY(!SchemeRegistry::instance().scheme("cpp")->colours[1].contains(5));
        page.resetScheme();
        QVERIFY(!QFile::exists(file));
        QVERIFY(SchemeRegistry::instance().scheme("cpp")->keywords[0].contains(QStringLiteral("while")));
    }
};

QTEST_MAIN(TestPrefs)
#include "tst_prefs.moc"
