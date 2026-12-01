#pragma once

#include <QString>

// Records a fatal error (for example an access violation) in the log file before the process
// dies. Without it a Windows GUI program that crashes at startup disappears without a trace.
namespace CrashLog {

void install(const QString &logFilePath);

} // namespace CrashLog
