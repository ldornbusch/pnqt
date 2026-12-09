#include "testconfig.h"

#include "app/AboutDialog.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/ThemeManager.h"
#include "pnqt_version.h"

#include <QAbstractButton>
#include <QFile>
#include <QLabel>
#include <QTest>
#include <QWheelEvent>

// Help > About: the legend scrolls slowly on a parchment, loops, pauses on hover.
class TstAbout : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
        ThemeManager::instance().init();
    }

    void legend()
    {
        AboutDialog dlg;
        dlg.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dlg));
        LegendScroll *s = dlg.scroll();
        QVERIFY(s->plainText().contains("The Legend of the Multiple Document Interface"));
        QVERIFY(s->plainText().contains("Steelearean"));
        QVERIFY(!s->plainText().contains("##"));   // rendered, not raw Markdown
        QVERIFY(dlg.findChild<QLabel *>("about.info")->text().contains(PNQT_VERSION));
        QVERIFY(!s->toolTip().isEmpty());
        // The licences are in the program: ours, and the notices others ask for.
        QVERIFY(dlg.findChild<QAbstractButton *>("about.licences"));
        for (const char *name : {":/licenses/LICENSE", ":/licenses/licenses/LGPL-3.0.txt", ":/licenses/licenses/GPL-3.0.txt"})
            QVERIFY2(QFile(QString::fromLatin1(name)).size() > 1000, name);
        QFile notices(":/licenses/THIRD-PARTY-NOTICES.txt");
        QVERIFY(notices.open(QIODevice::ReadOnly));
        const QByteArray text = notices.readAll();
        for (const char *holder : {"Simon Steele", "Neil Hodgson", "Mark Gillard", "Unicode, Inc.", "Qt 6 framework"})
            QVERIFY2(text.contains(holder), holder);
        // Slow: roughly one line every two seconds.
        QVERIFY(s->speed() > 3 && s->speed() < 30);
        const qreal start = s->offset();
        QTRY_VERIFY_WITH_TIMEOUT(s->offset() > start + 2, 3000);
        // Hover pauses.
        QEnterEvent enter(QPointF(10, 10), QPointF(10, 10), QPointF(10, 10));
        QCoreApplication::sendEvent(s, &enter);
        QVERIFY(s->isPaused());
        const qreal paused = s->offset();
        QTest::qWait(300);
        QCOMPARE(s->offset(), paused);
        // The wheel scrolls by hand.
        QWheelEvent wheel(QPointF(10, 10), s->mapToGlobal(QPointF(10, 10)), QPoint(), QPoint(0, -120), Qt::NoButton,
                          Qt::NoModifier, Qt::NoScrollPhase, false);
        QCoreApplication::sendEvent(s, &wheel);
        QVERIFY(s->offset() > paused + 10);
        QEvent leave(QEvent::Leave);
        QCoreApplication::sendEvent(s, &leave);
        QVERIFY(!s->isPaused());
        // After the end it comes in again from the bottom.
        s->setOffset(s->documentHeight() + 1);
        QVERIFY(s->offset() < 0);
        // Night mode: still renders (darker parchment).
        // PNQT_ABOUT_PNG=<prefix>: saves pictures to look at (-light.png, -night.png).
        const QString shots = qEnvironmentVariable("PNQT_ABOUT_PNG");
        s->setOffset(120);
        if (!shots.isEmpty())
            dlg.grab().save(shots + "-light.png");
        ThemeManager::instance().setMode(ThemeManager::Mode::Night);
        const QPixmap night = dlg.grab();
        QVERIFY(!night.isNull());
        if (!shots.isEmpty())
            night.save(shots + "-night.png");
        ThemeManager::instance().setMode(ThemeManager::Mode::Light);
    }
};

QTEST_MAIN(TstAbout)
#include "tst_about.moc"
