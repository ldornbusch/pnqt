#include "features/FileReplace.h"

#include "editor/SciUtil.h"
#include "editor/EditorCommands.h"
#include "editor/TextFile.h"

#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <ScintillaEditBase.h>

#include <algorithm>

namespace FileReplace {

namespace {

QString eolString(TextFile::Eol eol) { return QString::fromLatin1(SciUtil::eolBytes(eol)); }

TextFile::Eol editorEol(ScintillaEditBase *sci)
{
    switch (int(sci->send(SCI_GETEOLMODE))) {
    case SC_EOL_CRLF: return TextFile::Eol::CrLf;
    case SC_EOL_CR: return TextFile::Eol::Cr;
    default: return TextFile::Eol::Lf;
    }
}

// The ticked hits, in text order, with their line breaks in the file's style.
QVector<FileSearch::Hit> chosen(const QVector<FileSearch::Hit> &hits, QVector<int> indexes, const QString &eol)
{
    std::sort(indexes.begin(), indexes.end());
    indexes.erase(std::unique(indexes.begin(), indexes.end()), indexes.end());
    QVector<FileSearch::Hit> out;
    for (int i : std::as_const(indexes)) {
        if (i < 0 || i >= hits.size())
            continue;
        FileSearch::Hit h = hits.at(i);
        h.replacement.replace(QLatin1Char('\n'), eol);
        out.append(h);
    }
    return out;
}

QString applied(const QString &text, const QVector<FileSearch::Hit> &hits)
{
    QString out;
    out.reserve(text.size());
    int pos = 0;
    for (const FileSearch::Hit &h : hits) {
        out += QStringView(text).mid(pos, h.start - pos);
        out += h.replacement;
        pos = h.start + h.length;
    }
    out += QStringView(text).mid(pos);
    return out;
}

QString changedSincePreview()
{
    return QObject::tr("changed since the preview; search again");
}

} // namespace

Outcome apply(const FileSearch::Request &request, const QVector<Selection> &selections, const Options &options)
{
    Outcome out;
    int done = 0;
    for (const Selection &sel : selections) {
        if (options.progress && !options.progress(done++, int(selections.size()))) {
            out.cancelled = true;
            break;
        }
        if (sel.changes.isEmpty())
            continue;
        auto skip = [&](const QString &reason) { out.skipped << QStringLiteral("%1: %2").arg(sel.file, reason); };

        if (ScintillaEditBase *sci = options.openDocument ? options.openDocument(sel.file) : nullptr) {
            // Open document: edit the buffer, one undo step.
            if (sci->send(SCI_GETREADONLY)) {
                skip(QObject::tr("write-protected"));
                continue;
            }
            const QByteArray utf8 = EditorCommands::text(sci);
            if (FileSearch::fingerprint(utf8) != sel.fingerprint) {
                skip(changedSincePreview());
                continue;
            }
            if (!TextFile::isValidUtf8(utf8)) {
                // Positions could not be mapped back to the bytes reliably.
                skip(QObject::tr("the document has invalid UTF-8 bytes (Tools > Fix Characters)"));
                continue;
            }
            const QString text = QString::fromUtf8(utf8);
            const QVector<FileSearch::Hit> hits
                = chosen(FileSearch::findHits(request, text), sel.changes, eolString(editorEol(sci)));
            // Positions in bytes (Scintilla), computed in one pass.
            QVector<QPair<sptr_t, sptr_t>> bytes;
            sptr_t byte = 0;
            int pos = 0;
            for (const FileSearch::Hit &h : hits) {
                byte += QStringView(text).mid(pos, h.start - pos).toUtf8().size();
                const sptr_t start = byte;
                byte += QStringView(text).mid(h.start, h.length).toUtf8().size();
                bytes.append({start, byte});
                pos = h.start + h.length;
            }
            sci->send(SCI_BEGINUNDOACTION);
            for (int i = int(hits.size()) - 1; i >= 0; --i) {
                const QByteArray r = hits.at(i).replacement.toUtf8();
                sci->send(SCI_SETTARGETRANGE, bytes.at(i).first, bytes.at(i).second);
                sci->send(SCI_REPLACETARGET, r.size(), reinterpret_cast<sptr_t>(r.constData()));
            }
            sci->send(SCI_ENDUNDOACTION);
            out.replaced += int(hits.size());
            ++out.files;
            ++out.openDocuments;
            out.batch.open.append({sel.file, sci, FileSearch::fingerprint(EditorCommands::text(sci))});
            continue;
        }

        // File on disk.
        const QFileInfo fi(sel.file);
        if (!fi.exists()) {
            skip(QObject::tr("not found"));
            continue;
        }
        if (!fi.isWritable()) {
            skip(QObject::tr("read-only"));
            continue;
        }
        QFile f(sel.file);
        if (!f.open(QIODevice::ReadOnly)) {
            skip(f.errorString());
            continue;
        }
        const QByteArray raw = f.readAll();
        f.close();
        const TextFile::Decoded decoded = TextFile::decode(raw, TextFile::platformEol());
        if (decoded.binary) {
            skip(QObject::tr("not a text file"));
            continue;
        }
        if (FileSearch::fingerprint(decoded.utf8) != sel.fingerprint) {
            skip(changedSincePreview());
            continue;
        }
        const QString text = QString::fromUtf8(decoded.utf8);
        const QVector<FileSearch::Hit> hits
            = chosen(FileSearch::findHits(request, text), sel.changes, eolString(decoded.eol));
        const QByteArray newUtf8 = applied(text, hits).toUtf8();
        if (!TextFile::canEncode(newUtf8, decoded.encoding)) {
            skip(QObject::tr("the replacement has characters that %1 cannot store")
                     .arg(TextFile::encodingName(decoded.encoding)));
            continue;
        }
        const QByteArray bytes = TextFile::encode(newUtf8, decoded.encoding);
        QString error;
        if (options.backups) {
            // Never over an older backup: that one may be the true
            // original. The first free of .bak, .bak2, .bak3, ...
            QString bak = sel.file + QStringLiteral(".bak");
            for (int n = 2; QFileInfo::exists(bak); ++n)
                bak = sel.file + QStringLiteral(".bak") + QString::number(n);
            if (!TextFile::writeAtomic(bak, raw, &error)) {
                skip(QObject::tr("could not write the backup: %1").arg(error));
                continue;
            }
        }
        if (!TextFile::writeAtomic(sel.file, bytes, &error)) {
            skip(error);
            continue;
        }
        out.replaced += int(hits.size());
        ++out.files;
        out.batch.disk.append({sel.file, raw, bytes});
    }
    return out;
}

UndoOutcome undo(const Batch &batch)
{
    UndoOutcome out;
    const QString changed = QObject::tr("changed since the replace");
    for (const Batch::OpenDocument &d : batch.open) {
        if (!d.editor) {
            out.skipped << QStringLiteral("%1: %2").arg(d.file, QObject::tr("closed since the replace"));
            continue;
        }
        if (FileSearch::fingerprint(EditorCommands::text(d.editor)) != d.fingerprintAfter) {
            out.skipped << QStringLiteral("%1: %2").arg(d.file, changed);
            continue;
        }
        d.editor->send(SCI_UNDO);   // the replace was one undo step
        ++out.restored;
    }
    for (const Batch::DiskFile &d : batch.disk) {
        QFile f(d.path);
        if (!f.open(QIODevice::ReadOnly) || f.readAll() != d.written) {
            out.skipped << QStringLiteral("%1: %2").arg(d.path, changed);
            continue;
        }
        f.close();
        QString error;
        if (!TextFile::writeAtomic(d.path, d.original, &error)) {
            out.skipped << QStringLiteral("%1: %2").arg(d.path, error);
            continue;
        }
        ++out.restored;
    }
    return out;
}

} // namespace FileReplace
