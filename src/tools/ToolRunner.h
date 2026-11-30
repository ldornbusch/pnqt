#pragma once

#include "tools/Tool.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QProcess>

class OutputView;

// Runs one user tool: QProcess with the expanded command line, output
// streamed into an OutputView (PN format: "> "cmd" params" first, exit code
// and time taken last). A text filter's standard output is collected
// instead and handed back in finished().
class ToolRun : public QObject {
    Q_OBJECT
public:
    struct Spec {
        Tools::Tool tool;
        QString program;        // expanded command
        QStringList arguments;  // expanded parameters, split like a shell
        QString commandLine;    // for the header line
        QString folder;         // working folder (expanded), may be empty
        QByteArray input;       // standard input (WantStdin)
        QPointer<OutputView> output;   // null: output is discarded
    };

    explicit ToolRun(const Spec &spec, QObject *parent = nullptr);
    ~ToolRun() override;

    const Spec &spec() const { return m_spec; }
    void start();
    // Stop Tools: terminate, then kill after 500 ms (PN).
    void stop();
    bool isRunning() const { return m_process.state() != QProcess::NotRunning; }
    QByteArray standardOutput() const { return m_stdout; }   // text filters

    // Builds the spec from a tool and the context; false if %? was cancelled.
    static bool prepare(const Tools::Tool &tool, const Tools::Context &ctx, Spec *spec, QStringList *unknown);

signals:
    void finished(int exitCode, bool ok);   // ok: started and exited normally

private:
    void readOutput();
    void done(int exitCode, bool ok);

    Spec m_spec;
    QProcess m_process;
    QElapsedTimer m_time;
    QByteArray m_stdout;
    bool m_stopping = false;
    bool m_finished = false;
};
