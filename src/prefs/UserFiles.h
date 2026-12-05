#pragma once

#include "editor/TextFile.h"

#include <QDialog>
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
// again, then `reload` is called once.
inline void restoreFilesOnCancel(QDialog *dialog, const QStringList &paths, std::function<void()> reload)
{
    QHash<QString, QByteArray> before;   // null: there was no file
    for (const QString &path : paths) {
        QFile f(path);
        before.insert(path, f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray());
    }
    QObject::connect(dialog, &QDialog::rejected, dialog, [before, reload = std::move(reload)] {
        bool changed = false;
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
