#pragma once

#include "editor/TextFile.h"

#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QString>

#include <functional>

// Options pages that write the user's theme or scheme files while the
// dialog is open (Styles, Advanced): Cancel puts the files back.
namespace Prefs {

// Remembers the files `paths` as they are now (a missing file too). When
// `dialog` is cancelled, every file that differs is restored or removed
// again, then `reload` is called once. With `folder`, the .toml files
// made there in the meantime (Save As, Load) are removed too.
inline void restoreFilesOnCancel(QDialog *dialog, const QStringList &paths, std::function<void()> reload,
                                 const QString &folder = QString())
{
    QHash<QString, QByteArray> before;   // null: there was no file
    for (const QString &path : paths) {
        QFile f(path);
        before.insert(path, f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray());
    }
    auto tomlFiles = [folder] {
        QStringList out;
        if (!folder.isEmpty())
            for (const QFileInfo &fi : QDir(folder).entryInfoList({QStringLiteral("*.toml")}, QDir::Files))
                out << fi.absoluteFilePath();
        return out;
    };
    const QStringList existed = tomlFiles();
    QObject::connect(dialog, &QDialog::rejected, dialog, [before, existed, tomlFiles, reload = std::move(reload)] {
        bool changed = false;
        for (const QString &path : tomlFiles())
            if (!existed.contains(path) && !before.contains(path)) {
                QFile::remove(path);
                changed = true;
            }
        for (auto it = before.cbegin(); it != before.cend(); ++it) {
            const QString &path = it.key();
            QFile f(path);
            const QByteArray now = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
            f.close();
            if (now == it.value() && (QFileInfo::exists(path) == !it.value().isNull()))
                continue;
            changed = true;
            if (it.value().isNull())
                QFile::remove(path);
            else
                TextFile::writeAtomic(path, it.value());
        }
        if (changed)
            reload();
    });
}

} // namespace Prefs
