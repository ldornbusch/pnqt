#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class QLocalServer;

// Single-instance mode (Options > General, PN's "Allow multiple instances"
// off): the first instance listens on a local socket (named per user and
// config dir, so separate configs are separate instances); later starts
// send their arguments and working directory there and quit.
class SingleInstance : public QObject {
    Q_OBJECT
public:
    // `key` defaults to the user + config dir.
    explicit SingleInstance(const QString &key = QString(), QObject *parent = nullptr);
    ~SingleInstance() override;

    QString serverName() const { return m_name; }
    // Sends to a running instance; true if one took the arguments.
    bool sendToRunning(const QStringList &args, const QString &cwd, int timeoutMs = 1000) const;
    // Becomes the running instance. False if the socket cannot be created.
    bool listen();

signals:
    void received(const QStringList &args, const QString &cwd);

private:
    QString m_name;
    QLocalServer *m_server = nullptr;
};
