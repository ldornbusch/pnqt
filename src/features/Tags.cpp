#include "features/Tags.h"

#include "prefs/Registry.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

namespace Tags {

namespace {

QString tr(const char *s) { return QCoreApplication::translate("Tags", s); }

struct Check {
    QString program;
    QString reason;
    bool done = false;
};

Check &check()
{
    static Check c;
    return c;
}

// One folder for the buffer copies of this process.
QString tempDir()
{
    static QTemporaryDir dir(QDir::tempPath() + QStringLiteral("/pnqt-tags-XXXXXX"));
    return dir.path();
}

} // namespace

QString program()
{
    const QString configured = Prefs::text(QStringLiteral("tags.ctags")).trimmed();
    if (!configured.isEmpty())
        return configured;
    for (const char *name : {"ctags-universal", "universal-ctags", "uctags", "ctags"}) {
        const QString p = QStandardPaths::findExecutable(QString::fromLatin1(name));
        if (!p.isEmpty())
            return p;
    }
    return QStringLiteral("ctags");
}

void resetCheck()
{
    check() = Check{};
}

QString unavailableReason()
{
    Check &c = check();
    const QString prog = program();
    if (c.done && c.program == prog)
        return c.reason;
    c = Check{prog, {}, true};
    QProcess p;
    p.start(prog, {QStringLiteral("--list-features")});
    if (!p.waitForStarted(3000)) {
        c.reason = tr("needs universal-ctags (not found: install the \"universal-ctags\" package, "
                      "or set the program in Options > Tools > Tags)");
        return c.reason;
    }
    p.waitForFinished(5000);
    const QByteArray out = p.readAllStandardOutput();
    if (!out.contains("json"))
        c.reason = tr("%1 is not universal-ctags with JSON output (Exuberant ctags is too old); "
                      "install \"universal-ctags\" or set the program in Options > Tools > Tags")
                       .arg(QDir::toNativeSeparators(prog));
    return c.reason;
}

QStringList arguments(const QString &file)
{
    return {QStringLiteral("--output-format=json"), QStringLiteral("--fields=+nKSsel"),
            QStringLiteral("--sort=no"), QStringLiteral("-f"), QStringLiteral("-"), file};
}

QVector<Tag> parseJson(const QByteArray &out, const QString &file)
{
    QVector<Tag> tags;
    for (const QByteArray &line : out.split('\n')) {
        if (line.isEmpty() || line[0] != '{')
            continue;
        const QJsonObject o = QJsonDocument::fromJson(line).object();
        if (o.value(QLatin1String("_type")).toString() != QLatin1String("tag"))
            continue;
        Tag t;
        t.name = o.value(QLatin1String("name")).toString();
        t.kind = o.value(QLatin1String("kind")).toString();
        t.scope = o.value(QLatin1String("scope")).toString();
        t.scopeKind = o.value(QLatin1String("scopeKind")).toString();
        t.signature = o.value(QLatin1String("signature")).toString();
        t.typeRef = o.value(QLatin1String("typeref")).toString();
        t.language = o.value(QLatin1String("language")).toString();
        t.line = o.value(QLatin1String("line")).toInt();
        t.end = o.value(QLatin1String("end")).toInt();
        t.file = file;
        if (!t.name.isEmpty() && t.line > 0)
            tags << t;
    }
    return tags;
}

QString qualifiedName(const Tag &t)
{
    if (t.scope.isEmpty())
        return t.name;
    static const QStringList colons = {QStringLiteral("C"), QStringLiteral("C++"), QStringLiteral("CUDA"),
                                       QStringLiteral("PHP"), QStringLiteral("Ruby"), QStringLiteral("Perl"),
                                       QStringLiteral("Rust")};
    const QString sep = colons.contains(t.language) ? QStringLiteral("::") : QStringLiteral(".");
    return t.scope + sep + t.name;
}

QString displayText(const Tag &t)
{
    return t.signature.isEmpty() ? t.name : t.name + t.signature;
}

// ---- Manager

Manager::Manager(QObject *parent) : QObject(parent) {}

Manager::~Manager()
{
    for (Job &j : m_jobs) {
        if (j.process) {
            j.process->disconnect(this);
            j.process->kill();
            j.process->waitForFinished(1000);
        }
        if (!j.tempPath.isEmpty())
            QFile::remove(j.tempPath);
    }
}

bool Manager::isRunning(QObject *key) const
{
    auto it = m_jobs.constFind(key);
    return it != m_jobs.cend() && it->process;
}

void Manager::update(QObject *key, const QByteArray &text, const QString &path, const QString &suffix)
{
    if (!key)
        return;
    if (!m_cache.contains(key) && !m_jobs.contains(key))
        connect(key, &QObject::destroyed, this, [this, key] {
            m_cache.remove(key);
            auto it = m_jobs.find(key);
            if (it != m_jobs.end()) {
                if (it->process) {
                    it->process->disconnect(this);
                    it->process->kill();
                    it->process->deleteLater();
                }
                if (!it->tempPath.isEmpty())
                    QFile::remove(it->tempPath);
                m_jobs.erase(it);
            }
        });
    Job &job = m_jobs[key];
    if (job.process) {
        job.queued = true;
        job.queuedText = text;
        job.queuedPath = path;
        job.queuedSuffix = suffix;
        return;
    }
    start(key, text, path, suffix);
}

void Manager::start(QObject *key, const QByteArray &text, const QString &path, const QString &suffix)
{
    Job &job = m_jobs[key];
    if (!unavailableReason().isEmpty()) {
        emit failed(key, unavailableReason());
        return;
    }
    // ctags picks the language from the file name: keep the real name.
    QString name = path.isEmpty() ? QStringLiteral("untitled") : QFileInfo(path).fileName();
    if (path.isEmpty() && !suffix.isEmpty())
        name += QLatin1Char('.') + suffix;
    const QString dir = tempDir() + QLatin1Char('/') + QString::number(quintptr(key), 16);
    QDir().mkpath(dir);
    job.tempPath = dir + QLatin1Char('/') + name;
    job.path = path;
    QFile f(job.tempPath);
    if (!f.open(QIODevice::WriteOnly)) {
        emit failed(key, tr("cannot write %1").arg(job.tempPath));
        return;
    }
    f.write(text);
    f.close();

    auto *p = new QProcess(this);
    job.process = p;
    p->setProgram(program());
    p->setArguments(arguments(job.tempPath));
    connect(p, &QProcess::finished, this, [this, key] { finished(key); });
    connect(p, &QProcess::errorOccurred, this, [this, key](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            finished(key);
    });
    p->start();
}

void Manager::finished(QObject *key)
{
    auto it = m_jobs.find(key);
    if (it == m_jobs.end() || !it->process)
        return;
    QProcess *p = it->process;
    it->process = nullptr;
    p->deleteLater();
    if (p->error() == QProcess::FailedToStart) {
        resetCheck();
        emit failed(key, unavailableReason().isEmpty() ? p->errorString() : unavailableReason());
    } else {
        m_cache[key] = parseJson(p->readAllStandardOutput(), it->path);
        emit updated(key);
    }
    if (it->queued) {
        it->queued = false;
        const QByteArray text = std::move(it->queuedText);
        start(key, text, it->queuedPath, it->queuedSuffix);
    }
}

bool Manager::waitFor(QObject *key, int msecs)
{
    for (int i = 0; i < 50 && isRunning(key); ++i) {
        QPointer<QProcess> p = m_jobs.value(key).process;
        if (p)
            p->waitForFinished(msecs / 50 + 1);
        QCoreApplication::processEvents();
    }
    QCoreApplication::processEvents();
    return !isRunning(key);
}

} // namespace Tags
