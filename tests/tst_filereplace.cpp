#include "testconfig.h"
#include "editor/EditorCommands.h"
#include "editor/TextFile.h"
#include "features/FileReplace.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <ScintillaEditBase.h>

using namespace FileSearch;

namespace {

QByteArray readAll(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

void write(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

QByteArray utf16le(const QString &s)
{
    return TextFile::encode(s.toUtf8(), TextFile::Encoding::Utf16LE);
}

// Preview of a file on disk, as the searcher would produce it.
FileReplace::Selection select(const Request &r, const QString &path, QVector<int> changes = {})
{
    const QByteArray utf8 = TextFile::decode(readAll(path), TextFile::Eol::Lf).utf8;
    if (changes.isEmpty())
        for (int i = 0; i < previewText(r, QString::fromUtf8(utf8)).size(); ++i)
            changes << i;
    return {path, fingerprint(utf8), changes};
}

} // namespace

class TstFileReplace : public QObject {
    Q_OBJECT
private slots:
    void groupsAndPreview()
    {
        Request r;
        r.findText = "(\\w+)=(\\d+)";
        r.regex = true;
        r.replaceText = "$2=\\1 \\\\ $$";
        const QVector<Hit> hits = findHits(r, "  a=1, bb=22\n");
        QCOMPARE(hits.size(), 2);
        QCOMPARE(hits[0].replacement, QString("1=a \\ $"));
        QCOMPARE(hits[1].replacement, QString("22=bb \\ $"));

        const QVector<Change> c = previewText(r, "  a=1, bb=22\n");
        QCOMPARE(c[1].before, QString("  a=1, bb=22"));
        QCOMPARE(c[1].beforeRange, (QPair<int, int>{7, 5}));
        QCOMPARE(c[1].after, QString("  a=1, 22=bb \\ $"));   // only this change applied
        QCOMPARE(c[1].afterRange, (QPair<int, int>{7, 9}));

        // Multi-line: the line breaks show as ↵.
        Request m;
        m.findText = "a;\\nb";
        m.regex = true;
        m.replaceText = "x\\ny";
        const QVector<Change> mc = previewText(m, "1a;\r\nb2\r\n");
        QCOMPARE(mc.size(), 1);
        QCOMPARE(mc[0].after, QString("1x↵y2"));
        QCOMPARE(mc[0].endLine, 2);
    }

    void diskKeepsEncodingAndLineEndings()
    {
        QTemporaryDir dir;
        const QString f16 = dir.filePath("u16.txt");
        write(f16, utf16le("one a;\r\nb two\r\nkeep a;\r\nb\r\n"));
        Request r;
        r.findText = "a;\\nb";
        r.regex = true;
        r.replaceText = "X\\nY";
        // Only the first of the two matches ticked; backups on.
        FileReplace::Options opt;
        opt.backups = true;
        FileReplace::Outcome o = FileReplace::apply(r, {select(r, f16, {0})}, opt);
        QCOMPARE(o.replaced, 1);
        QCOMPARE(o.files, 1);
        QVERIFY(o.skipped.isEmpty());
        QCOMPARE(readAll(f16), utf16le("one X\r\nY two\r\nkeep a;\r\nb\r\n"));   // UTF-16, CRLF kept
        QCOMPARE(readAll(f16 + ".bak"), utf16le("one a;\r\nb two\r\nkeep a;\r\nb\r\n"));

        // Undo restores the original bytes.
        FileReplace::UndoOutcome u = FileReplace::undo(o.batch);
        QCOMPARE(u.restored, 1);
        QCOMPARE(readAll(f16), utf16le("one a;\r\nb two\r\nkeep a;\r\nb\r\n"));

        // A second replace does not write over the first backup: it may
        // be the only copy of the true original.
        QFile first(f16 + ".bak");
        QVERIFY(first.open(QIODevice::WriteOnly));
        first.write("the true original");
        first.close();
        o = FileReplace::apply(r, {select(r, f16, {0})}, opt);
        QCOMPARE(o.files, 1);
        QCOMPARE(readAll(f16 + ".bak"), QByteArray("the true original"));
        QCOMPARE(readAll(f16 + ".bak2"), utf16le("one a;\r\nb two\r\nkeep a;\r\nb\r\n"));
    }

    // Cancel after the second file: two are replaced and can be undone,
    // the third is untouched.
    void progressAndCancel()
    {
        QTemporaryDir dir;
        Request r;
        r.findText = "old";
        r.replaceText = "new";
        QVector<FileReplace::Selection> sels;
        QStringList files;
        for (int i = 0; i < 3; ++i) {
            files << dir.filePath(QStringLiteral("f%1.txt").arg(i));
            write(files.last(), "old\n");
            sels << select(r, files.last());
        }
        FileReplace::Options opt;
        QVector<int> seen;
        opt.progress = [&seen](int done, int total) {
            seen << done;
            return total == 3 && done < 2;
        };
        const FileReplace::Outcome o = FileReplace::apply(r, sels, opt);
        QCOMPARE(seen, (QVector<int>{0, 1, 2}));
        QVERIFY(o.cancelled);
        QCOMPARE(o.files, 2);
        QCOMPARE(readAll(files.at(0)), QByteArray("new\n"));
        QCOMPARE(readAll(files.at(1)), QByteArray("new\n"));
        QCOMPARE(readAll(files.at(2)), QByteArray("old\n"));
        QCOMPARE(FileReplace::undo(o.batch).restored, 2);
        QCOMPARE(readAll(files.at(0)), QByteArray("old\n"));
    }

    void skips()
    {
        QTemporaryDir dir;
        Request r;
        r.findText = "old";
        r.replaceText = "→new";   // not in Windows-1252
        const QString ansi = dir.filePath("ansi.txt");
        write(ansi, "old caf\xE9\n");      // Windows-1252 é: decoded as ANSI
        const QString changed = dir.filePath("changed.txt");
        write(changed, "old\n");
        const FileReplace::Selection changedSel = select(r, changed);
        write(changed, "old old\n");       // edited after the preview
        const QString ro = dir.filePath("ro.txt");
        write(ro, "old\n");
        QFile::setPermissions(ro, QFileDevice::ReadOwner);

        FileReplace::Outcome o = FileReplace::apply(r, {select(r, ansi), changedSel, select(r, ro)}, {});
        QCOMPARE(o.replaced, 0);
        QCOMPARE(o.skipped.size(), 3);
        QVERIFY(o.skipped[0].contains("cannot store"));
        QVERIFY(o.skipped[1].contains("changed since the preview"));
        QVERIFY(o.skipped[2].contains("read-only"));
        QCOMPARE(readAll(ansi), QByteArray("old caf\xE9\n"));
        QFile::setPermissions(ro, QFileDevice::ReadOwner | QFileDevice::WriteOwner);

        // Undo skips files edited after the replace.
        r.replaceText = "new";
        o = FileReplace::apply(r, {select(r, ansi)}, {});
        QCOMPARE(readAll(ansi), QByteArray("new caf\xE9\n"));   // still ANSI
        write(ansi, "edited\n");
        const FileReplace::UndoOutcome u = FileReplace::undo(o.batch);
        QCOMPARE(u.restored, 0);
        QCOMPARE(u.skipped.size(), 1);
    }

    void openDocumentIsOneUndoStep()
    {
        ScintillaEditBase sci;
        sci.send(SCI_SETEOLMODE, SC_EOL_CRLF);
        const QByteArray text = "füü = 1;\r\nfüü = 2;\r\n";   // multi-byte UTF-8 before the hits
        sci.send(SCI_SETTEXT, 0, reinterpret_cast<sptr_t>(QString::fromUtf8(text).toUtf8().constData()));
        sci.send(SCI_EMPTYUNDOBUFFER);
        const QByteArray utf8 = EditorCommands::text(&sci);

        Request r;
        r.findText = "= (\\d)";
        r.regex = true;
        r.replaceText = "=\\n  $1";
        FileReplace::Options opt;
        opt.openDocument = [&](const QString &f) { return f == "doc" ? &sci : nullptr; };
        const FileReplace::Selection sel{"doc", fingerprint(utf8), {0, 1}};
        FileReplace::Outcome o = FileReplace::apply(r, {sel}, opt);
        QCOMPARE(o.replaced, 2);
        QCOMPARE(o.openDocuments, 1);
        QCOMPARE(QString::fromUtf8(EditorCommands::text(&sci)),
                 QString::fromUtf8("füü =\r\n  1;\r\nfüü =\r\n  2;\r\n"));   // editor's CRLF

        // Undo Replace in Files = one editor undo.
        QCOMPARE(FileReplace::undo(o.batch).restored, 1);
        QCOMPARE(EditorCommands::text(&sci), utf8);
        QVERIFY(!sci.send(SCI_CANUNDO));

        // A preview of other text is not applied.
        sci.send(SCI_APPENDTEXT, 1, reinterpret_cast<sptr_t>("x"));
        o = FileReplace::apply(r, {sel}, opt);
        QCOMPARE(o.replaced, 0);
        QCOMPARE(o.skipped.size(), 1);
    }

    // What the editor would open as bytes is never rewritten, even when the
    // first kilobytes look like text.
    void binaryFilesAreLeftAlone()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("data.bin");
        QByteArray bytes = QByteArray("x=1\n").repeated(4000);
        bytes += QByteArray("\x00\xFF\xFE\x80 x=1\n", 9);
        write(path, bytes);
        QVERIFY(TextFile::decode(bytes, TextFile::Eol::Lf).binary);
        Request r;
        r.findText = "x=1";
        r.replaceText = "y=2";
        const FileReplace::Outcome o = FileReplace::apply(r, {select(r, path, {0})}, {});
        QCOMPARE(o.replaced, 0);
        QCOMPARE(o.skipped.size(), 1);
        QCOMPARE(readAll(path), bytes);
    }
};

QTEST_MAIN(TstFileReplace)
#include "tst_filereplace.moc"
