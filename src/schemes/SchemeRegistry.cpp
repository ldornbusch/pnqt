#include "schemes/SchemeRegistry.h"
#include "schemes/FileAssoc.h"

#include "settings/Settings.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QFileSystemWatcher>
#include <QTimer>

#include <algorithm>

SchemeRegistry &SchemeRegistry::instance()
{
    static SchemeRegistry registry;
    return registry;
}

SchemeRegistry::SchemeRegistry()
{
    m_plainText.name = QStringLiteral("text");
    m_plainText.title = QStringLiteral("Plain Text");
    m_plainText.lexer = QStringLiteral("null");
}

void SchemeRegistry::load(const QString &builtinSchemes, const QString &builtinThemes)
{
    m_builtinSchemes = builtinSchemes;
    m_builtinThemes = builtinThemes;
    m_schemes.clear();
    m_themes.clear();
    m_errors.clear();

    loadDir(builtinSchemes, false);
    loadDir(builtinThemes, true);
    loadDir(Settings::userSchemesDir(), false);
    loadDir(Settings::userThemesDir(), true);

    for (const QString &e : std::as_const(m_errors))
        qWarning().noquote() << "pnqt:" << e;
    updateWatches();
}

void SchemeRegistry::reload()
{
    if (m_builtinSchemes.isEmpty())
        load();
    else
        load(m_builtinSchemes, m_builtinThemes);
    if (m_reloadTimer)
        m_reloadTimer->stop();   // a pending watcher reload would only repeat this
    emit reloaded();
}

void SchemeRegistry::loadDir(const QString &dirPath, bool isTheme)
{
    QDir dir(dirPath);
    const QStringList files = dir.entryList({QStringLiteral("*.toml")}, QDir::Files, QDir::Name);
    for (const QString &fileName : files) {
        const QString path = dir.filePath(fileName);
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) {
            m_errors << QStringLiteral("%1: %2").arg(path, f.errorString());
            continue;
        }
        const QByteArray data = f.readAll();
        const QString baseName = QFileInfo(fileName).completeBaseName();
        QString error;
        if (isTheme) {
            auto t = std::make_unique<Theme>();
            if (!Theme::parse(data, baseName, t.get(), &error)) {
                m_errors << QStringLiteral("%1: %2").arg(path, error);
                continue;
            }
            t->sourcePath = path;
            auto same = [&](const auto &o) { return o->name == t->name; };
            m_themes.erase(std::remove_if(m_themes.begin(), m_themes.end(), same), m_themes.end());
            m_themes.push_back(std::move(t));
        } else {
            auto s = std::make_unique<Scheme>();
            if (!Scheme::parse(data, baseName, s.get(), &error)) {
                m_errors << QStringLiteral("%1: %2").arg(path, error);
                continue;
            }
            s->sourcePath = path;
            auto same = [&](const auto &o) { return o->name == s->name; };
            m_schemes.erase(std::remove_if(m_schemes.begin(), m_schemes.end(), same), m_schemes.end());
            m_schemes.push_back(std::move(s));
        }
    }
}

const Scheme *SchemeRegistry::schemeForFile(const QString &path) const
{
    // Options > Files > File Types first (PN).
    const QString user = FileAssoc::schemeForFile(path);
    if (!user.isEmpty())
        if (const Scheme *s = scheme(user))
            return s;
    const QFileInfo fi(path);
    const QString fileName = fi.fileName().toLower();
    for (const auto &s : m_schemes)
        if (s->filenames.contains(fileName))
            return s.get();

    // Longest matching extension wins, so "tar.gz"-style entries beat "gz".
    const Scheme *best = nullptr;
    int bestLen = 0;
    for (const auto &s : m_schemes) {
        for (const QString &ext : s->extensions) {
            if (ext.size() > bestLen && fileName.endsWith(QLatin1Char('.') + ext)) {
                best = s.get();
                bestLen = int(ext.size());
            }
        }
    }
    if (best)
        return best;
    // Rotated logs (app.log.1) and anything else in a log folder (/var/log).
    static const QRegularExpression rotated(QStringLiteral("\\.log\\.\\d+$"));
    const QString dir = fi.absoluteDir().dirName().toLower();
    if (rotated.match(fileName).hasMatch() || dir == QLatin1String("log") || dir == QLatin1String("logs"))
        if (const Scheme *log = scheme(QStringLiteral("log")))
            return log;
    return plainText();
}

const Scheme *SchemeRegistry::scheme(const QString &name) const
{
    for (const auto &s : m_schemes)
        if (s->name == name)
            return s.get();
    return name == m_plainText.name ? &m_plainText : nullptr;
}

const Scheme *SchemeRegistry::plainText() const
{
    // A text.toml (built-in or user) takes precedence over the fallback.
    for (const auto &s : m_schemes)
        if (s->name == m_plainText.name)
            return s.get();
    return &m_plainText;
}

std::vector<const Scheme *> SchemeRegistry::schemes() const
{
    std::vector<const Scheme *> out;
    for (const auto &s : m_schemes)
        out.push_back(s.get());
    if (plainText() == &m_plainText)
        out.push_back(&m_plainText);
    std::sort(out.begin(), out.end(), [](const Scheme *a, const Scheme *b) {
        return a->title.compare(b->title, Qt::CaseInsensitive) < 0;
    });
    return out;
}

const Theme *SchemeRegistry::theme(const QString &name) const
{
    for (const auto &t : m_themes)
        if (t->name == name)
            return t.get();
    return nullptr;
}

QStringList SchemeRegistry::themeNames() const
{
    QStringList out;
    for (const auto &t : m_themes)
        out << t->name;
    return out;
}

void SchemeRegistry::setWatchUserFiles(bool on)
{
    if (on && !m_watcher) {
        m_watcher = new QFileSystemWatcher(this);
        m_reloadTimer = new QTimer(this);
        m_reloadTimer->setSingleShot(true);
        m_reloadTimer->setInterval(200);   // editors save in several steps
        connect(m_reloadTimer, &QTimer::timeout, this, [this] {
            reload();
        });
        connect(m_watcher, &QFileSystemWatcher::directoryChanged, m_reloadTimer,
                qOverload<>(&QTimer::start));
        connect(m_watcher, &QFileSystemWatcher::fileChanged, m_reloadTimer,
                qOverload<>(&QTimer::start));
        updateWatches();
    } else if (!on && m_watcher) {
        delete m_watcher;
        m_watcher = nullptr;
        delete m_reloadTimer;
        m_reloadTimer = nullptr;
    }
}

void SchemeRegistry::updateWatches()
{
    if (!m_watcher)
        return;
    if (!m_watcher->files().isEmpty())
        m_watcher->removePaths(m_watcher->files());
    if (!m_watcher->directories().isEmpty())
        m_watcher->removePaths(m_watcher->directories());

    QStringList paths;
    for (const QString &dirPath : {Settings::userSchemesDir(), Settings::userThemesDir()}) {
        QDir().mkpath(dirPath);
        paths << dirPath;
        QDir dir(dirPath);
        for (const QString &f : dir.entryList({QStringLiteral("*.toml")}, QDir::Files))
            paths << dir.filePath(f);
    }
    m_watcher->addPaths(paths);
}
