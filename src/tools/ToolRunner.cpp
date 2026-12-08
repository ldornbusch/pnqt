#include "tools/ToolRunner.h"

#include "tools/Output.h"

#include <QDir>
#include <QTimer>

ToolRun::ToolRun(const Spec &spec, QObject *parent) : QObject(parent), m_spec(spec)
{
    const bool filter = m_spec.tool.has(Tools::IsTextFilter);
    // A text filter keeps standard output apart (it replaces the text);
    // its errors still go to the output.
    m_process.setProcessChannelMode(filter ? QProcess::SeparateChannels : QProcess::MergedChannels);
    if (!m_spec.folder.isEmpty())
        m_process.setWorkingDirectory(m_spec.folder);
    connect(&m_process, &QProcess::readyReadStandardOutput, this, &ToolRun::readOutput);
    connect(&m_process, &QProcess::readyReadStandardError, this, &ToolRun::readOutput);
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        readOutput();
        done(code, status == QProcess::NormalExit && !m_stopping);
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        if (m_spec.output)
            m_spec.output->appendInfo(QStringLiteral("> ") + tr("Failed to create process: %1").arg(m_process.errorString()));
        done(-1, false);
    });
}

ToolRun::~ToolRun()
{
    if (m_process.state() != QProcess::NotRunning) {
        // Nobody hears of this end: whoever listens (the main window that
        // owns the run) may be half gone already.
        m_process.disconnect(this);
        blockSignals(true);
        m_process.kill();
        m_process.waitForFinished(1000);
    }
}

bool ToolRun::prepare(const Tools::Tool &tool, const Tools::Context &ctx, Spec *spec, QStringList *unknown)
{
    const bool slashes = tool.has(Tools::ReverseSlashes);
    QString command, folder;
    if (!Tools::expand(tool.command, ctx, slashes, &command, unknown)
        || !Tools::expand(tool.folder, ctx, slashes, &folder, unknown))
        return false;
    // The parameters are split into arguments first and the variables put
    // in afterwards: a file name, the word at the caret or a project
    // property with spaces or quotes in it stays one argument, whatever it
    // contains. Only what the user types when asked (%?) is a piece of
    // command line itself and is split again.
    QStringList arguments;
    for (const QString &piece : Tools::splitArguments(tool.params)) {
        QString value;
        if (!Tools::expand(piece, ctx, slashes, &value, unknown))
            return false;
        if (piece == QLatin1String("%?"))
            arguments += Tools::splitArguments(value);
        else if (!value.isEmpty() || piece.isEmpty())
            arguments << value;   // a variable without a value is no argument
    }
    spec->tool = tool;
    spec->program = command.trimmed();
    spec->arguments = arguments;
    spec->folder = folder.trimmed();
    // For the Output pane: as one would type it.
    QStringList shown{QStringLiteral("\"%1\"").arg(spec->program)};
    for (const QString &a : arguments)
        shown << (a.isEmpty() || a.contains(QLatin1Char(' ')) ? QStringLiteral("\"%1\"").arg(a) : a);
    spec->commandLine = shown.join(QLatin1Char(' '));
    return true;
}

void ToolRun::start()
{
    m_time.start();
    const bool filter = m_spec.tool.has(Tools::IsTextFilter);
    if (m_spec.output && !filter)
        m_spec.output->appendInfo(QStringLiteral("> ") + m_spec.commandLine);
    if (m_spec.program.isEmpty()) {
        if (m_spec.output)
            m_spec.output->appendInfo(QStringLiteral("> ") + tr("Failed to create process: the tool has no command"));
        QTimer::singleShot(0, this, [this] { done(-1, false); });
        return;
    }
    m_process.start(m_spec.program, m_spec.arguments);
    if (m_spec.tool.has(Tools::WantStdin) && !m_spec.input.isEmpty())
        m_process.write(m_spec.input);
    m_process.closeWriteChannel();
}

void ToolRun::stop()
{
    if (m_process.state() == QProcess::NotRunning)
        return;
    m_stopping = true;
    if (m_spec.output)
        m_spec.output->appendInfo(QStringLiteral("> ") + tr("Forcefully terminating process..."));
    m_process.terminate();
    QTimer::singleShot(500, this, [this] {
        if (m_process.state() != QProcess::NotRunning)
            m_process.kill();
    });
}

void ToolRun::readOutput()
{
    const bool filter = m_spec.tool.has(Tools::IsTextFilter);
    if (filter)
        m_stdout += m_process.readAllStandardOutput();
    const QByteArray bytes = filter ? m_process.readAllStandardError() : m_process.readAll();
    if (bytes.isEmpty() || !m_spec.output)
        return;
    const QString pattern = m_spec.tool.has(Tools::CustomParser) ? m_spec.tool.parsePattern : QString();
    QString base = m_spec.folder;
    if (base.isEmpty())
        base = QDir::currentPath();
    m_spec.output->append(QString::fromLocal8Bit(bytes), pattern, base);
}

void ToolRun::done(int exitCode, bool ok)
{
    if (m_finished)
        return;
    m_finished = true;
    if (m_spec.output && !m_spec.tool.has(Tools::IsTextFilter)) {
        const qint64 secs = m_time.elapsed() / 1000;
        m_spec.output->appendInfo(QStringLiteral("> ") + tr("Process Exit Code: %1").arg(exitCode));
        m_spec.output->appendInfo(QStringLiteral("> ")
                                  + tr("Time Taken: %1:%2")
                                        .arg(secs / 60, 2, 10, QLatin1Char('0'))
                                        .arg(secs % 60, 2, 10, QLatin1Char('0')));
    }
    emit finished(exitCode, ok);
}
