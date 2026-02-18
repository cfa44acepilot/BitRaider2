/*!*****************************************************************************
\file    Logger.h
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Common
\date    02/17/2026

\brief
  Thread-safe singleton logger with configurable log levels and timestamped
  console output. Provides convenience macros for all log levels. Functions
  include:

  - Instance
      Returns the singleton Logger instance.

  - Debug
      Logs a message at DEBUG level.

  - Info
      Logs a message at INFO level.

  - Warning
      Logs a message at WARNING level.

  - Error
      Logs a message at ERROR level.

  - SetMinLevel
      Sets the minimum log level threshold; messages below this level are
      suppressed.
*******************************************************************************/
#pragma once /* include guard */

#include <string> /* std::string support */
#include <mutex> /* std::mutex support */
#include <sstream> /* std::stringstream support */

namespace Common { /* logger namespace */

// log severity enumeration
enum class LogLevel {
  DEBUG, /* verbose debug output */
  INFO, /* informational messages */
  WARNING, /* warning messages */
  ERROR_LEVEL /* error messages */
}; /* end LogLevel */

class Logger { /* singleton logger class */
public: /* public interface */
  // returns the singleton instance
  static Logger& Instance();

  // logs a message at DEBUG level
  void Debug(const std::string& message);
  // logs a message at INFO level
  void Info(const std::string& message);
  // logs a message at WARNING level
  void Warning(const std::string& message);
  // logs a message at ERROR level
  void Error(const std::string& message);

  // sets the minimum log level threshold
  void SetMinLevel(LogLevel level);

private: /* private members */
  Logger() = default; /* default ctor */
  // prevent copying
  Logger(const Logger&) = delete;
  // prevent copy assignment
  Logger& operator=(const Logger&) = delete;

  // logs at specified level
  void Log(LogLevel level, const std::string& message);
  // returns current timestamp string
  std::string GetTimestamp() const;
  // converts level to display string
  std::string LevelToString(LogLevel level) const;

  std::mutex mutex_; /* thread safety lock */
  // default minimum log level
  LogLevel minLevel_ = LogLevel::DEBUG;
}; /* end Logger */

// convenience macro for debug logging
#define LOG_DEBUG(msg) \
  Common::Logger::Instance().Debug(msg)
// convenience macro for info logging
#define LOG_INFO(msg) \
  Common::Logger::Instance().Info(msg)
// convenience macro for warning logging
#define LOG_WARNING(msg) \
  Common::Logger::Instance().Warning(msg)
// convenience macro for error logging
#define LOG_ERROR(msg) \
  Common::Logger::Instance().Error(msg)

} // namespace Common
