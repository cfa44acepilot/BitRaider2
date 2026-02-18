/*!*****************************************************************************
\file    Logger.cpp
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Common
\date    02/17/2026

\brief
  Implementation of the thread-safe singleton Logger. Outputs timestamped,
  level-tagged messages to stdout with millisecond precision. Functions
  include:

  - Instance
      Returns the static singleton Logger instance.

  - Debug
      Delegates to Log with DEBUG level.

  - Info
      Delegates to Log with INFO level.

  - Warning
      Delegates to Log with WARNING level.

  - Error
      Delegates to Log with ERROR_LEVEL level.

  - SetMinLevel
      Thread-safely updates the minimum log level threshold.

  - Log
      Core logging method that checks level threshold, acquires the mutex,
      and writes formatted output to stdout.

  - GetTimestamp
      Generates a timestamp string in YYYY-MM-DD HH:MM:SS.mmm format.

  - LevelToString
      Converts a LogLevel enum to its human-readable string.
*******************************************************************************/
#include "Logger.h" /* include Logger header */
#include <iostream> /* include iostream */
#include <iomanip> /* include iomanip */
#include <chrono> /* include chrono */

namespace Common { /* open Common namespace */

// return singleton Logger instance
Logger& Logger::Instance() {
  static Logger instance; /* create static instance */
  return instance; /* return the instance */
} /* end Instance */

// log message at DEBUG level
void Logger::Debug(const std::string& message) {
  Log(LogLevel::DEBUG, message); /* delegate to Log */
} /* end Debug */

// log message at INFO level
void Logger::Info(const std::string& message) {
  Log(LogLevel::INFO, message); /* delegate to Log */
} /* end Info */

// log message at WARNING level
void Logger::Warning(const std::string& message) {
  Log(LogLevel::WARNING, message); /* delegate to Log */
} /* end Warning */

// log message at ERROR level
void Logger::Error(const std::string& message) {
  // delegate to Log with ERROR_LEVEL
  Log(LogLevel::ERROR_LEVEL, message);
} /* end Error */

// set minimum log level with thread safety
void Logger::SetMinLevel(LogLevel level) {
  // lock mutex for thread safety
  std::lock_guard<std::mutex> lock(mutex_);
  minLevel_ = level; /* update minimum level */
} /* end SetMinLevel */

// core logging method with level check and output
void Logger::Log(
  LogLevel level, const std::string& message) {
  if (level < minLevel_) return; /* skip if below min */

  // lock mutex for thread-safe output
  std::lock_guard<std::mutex> lock(mutex_);
  // write timestamp, level, and message to stdout
  std::cout << "[" << GetTimestamp() << "] "
    << LevelToString(level) << ": "
    << message << std::endl;
} /* end Log */

// generate formatted timestamp string
std::string Logger::GetTimestamp() const {
  // get current time point
  auto now = std::chrono::system_clock::now();
  // convert to time_t
  auto time = std::chrono::system_clock::to_time_t(now);
  // extract milliseconds component
  auto ms = std::chrono::duration_cast<
    std::chrono::milliseconds>(
    now.time_since_epoch()) % 1000;

  struct tm tmBuf; /* time struct buffer */
  // convert to local time safely
  localtime_s(&tmBuf, &time);

  std::ostringstream oss; /* output string stream */
  // format date, time, and milliseconds
  oss << std::put_time(&tmBuf, "%Y-%m-%d %H:%M:%S")
    << "." << std::setfill('0') << std::setw(3)
    << ms.count();
  return oss.str(); /* return formatted string */
} /* end GetTimestamp */

// convert LogLevel enum to readable string
std::string Logger::LevelToString(LogLevel level) const {
  switch (level) { /* check level value */
    // handle DEBUG level
    case LogLevel::DEBUG:       return "DEBUG";
    // handle INFO level
    case LogLevel::INFO:        return "INFO";
    // handle WARNING level
    case LogLevel::WARNING:     return "WARNING";
    // handle ERROR_LEVEL
    case LogLevel::ERROR_LEVEL: return "ERROR";
    // handle unknown level
    default:                    return "UNKNOWN";
  } /* end switch */
} /* end LevelToString */

} // namespace Common
