#pragma once

#include <QStringList>

class QSettings;

// PN's most-recently-used list (File > Recent Files): newest first, no
// duplicates, limited size (PN default 4, max 50).
class RecentFiles {
public:
    explicit RecentFiles(int maxSize = 4) : m_max(maxSize) {}

    void add(const QString &path);
    void remove(const QString &path);
    void clear() { m_files.clear(); }
    void setMaxSize(int n);

    const QStringList &files() const { return m_files; }
    int maxSize() const { return m_max; }

    void load(QSettings &ini, const QString &key);
    void save(QSettings &ini, const QString &key) const;

private:
    QStringList m_files;
    int m_max;
};
