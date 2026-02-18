/*!*****************************************************************************
\file    Config.cpp
\author  Tarrant Mangasarian
\par     Email: tarrantmangasarian@gmail.com
\par     Solution Name: BitRaider2
\par     Project Name: Common
\date    02/17/2026

\brief
  Implementation of the Config class. Handles parsing JSON configuration
  files from disk, providing typed accessor methods, and loading line-based
  text files (symbol lists, name lists). Functions include:

  - LoadFromFile
      Opens and parses a JSON file, logging warnings on missing files and
      throwing on parse errors.

  - GetString
      Retrieves a string value by key, returning a default if not found.

  - GetInt
      Retrieves an integer value by key, returning a default if not found.

  - GetPort
      Retrieves a uint16_t port value by key, returning a default if not
      found.

  - GetJson
      Returns a const reference to the raw JSON data.

  - LoadLines
      Reads a text file, trims whitespace and carriage returns from each
      line, and returns non-empty lines as a vector of strings.
*******************************************************************************/
#include "Config.h" /* include Config header */
#include "Logger.h" /* include Logger header */
#include <fstream> /* file stream support */
#include <stdexcept> /* runtime_error support */

namespace Common { /* begin Common namespace */

// static factory: load config from JSON file
Config Config::LoadFromFile(const std::string& filename) {
  Config config; /* default-construct config */
  std::ifstream file(filename); /* open the file */
  if (!file.is_open()) { /* check if file opened */
    // warn that config file was not found
    LOG_WARNING("Config file not found: " + filename
      + ", using defaults");
    // initialize data as empty JSON object
    config.data_ = nlohmann::json::object();
    return config; /* return default config */
  }

  try { /* attempt JSON parse */
    file >> config.data_; /* parse file into JSON */
  } catch (const nlohmann::json::parse_error& e) {
    // throw descriptive error on parse failure
    throw std::runtime_error(
      "Failed to parse config file " + filename
      + ": " + e.what());
  }

  // log successful config load
  LOG_INFO("Loaded config from " + filename);
  return config; /* return populated config */
}

// retrieve a string value by key
std::string Config::GetString(
  const std::string& key,
  const std::string& defaultVal) const {
  // check key exists and is a string
  if (data_.contains(key) && data_[key].is_string()) {
    // extract and return the string value
    return data_[key].get<std::string>();
  }
  return defaultVal; /* return default value */
}

// retrieve an int value by key
int Config::GetInt(
  const std::string& key, int defaultVal) const {
  // check key exists and is numeric
  if (data_.contains(key) && data_[key].is_number()) {
    return data_[key].get<int>(); /* return int */
  }
  return defaultVal; /* return default value */
}

// retrieve a port number by key
uint16_t Config::GetPort(
  const std::string& key,
  uint16_t defaultVal) const {
  // check key exists and is numeric
  if (data_.contains(key) && data_[key].is_number()) {
    // extract and return port value
    return data_[key].get<uint16_t>();
  }
  return defaultVal; /* return default value */
}

// return const reference to raw JSON data
const nlohmann::json& Config::GetJson() const {
  return data_; /* expose internal JSON */
}

// load non-empty trimmed lines from a text file
std::vector<std::string> Config::LoadLines(
  const std::string& filename) {
  std::vector<std::string> lines; /* result vector */
  std::ifstream file(filename); /* open the file */
  if (!file.is_open()) { /* check if file opened */
    // warn that the file was not found
    LOG_WARNING("File not found: " + filename);
    return lines; /* return empty vector */
  }

  std::string line; /* buffer for each line */
  while (std::getline(file, line)) { /* read lines */
    // strip trailing whitespace and newlines
    while (!line.empty()
      && (line.back() == '\r'
        || line.back() == '\n'
        || line.back() == ' '))
      line.pop_back(); /* remove trailing char */
    // strip leading spaces
    while (!line.empty()
      && (line.front() == ' '))
      line.erase(line.begin()); /* remove leading */
    if (!line.empty()) /* skip blank lines */
      lines.push_back(line); /* store the line */
  }

  // log how many lines were loaded
  LOG_INFO("Loaded " + std::to_string(lines.size())
    + " lines from " + filename);
  return lines; /* return collected lines */
}

} // namespace Common
