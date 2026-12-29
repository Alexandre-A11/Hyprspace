#pragma once

#include <QByteArray>
#include <QStringList>

namespace Horizon {

struct CommandResult {
    bool       started  = false;
    bool       timedOut = false;
    int        exitCode = -1;
    QByteArray stdOut;
    QByteArray stdErr;

    bool succeeded() const { return started && !timedOut && exitCode == 0; }
};

// Runs hyprctl with an argument array (never through a shell). Implementations must
// be callable from a worker thread.
class ICommandRunner {
  public:
    virtual ~ICommandRunner()                                                  = default;
    virtual CommandResult run(const QStringList& arguments, int timeoutMs) = 0;
};

class HyprctlRunner final : public ICommandRunner {
  public:
    explicit HyprctlRunner(QString program = QStringLiteral("hyprctl")) : m_program(std::move(program)) {}
    CommandResult run(const QStringList& arguments, int timeoutMs) override;

  private:
    QString m_program;
};

} // namespace Horizon
