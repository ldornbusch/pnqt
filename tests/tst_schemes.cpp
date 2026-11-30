#include "testconfig.h"
#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/StyleApplier.h"
#include "schemes/Theme.h"

#include <ILexer.h>
#include <Lexilla.h>
#include <ScintillaEditBase.h>
#include <Scintilla.h>

#include <QTest>

namespace {

bool themeHasRole(const Theme &t, QString role)
{
    while (!role.isEmpty()) {
        if (t.roles.contains(role))
            return true;
        const int dot = role.lastIndexOf(QLatin1Char('.'));
        role = dot < 0 ? QString() : role.left(dot);
    }
    return false;
}

QStringList splitNames(const char *s)
{
    return QString::fromUtf8(s ? s : "").split(QRegularExpression(QStringLiteral("[\\n\\r]")),
                                              Qt::SkipEmptyParts);
}

} // namespace

class TstSchemes : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        SchemeRegistry::instance().load();
    }

    void builtinsLoadWithoutErrors()
    {
        const QStringList errors = SchemeRegistry::instance().errors();
        QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QLatin1Char('\n'))));
        QVERIFY(SchemeRegistry::instance().schemes().size() >= 20);
        QVERIFY(SchemeRegistry::instance().theme(QStringLiteral("light")));
        QVERIFY(SchemeRegistry::instance().theme(QStringLiteral("night")));
    }

    // Catches typos in lexer names, keyword set numbers, properties and roles.
    void schemesMatchLexilla()
    {
        const Theme *light = SchemeRegistry::instance().theme(QStringLiteral("light"));
        const Theme *night = SchemeRegistry::instance().theme(QStringLiteral("night"));
        for (const Scheme *s : SchemeRegistry::instance().schemes()) {
            const QString where = s->name;
            Scintilla::ILexer5 *lexer = CreateLexer(s->lexer.toUtf8().constData());
            QVERIFY2(lexer, qPrintable(where + ": unknown lexer " + s->lexer));

            const int wordSets = int(splitNames(lexer->DescribeWordListSets()).size());
            QVERIFY2(s->keywords.size() <= std::max(wordSets, 0) || s->keywords.isEmpty(),
                     qPrintable(QStringLiteral("%1: %2 keyword sets, lexer has %3")
                                    .arg(where).arg(s->keywords.size()).arg(wordSets)));

            const QStringList props = splitNames(lexer->PropertyNames());
            if (!props.isEmpty()) {
                for (const auto &[key, value] : s->properties) {
                    Q_UNUSED(value);
                    if (key == QLatin1String("fold"))   // generic, read by every folder
                        continue;
                    QVERIFY2(props.contains(key),
                             qPrintable(QStringLiteral("%1: lexer has no property %2").arg(where, key)));
                }
            }

            const int named = lexer->NamedStyles();
            int last = named - 1;
            for (auto it = s->styles.constBegin(); it != s->styles.constEnd(); ++it)
                last = std::max(last, it.key());
            for (int style = 0; style <= last; ++style) {
                const QString tags = style < named ? QString::fromUtf8(lexer->TagsOfStyle(style)) : QString();
                const QString role = StyleApplier::roleForStyle(*s, style, tags);
                QVERIFY2(themeHasRole(*light, role) && themeHasRole(*night, role),
                         qPrintable(QStringLiteral("%1: style %2 uses role '%3' missing from a theme")
                                        .arg(where).arg(style).arg(role)));
            }
            lexer->Release();
        }
    }

    void fileMatching_data()
    {
        QTest::addColumn<QString>("file");
        QTest::addColumn<QString>("scheme");
        QTest::newRow("cpp") << "src/main.cpp" << "cpp";
        QTest::newRow("header") << "/x/Foo.H" << "cpp";
        QTest::newRow("cmake") << "/p/CMakeLists.txt" << "cmake";
        QTest::newRow("makefile") << "Makefile" << "makefile";
        QTest::newRow("markdown") << "README.md" << "markdown";
        QTest::newRow("python") << "a/b/c.py" << "python";
        QTest::newRow("toml") << "light.toml" << "toml";
        QTest::newRow("unknown") << "file.unknownext" << "text";
        QTest::newRow("no ext") << "LICENSE" << "text";
    }

    void fileMatching()
    {
        QFETCH(QString, file);
        QFETCH(QString, scheme);
        QCOMPARE(SchemeRegistry::instance().schemeForFile(file)->name, scheme);
    }

    void tagsToRoles()
    {
        QCOMPARE(roleFromLexerTags(QStringLiteral("comment documentation line")), QStringLiteral("comment.doc"));
        QCOMPARE(roleFromLexerTags(QStringLiteral("comment line")), QStringLiteral("comment"));
        QCOMPARE(roleFromLexerTags(QStringLiteral("literal numeric")), QStringLiteral("number"));
        QCOMPARE(roleFromLexerTags(QStringLiteral("error literal string")), QStringLiteral("error"));
        QCOMPARE(roleFromLexerTags(QStringLiteral("literal string escapesequence")), QStringLiteral("string.escape"));
        QCOMPARE(roleFromLexerTags(QString()), QStringLiteral("default"));
    }

    void roleFallback()
    {
        Theme t;
        QString err;
        QVERIFY2(Theme::parse("[roles]\ndefault = { fg = \"#111111\", bg = \"#eeeeee\" }\n"
                              "comment = { fg = \"#00ff00\", italic = true }\n",
                              QStringLiteral("t"), &t, &err),
                 qPrintable(err));
        const RoleStyle doc = t.resolve(QStringLiteral("comment.doc.line"));
        QCOMPARE(*doc.fg, QColor(0x00, 0xff, 0x00));
        QCOMPARE(*doc.bg, QColor(0xee, 0xee, 0xee));
        QVERIFY(*doc.italic);
        QVERIFY(!*doc.bold);
    }

    void badFilesReportErrors()
    {
        Scheme s;
        QString err;
        QVERIFY(!Scheme::parse("[scheme\nname = 1", QStringLiteral("x"), &s, &err));
        QVERIFY(err.contains(QLatin1String("line")));
        QVERIFY(!Scheme::parse("[styles]\nabc = \"keyword\"", QStringLiteral("x"), &s, &err));
        Theme t;
        QVERIFY(!Theme::parse("[roles]\ndefault = { fg = \"not a colour\" }", QStringLiteral("x"), &t, &err));
    }

    void nightThemeHasPalette()
    {
        const Theme *night = SchemeRegistry::instance().theme(QStringLiteral("night"));
        QVERIFY(night->dark);
        QVERIFY(night->palette.has_value());
        QVERIFY(night->palette->color(QPalette::Window).lightness() < 100);
        QVERIFY(!SchemeRegistry::instance().theme(QStringLiteral("light"))->palette.has_value());
    }

    void applyToEditor()
    {
        ScintillaEditBase sci;
        const Theme *night = SchemeRegistry::instance().theme(QStringLiteral("night"));
        for (const Scheme *s : SchemeRegistry::instance().schemes())
            StyleApplier::apply(&sci, *s, *night);
        const Scheme *cpp = SchemeRegistry::instance().scheme(QStringLiteral("cpp"));
        StyleApplier::apply(&sci, *cpp, *night);
        sci.sends(SCI_SETTEXT, 0, "int main() { return 0; } // hi");
        sci.send(SCI_COLOURISE, 0, -1);
        QCOMPARE(int(sci.send(SCI_GETSTYLEAT, 0)), 16);   // "int" = SCE_C_WORD2 (types)
        const QColor commentFg = *night->resolve(QStringLiteral("comment")).fg;
        const int commentStyle = int(sci.send(SCI_GETSTYLEAT, 26));
        const sptr_t fg = sci.send(SCI_STYLEGETFORE, commentStyle);
        QCOMPARE(QColor(int(fg & 0xff), int((fg >> 8) & 0xff), int((fg >> 16) & 0xff)), commentFg);
    }
};

QTEST_MAIN(TstSchemes)
#include "tst_schemes.moc"
