#include "app/SingleInstance.h"

#include "settings/Settings.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QFileInfo>
#include <QStandardPaths>
#include <QLocalServer>
#include <QLocalSocket>

namespace {

constexpr quint32 kMagic = 0x506e5174;   // "PnQt"

QString defaultKey()
{
    QString user = qEnvironmentVariable("USER");
    if (user.isEmpty())
        user = qEnvironmentVariable("USERNAME");
    return user + QLatin1Char('|') + Settings::configDir();
}

} // namespace

SingleInstance::SingleInstance(const QString &key, QObject *parent) : QObject(parent)
{
    const QByteArray hash =
        QCryptographicHash::hash((key.isEmpty() ? defaultKey() : key).toUtf8(), QCryptographicHash::Sha1).toHex().left(16);
    m_name = QStringLiteral("pnqt-") + QString::fromLatin1(hash);
#ifdef Q_OS_UNIX
    // In the user's own runtime folder (/run/user/<id>, private to the
    // user), not in the shared temp folder, where another user could
    // listen under our name first. Without such a folder: the config folder.
    QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (dir.isEmpty() || !QFileInfo(dir).isWritable())
        dir = Settings::configDir();
    m_name = dir + QLatin1Char('/') + m_name;
#endif
}

SingleInstance::~SingleInstance()
{
    if (m_server)
        m_server->close();
}

bool SingleInstance::sendToRunning(const QStringList &args, const QString &cwd, int timeoutMs) const
{
    QLocalSocket socket;
    socket.connectToServer(m_name);
    if (!socket.waitForConnected(timeoutMs))
        return false;
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    out << kMagic << cwd << args;
    QDataStream frame(&socket);
    frame << data;
    if (!socket.waitForBytesWritten(timeoutMs))
        return false;
    // Wait for the acknowledgement so the caller only quits when the
    // files are on their way.
    if (!socket.waitForReadyRead(timeoutMs))
        return false;
    return socket.read(1) == "k";
}

bool SingleInstance::listen()
{
    if (m_server)
        return true;
    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server->listen(m_name)) {
        // A stale socket file after a crash (Unix) is removed, but only
        // when really nobody answers there: a running instance keeps its
        // name.
        QLocalSocket probe;
        probe.connectToServer(m_name);
        const bool alive = probe.waitForConnected(500);
        probe.abort();
        if (!alive)
            QLocalServer::removeServer(m_name);
        if (alive || !m_server->listen(m_name)) {
            delete m_server;
            m_server = nullptr;
            return false;
        }
    }
    connect(m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket *s = m_server->nextPendingConnection()) {
            connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
            connect(s, &QLocalSocket::readyRead, this, [this, s] {
                QDataStream frame(s);
                frame.startTransaction();
                QByteArray data;
                frame >> data;
                if (!frame.commitTransaction())
                    return;   // wait for the rest
                QDataStream in(data);
                quint32 magic = 0;
                QString cwd;
                QStringList args;
                in >> magic >> cwd >> args;
                s->write("k");
                s->flush();
                if (magic == kMagic && in.status() == QDataStream::Ok)
                    emit received(args, cwd);
            });
        }
    });
    return true;
}
