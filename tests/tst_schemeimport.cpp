#include "testconfig.h"

#include "schemes/PnSchemeImport.h"
#include "schemes/Scheme.h"
#include "schemes/SchemeRegistry.h"
#include "schemes/Theme.h"

#include <QTemporaryDir>
#include <QtTest>

namespace {

// master.scheme: shared keyword classes.
const QByteArray kMaster = R"x(<?xml version="1.0" encoding="UTF-8"?>
<Scheme>
  <style-classes><style-class name="default" size="10"/></style-classes>
  <keyword-classes>
    <keyword-class name="shared">alpha beta</keyword-class>
  </keyword-classes>
</Scheme>)x";

const QByteArray kScheme = R"x(<?xml version="1.0" encoding="UTF-8"?>
<Scheme>
  <keyword-classes>
    <keyword-class name="own">if then
      else</keyword-class>
    <keyword-class name="both"><include-class name="own"/><include-class name="shared"/> gamma</keyword-class>
  </keyword-classes>
  <base-language name="base">
    <lexer name="cpp"/>
    <property name="lexer.cpp.track.preprocessor" value="0"/>
    <use-styles>
      <style name="Default" key="32"/>
      <style name="Whitespace" key="0" class="whitespace"/>
      <style name="Comment" key="1" class="commentbox"/>
      <style name="Strange" key="8"/>
    </use-styles>
  </base-language>
  <language base="base" name="Demo" title="Demo &amp; Co" folding="true" foldcompact="false">
    <comments line="--" streamStart="{-" streamEnd="-}"/>
    <use-keywords>
      <keyword key="0" name="Keywords" class="both"/>
      <keyword key="1" name="Inline">one &quot;two&quot;</keyword>
    </use-keywords>
    <use-styles>
      <group name="g" class="whatever">
        <style name="Doc Comment" key="3"/>
      </group>
      <style name="Keyword" key="5" class="keyword" fore="7F007F" back="#efefff" bold="true"/>
    </use-styles>
  </language>
  <language name="nolexer" title="No Lexer">
    <lexer name="doesnotexist"/>
  </language>
</Scheme>)x";

} // namespace

class TestSchemeImport : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() { SchemeRegistry::instance().load(); }

    void extMap()
    {
        const auto map = PnSchemeImport::parseExtMap(".dm=Demo\r\n.DX=demo\r\nMakefile=demo\r\n; comment\r\n.c=cpp\r\n");
        QCOMPARE(map.value("demo"), QStringList({"dm", "dx", "=Makefile"}));
        QCOMPARE(map.value("cpp"), QStringList({"c"}));
    }

    void convert()
    {
        QString error;
        const auto list = PnSchemeImport::convert(kScheme, kMaster, PnSchemeImport::parseExtMap(".dm=demo\nDemofile=demo\n"),
                                                  &error);
        QCOMPARE(list.size(), 2);
        const PnSchemeImport::Converted &c = list.first();
        QCOMPARE(c.name, QStringLiteral("Demo"));
        Scheme s;
        QVERIFY2(Scheme::parse(c.toml, "x", &s, &error), qPrintable(error + "\n" + c.toml));
        QCOMPARE(s.name, QStringLiteral("Demo"));
        QCOMPARE(s.title, QStringLiteral("Demo & Co"));
        QCOMPARE(s.lexer, QStringLiteral("cpp"));                     // from the base language
        QCOMPARE(s.extensions, QStringList{"dm"});
        QCOMPARE(s.filenames, QStringList{"demofile"});   // matched case-insensitively
        QCOMPARE(s.lineComment, QStringLiteral("--"));
        QCOMPARE(s.blockCommentStart, QStringLiteral("{-"));
        // (No C comment tokens in the fixture: moc reads "/*" in a raw string as a comment.)
        QStringList words = s.keywords.value(0).simplified().split(' ');
        words.sort();   // order does not matter to Scintilla
        QCOMPARE(words, QStringList({"alpha", "beta", "else", "gamma", "if", "then"}));
        QCOMPARE(s.keywords.value(1).simplified(), QStringLiteral("one \"two\""));
        QCOMPARE(s.properties.at("fold"), QStringLiteral("1"));
        QCOMPARE(s.properties.at("fold.compact"), QStringLiteral("0"));
        QCOMPARE(s.properties.at("lexer.cpp.track.preprocessor"), QStringLiteral("0"));
        QCOMPARE(s.styles.value(0), QStringLiteral("default"));
        QCOMPARE(s.styles.value(1), QStringLiteral("comment"));
        QCOMPARE(s.styles.value(3), QStringLiteral("comment.doc"));   // from the name, inside a group
        QCOMPARE(s.styles.value(5), QStringLiteral("keyword"));
        // PN's own colours: light as they were, night adjusted for a dark background.
        QCOMPARE(*s.colours[0].value(5).fg, QColor("#7f007f"));
        QCOMPARE(*s.colours[0].value(5).bg, QColor("#efefff"));
        QCOMPARE(s.colours[0].value(5).bold, std::optional<bool>(true));
        QVERIFY(s.colours[1].value(5).bg->lightnessF() < 0.5);
        QVERIFY(s.colours[1].value(5).fg->lightnessF() > 0.5);
        QVERIFY(!s.colours[0].contains(1));
        QVERIFY(!s.styles.contains(8));                                 // unknown: the lexer decides
        QVERIFY(!s.styles.contains(32));
        QVERIFY(c.warnings.join(' ').contains("8 \"Strange\""));

        // Every role used exists in the built-in themes.
        for (const QString &themeName : SchemeRegistry::instance().themeNames()) {
            const Theme *t = SchemeRegistry::instance().theme(themeName);
            for (const QString &role : s.styles)
                QVERIFY2(t->roles.contains(role) || t->roles.contains(role.section('.', 0, 0)), qPrintable(role));
        }

        const PnSchemeImport::Converted &n = list.at(1);
        QVERIFY(n.warnings.join(' ').contains("doesnotexist"));
        QVERIFY(n.warnings.join(' ').contains("no file extensions"));
        QVERIFY(Scheme::parse(n.toml, "x", &s, &error));
        QCOMPARE(s.lexer, QStringLiteral("null"));
    }

    void badXml()
    {
        QString error;
        QVERIFY(PnSchemeImport::convert("<Scheme><language", {}, {}, &error).isEmpty());
        QVERIFY(!error.isEmpty());
        error.clear();
        QVERIFY(PnSchemeImport::convert("<other/>", {}, {}, &error).isEmpty());
        QVERIFY(error.contains("Scheme"));
    }

    // The command line tool: master.scheme and extmap.dat next to the file
    // are used; existing files are kept unless forced.
    void run()
    {
        QTemporaryDir in, out;
        auto write = [](const QString &path, const QByteArray &data) {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(data);
        };
        write(in.filePath("demo.scheme"), kScheme);
        write(in.filePath("master.scheme"), kMaster);
        write(in.filePath("extmap.dat"), ".dm=demo\r\n");
        QCOMPARE(PnSchemeImport::run({in.filePath("demo.scheme"), in.filePath("master.scheme")}, out.path(), false), 0);
        QFile f(out.filePath("demo.toml"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray toml = f.readAll();
        QVERIFY(toml.contains("alpha beta"));
        QVERIFY(toml.contains("extensions = [\"dm\"]"));
        QVERIFY(QFile::exists(out.filePath("nolexer.toml")));
        f.close();
        write(out.filePath("demo.toml"), "mine");
        QCOMPARE(PnSchemeImport::run({in.filePath("demo.scheme")}, out.path(), false), 0);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("mine"));
        f.close();
        QCOMPARE(PnSchemeImport::run({in.filePath("demo.scheme")}, out.path(), true), 0);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QVERIFY(f.readAll().contains("alpha"));
        QCOMPARE(PnSchemeImport::run({in.filePath("missing.scheme")}, out.path(), false), 1);
    }
};

QTEST_MAIN(TestSchemeImport)
#include "tst_schemeimport.moc"
