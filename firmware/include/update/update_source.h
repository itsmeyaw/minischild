#pragma once

#include <cstddef>
#include <string>

#include "update/manifest.h"
#include "update/update_state.h"

// The latest Release and the Device's unused app slot. Its calls block.
class UpdateSource {
 public:
  struct File {
    int status;  // the HTTP status, or -1 when the file could not be read to its end
    std::string body;
  };

  virtual ~UpdateSource() = default;
  // A small file of the latest Release, of at most this many bytes.
  virtual File fetch(const char* name, size_t most) = 0;
  // Whether signature is that of exactly these bytes, made with the key the firmware was built
  // with.
  virtual bool isSigned(const std::string& document, const std::string& signature) = 0;
  virtual size_t slotSize() = 0;
  // Downloads firmware.bin into the unused slot and, only if it has this size and SHA-256, makes
  // it what starts next. Returns Installed, Interrupted, Damaged or NotSaved.
  virtual UpdateState install(const Manifest& manifest) = 0;
};
