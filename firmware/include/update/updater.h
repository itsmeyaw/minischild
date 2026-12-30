#pragma once

#include <cstdint>
#include <ctime>
#include <optional>
#include <string>
#include <utility>

#include "update/manifest.h"
#include "update/update_schedule.h"
#include "update/update_source.h"
#include "update/update_state.h"
#include "update/version.h"
#include "util/job_runner.h"

// What runs now, as far as updates care.
struct Firmware {
  std::string version;   // vX.Y.Z for a release build
  bool hasKey;           // it was built with a public key
  std::string undone;    // the version that failed here and was undone, "" for none
  bool onTrial = false;  // it was installed over WiFi and is not kept yet
};

struct UpdateStatus {
  UpdateState state;
  std::string running;  // the installed version
  std::string version;  // the one on trial, being installed or undone, else ""
};

// Looks for a newer Release, by itself or when asked, and installs it (ADR 0012). Everything that
// blocks runs on the runner; call the rest from the UI loop. It must outlive the runner's jobs.
class Updater {
 public:
  Updater(UpdateSource& source, JobRunner& runner, Firmware firmware)
      : source_(source),
        runner_(runner),
        firmware_(std::move(firmware)),
        onTrial_(firmware_.onTrial) {
    if (!firmware_.hasKey) state_ = UpdateState::NoKey;
    if (!releaseVersion(firmware_.version)) state_ = UpdateState::Development;
  }

  // The running version is kept: from now on others may be installed.
  void kept() { onTrial_ = false; }

  // The nightly check, when it is due and may start now; the clock must be set. random is a new
  // random number.
  void tick(time_t now, bool mayStart, uint32_t random) {
    if (mayStart && canCheck() && schedule_.due(now, random)) start(/*byHand=*/false);
  }

  // Checks now, because the owner asked, and installs what is newer, even one that was undone.
  void check() {
    if (canCheck()) start(/*byHand=*/true);
  }

  // Whether check() would do anything now.
  bool canCheck() const {
    return !onTrial_ && state_ != UpdateState::Development && state_ != UpdateState::NoKey &&
           state_ != UpdateState::Checking && state_ != UpdateState::Installing &&
           state_ != UpdateState::Installed;
  }

  UpdateStatus status() const {
    if (onTrial_) return {UpdateState::OnTrial, firmware_.version, firmware_.version};
    if (state_ == UpdateState::Idle && isNewer(firmware_.undone, firmware_.version)) {
      return {UpdateState::Undone, firmware_.version, firmware_.undone};
    }
    return {state_, firmware_.version, offered_};
  }

  // A new version is installed: restart as soon as nobody is in the middle of something.
  bool restartDue() const { return state_ == UpdateState::Installed; }

 private:
  struct Found {
    UpdateState state;
    std::optional<Manifest> manifest;  // with Installing
  };

  void start(bool byHand) {
    state_ = UpdateState::Checking;
    runner_.run([this, &source = source_, firmware = firmware_, byHand]() -> JobRunner::Apply {
      return [this, found = look(source, firmware, byHand)] { apply(found); };
    });
  }

  // Nothing in the manifest is looked at before its signature has been checked.
  static Found look(UpdateSource& source, const Firmware& firmware, bool byHand) {
    const UpdateSource::File manifest = source.fetch("manifest.json", kMaxManifestSize);
    if (manifest.status == 404) return {UpdateState::NothingPublished, {}};
    if (manifest.status != 200) return {UpdateState::Unreachable, {}};
    const UpdateSource::File signature = source.fetch("manifest.sig", kMaxSignatureSize);
    if (signature.status == 404) return {UpdateState::NotSigned, {}};
    if (signature.status != 200) return {UpdateState::Unreachable, {}};
    if (!source.isSigned(manifest.body, signature.body)) return {UpdateState::NotSigned, {}};
    return judge(parseManifest(manifest.body), firmware, byHand, source.slotSize());
  }

  static Found judge(const std::optional<Manifest>& manifest, const Firmware& firmware, bool byHand,
                     size_t slot) {
    if (!manifest) return {UpdateState::Unreadable, {}};
    if (!isNewer(manifest->version, firmware.version)) return {UpdateState::UpToDate, {}};
    if (!byHand && manifest->version == firmware.undone) return {UpdateState::Undone, manifest};
    if (manifest->size > slot) return {UpdateState::TooBig, {}};
    return {UpdateState::Installing, manifest};
  }

  void apply(const Found& found) {
    state_ = found.state;
    offered_ = found.manifest ? found.manifest->version : "";
    if (state_ != UpdateState::Installing || !found.manifest) return;
    // A job of its own, so that the screen says what is going on.
    runner_.run([this, &source = source_, manifest = *found.manifest]() -> JobRunner::Apply {
      return [this, result = source.install(manifest)] { state_ = result; };
    });
  }

  static constexpr size_t kMaxManifestSize = 512;
  static constexpr size_t kMaxSignatureSize = 128;  // a DER P-256 signature has at most 72

  UpdateSource& source_;
  JobRunner& runner_;
  const Firmware firmware_;
  bool onTrial_;
  UpdateSchedule schedule_;
  UpdateState state_ = UpdateState::Idle;
  std::string offered_;
};
