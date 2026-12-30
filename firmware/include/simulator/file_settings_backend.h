#pragma once

#include <cstdio>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <utility>

#include "settings/settings_store.h"

// Keeps the settings document of the simulator in a file.
class FileSettingsBackend : public SettingsBackend {
 public:
  explicit FileSettingsBackend(std::string path) : path_(std::move(path)) {}

  std::optional<std::string> read() override {
    std::ifstream file(path_);
    if (!file) return std::nullopt;
    return std::string(std::istreambuf_iterator<char>(file), {});
  }

  // Writes beside the file and renames, so that a failed write leaves the old document.
  bool write(const std::string& document) override {
    const std::string written = path_ + ".new";
    std::ofstream file(written);
    file << document;
    file.close();
    return file && std::rename(written.c_str(), path_.c_str()) == 0;
  }

 private:
  std::string path_;
};
