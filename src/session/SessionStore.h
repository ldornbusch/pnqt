#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QStringList>

// Where sessions live on disk (docs/session-restore.md, "Storage"):
//   <config>/sessions/<name>/session.json       layout and document state
//                            session.json.bak   the previous version
//                            buffers/<id>.txt   text of unsaved/untitled documents
//                            buffers/<id>.undo  undo history (optional)
//                            session.lock       owner while a PN-Qt runs it
// All writes are atomic (temporary file, flush, rename).
namespace SessionStore {

constexpr int kVersion = 1;

QString root();
QString dir(const QString &name);
// Names are folder names: letters, digits, space, - _ . (not empty, no "..").
bool isValidName(const QString &name);
QStringList names();   // existing sessions, sorted
bool exists(const QString &name);
bool remove(const QString &name);

// Reads session.json, falling back to session.json.bak if it is missing or
// corrupt (`fromBackup` says so). Migrates older versions.
bool read(const QString &name, QJsonObject *out, bool *fromBackup, QString *error);
// Writes session.json atomically; the previous one becomes session.json.bak.
bool write(const QString &name, const QJsonObject &json, QString *error);

// A buffer file or window id as session.json may name it: one plain file
// name, nothing that leads out of the session's folder.
bool isFileName(const QString &name);
// Both refuse a name that is not one (isFileName).
bool writeBuffer(const QString &name, const QString &file, const QByteArray &bytes, QString *error);
QByteArray readBuffer(const QString &name, const QString &file, bool *ok);
// Deletes buffer files no longer referenced.
void removeBuffersExcept(const QString &name, const QSet<QString> &keep);

// The lock: free, left behind by a PN-Qt that did not exit cleanly (crash),
// or held by another running PN-Qt.
enum class Lock { Free, Stale, Held };
Lock lockState(const QString &name);
bool lock(const QString &name);
void unlock(const QString &name);

// Migration of version 0 (pnqt.ini "session/files", "session/active",
// "projects/*") to a version 1 session.
QJsonObject migrateFromIni();

} // namespace SessionStore
