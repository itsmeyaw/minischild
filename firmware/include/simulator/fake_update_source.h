#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

#include "update/update_source.h"

// A made-up latest Release, for the tests and the simulator.
class FakeUpdateSource : public UpdateSource {
 public:
  std::map<std::string, File> files;  // by name; any other is not found
  std::string signature = "good";     // the one that counts as signed
  size_t slot = 6 * 1024 * 1024;
  UpdateState result = UpdateState::Installed;
  std::vector<std::string> installed;  // the versions

  void publish(const std::string& version, size_t size = 1000) {
    const std::string document = R"({"version":")" + version + R"(","size":)" +
                                 std::to_string(size) + R"(,"sha256":")" + std::string(64, 'a') +
                                 "\"}\n";
    files["manifest.json"] = {200, document};
    files["manifest.sig"] = {200, signature};
  }

  File fetch(const char* name, size_t /*most*/) override {
    const auto found = files.find(name);
    return found == files.end() ? File{404, ""} : found->second;
  }

  bool isSigned(const std::string& /*document*/, const std::string& given) override {
    return given == signature;
  }

  size_t slotSize() override { return slot; }

  UpdateState install(const Manifest& manifest) override {
    installed.push_back(manifest.version);
    return result;
  }
};
