#pragma once

#include "features/FileSearch.h"

#include <QPointer>

#include <functional>

class ScintillaEditBase;

// Replace in Files: applies the changes ticked in the preview.
//
// Open documents are changed in the editor (one undo step each, not
// saved); other files are written to disk, keeping their encoding and line
// endings (a replacement's line breaks get the file's line ending). A file
// that changed since the preview is skipped, as are read-only files and
// replacements the file's encoding cannot store.
namespace FileReplace {

struct Selection {
    QString file;
    QByteArray fingerprint;       // from the preview
    QVector<int> changes;         // indexes into FileChanges::changes
};

struct Options {
    bool backups = false;         // copy each file to <file>.bak before writing
    // The editor of an open document, or nullptr.
    std::function<ScintillaEditBase *(const QString &file)> openDocument;
    // Called before each file with how many are done; false stops there
    // (what was replaced until then stays, and can be undone as a batch).
    std::function<bool(int done, int total)> progress;
};

// What was done, for Undo Replace in Files.
struct Batch {
    struct DiskFile {
        QString path;
        QByteArray original;      // bytes before
        QByteArray written;       // bytes after
    };
    struct OpenDocument {
        QString file;
        QPointer<ScintillaEditBase> editor;
        QByteArray fingerprintAfter;
    };
    QVector<DiskFile> disk;
    QVector<OpenDocument> open;
    bool isEmpty() const { return disk.isEmpty() && open.isEmpty(); }
};

struct Outcome {
    int replaced = 0;             // matches
    int files = 0;                // files written or changed
    int openDocuments = 0;        // of those: changed in the editor
    QStringList skipped;          // "file: reason"
    bool cancelled = false;       // stopped by Options::progress
    Batch batch;
};

Outcome apply(const FileSearch::Request &request, const QVector<Selection> &selections, const Options &options);

struct UndoOutcome {
    int restored = 0;
    QStringList skipped;          // changed since the replace
};
// Restores what `batch` changed, where nothing has changed since.
UndoOutcome undo(const Batch &batch);

} // namespace FileReplace
