#include "features/Tags.h"

#include "prefs/Registry.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QDir>
#include <QPointer>
#include <QTimer>
#include <QDeadlineTimer>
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
    QPointer<QProcess> running;   // the check, while it runs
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
    // Always a full path, or nothing: a bare name would also be looked up in
    // the current folder (Windows), which may be the folder of an opened file.
    const QString configured = Prefs::text(QStringLiteral("tags.ctags")).trimmed();
    if (!configured.isEmpty()) {
        const QFileInfo fi(configured);
        if (fi.isAbsolute())
            return configured;
        return QStandardPaths::findExecutable(configured);
    }
    for (const char *name : {"ctags-universal", "universal-ctags", "uctags", "ctags"}) {
        const QString p = QStandardPaths::findExecutable(QString::fromLatin1(name));
        if (!p.isEmpty())
            return p;
    }
    return {};
}

CheckNotifier *checkNotifier()
{
    static CheckNotifier n;
    return &n;
}

void resetCheck()
{
    if (check().running)
        check().running->disconnect();   // its answer is for another program
    check() = Check{};
}

QString unavailableReason()
{
    Check &c = check();
    const QString prog = program();
    if (c.program == prog && (c.done || c.running))
        return c.reason;   // known, or empty while the check runs
    if (c.running)
        c.running->disconnect();
    c = Check{prog, {}, false, {}};
    const QString notFound = tr("needs universal-ctags (not found: install the \"universal-ctags\" package, "
                                "or set the program in Options > Tools > Tags)");
    if (prog.isEmpty()) {
        c.reason = notFound;
        c.done = true;
        return c.reason;
    }
    // In the background: starting ctags can take seconds (a cold disk, a
    // network drive, a virus scanner), and the interface must not wait.
    auto *p = new QProcess(checkNotifier());
    c.running = p;
    auto answer = [p](const QString &reason) {
        Check &now = check();
        p->deleteLater();
        if (now.running != p)
            return;
        now.running = nullptr;
        now.reason = reason;
        now.done = true;
        emit checkNotifier()->checked();
    };
    QObject::connect(p, &QProcess::finished, p, [p, prog, answer] {
        const QByteArray out = p->readAllStandardOutput();
        answer(out.contains("json") ? QString()
                                    : tr("%1 is not universal-ctags with JSON output (Exuberant ctags is too old); "
                                         "install \"universal-ctags\" or set the program in Options > Tools > Tags")
                                          .arg(QDir::toNativeSeparators(prog)));
    });
    QObject::connect(p, &QProcess::errorOccurred, p, [answer, notFound](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            answer(notFound);
    });
    QTimer::singleShot(10000, p, [p] { p->kill(); });   // hangs: not usable
    p->start(prog, {QStringLiteral("--options=NONE"), QStringLiteral("--list-features")});
    return {};
}

void waitForCheck(int msecs)
{
    QDeadlineTimer deadline(msecs);
    while (check().running && !deadline.hasExpired()) {
        check().running->waitForFinished(50);
        QCoreApplication::processEvents();
    }
}

QStringList arguments(const QString &file)
{
    // No option files (it must come first): a .ctags.d in the folder the
    // editor happens to run in, say a project somebody sent, is not ours.
    return {QStringLiteral("--options=NONE"), QStringLiteral("--output-format=json"), QStringLiteral("--fields=+nKSsel"),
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

QIcon kindIcon(const QString &kind)
{
    static QHash<QString, QIcon> cache;
    if (const auto it = cache.constFind(kind); it != cache.constEnd())
        return *it;
    struct Look {
        QChar letter;
        QColor colour;
        bool round;   // functions round, types square
    };
    const QString k = kind.toLower();
    Look look{k.isEmpty() ? QLatin1Char('?') : k.at(0).toUpper(), QColor(110, 120, 135), false};
    if (k == QLatin1String("function") || k == QLatin1String("method") || k == QLatin1String("prototype")
        || k == QLatin1String("subroutine") || k == QLatin1String("procedure"))
        look = {QLatin1Char('f'), QColor(136, 72, 196), true};
    else if (k == QLatin1String("class") || k == QLatin1String("interface"))
        look = {QLatin1Char('c'), QColor(214, 120, 32), false};
    else if (k == QLatin1String("struct") || k == QLatin1String("union"))
        look = {QLatin1Char('s'), QColor(200, 140, 30), false};
    else if (k == QLatin1String("namespace") || k == QLatin1String("module") || k == QLatin1String("package"))
        look = {QLatin1Char('n'), QColor(90, 110, 140), false};
    else if (k == QLatin1String("member") || k == QLatin1String("field") || k == QLatin1String("property"))
        look = {QLatin1Char('m'), QColor(40, 130, 170), true};
    else if (k == QLatin1String("variable") || k == QLatin1String("local") || k == QLatin1String("externvar"))
        look = {QLatin1Char('v'), QColor(40, 150, 90), true};
    else if (k == QLatin1String("enum"))
        look = {QLatin1Char('e'), QColor(190, 150, 20), false};
    else if (k == QLatin1String("enumerator") || k == QLatin1String("constant"))
        look = {QLatin1Char('k'), QColor(170, 130, 20), true};
    else if (k == QLatin1String("macro") || k == QLatin1String("define"))
        look = {QLatin1Char('#'), QColor(150, 90, 70), false};
    else if (k == QLatin1String("typedef") || k == QLatin1String("type") || k == QLatin1String("alias"))
        look = {QLatin1Char('t'), QColor(70, 120, 200), false};
    const qreal dpr = qMax<qreal>(1.0, qApp ? qApp->devicePixelRatio() : 1.0);
    QPixmap pm(QSize(16, 16) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(look.colour);
    const QRectF r(1.5, 1.5, 13, 13);
    if (look.round)
        p.drawEllipse(r);
    else
        p.drawRoundedRect(r, 2.5, 2.5);
    QFont f = p.font();
    f.setPixelSize(10);
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(r, Qt::AlignCenter, look.letter);
    p.end();
    return cache.insert(kind, QIcon(pm)).value();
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
