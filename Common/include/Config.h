/*!*****************************************************************************
\file    Config.h
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Common
\date    02/17/2026

\brief
  Configuration loader for JSON-based config files and line-based data files.
  Provides typed accessors for common configuration values. Functions include:

  - LoadFromFile
      Parses a JSON config file from disk and returns a Config object.

  - GetString
      Retrieves a string value from the config by key with a default fallback.

  - GetInt
      Retrieves an integer value from the config by key with a default fallback.

  - GetPort
      Retrieves a uint16_t port number from the config by key with a default
      fallback.

  - GetJson
      Returns a const reference to the underlying nlohmann::json object for
      direct access.

  - LoadLines
      Reads a text file line-by-line, trims whitespace, and returns a vector
      of non-empty strings.
*******************************************************************************/
#pragma once                        /* include guard */

#include <string>                   /* std::string */
#include <vector>                   /* std::vector */
#include <nlohmann/json.hpp>        /* nlohmann::json */

namespace Common {                  /* Common namespace */

class Config {                      /* config loader */
public:                             /* public interface */
  // parses JSON config from disk
  static Config LoadFromFile(
    const std::string& filename);   /* path to config */

  // retrieves string value by key
  std::string GetString(
    const std::string& key,         /* lookup key */
    const std::string& defaultVal = "") const; /* fallback */
  // retrieves int value by key
  int GetInt(const std::string& key,
    int defaultVal = 0) const;      /* fallback */
  // retrieves port number by key
  uint16_t GetPort(
    const std::string& key,         /* lookup key */
    uint16_t defaultVal = 0) const; /* fallback */

  // returns underlying json object
  const nlohmann::json& GetJson() const;

  // reads lines from a text file
  static std::vector<std::string> LoadLines(
    const std::string& filename);   /* path to file */

private:                            /* private members */
  nlohmann::json data_;             /* parsed JSON data */
};                                  /* end class Config */

} // namespace Common
