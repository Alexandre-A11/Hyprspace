#include "CommandRunner.hpp"

#include <QProcess>

namespace Horizon {

CommandResult HyprctlRunner::run(const QStringList& arguments, int timeoutMs) {
    CommandResult result;
    QProcess      process;
    process.setProgram(m_program);
    process.setArguments(arguments);
    process.start(QIODevice::ReadOnly);
    if (!process.waitForStarted(timeoutMs))
        return result;
    result.started = true;
    if (!process.waitForFinished(timeoutMs)) {
        result.timedOut = true;
        process.kill();
        process.waitForFinished(500);
        return result;
    }
    result.exitCode = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
    result.stdOut   = process.readAllStandardOutput();
    result.stdErr   = process.readAllStandardError();
    return result;
}

} // namespace Horizon
