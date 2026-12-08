// Registration ("free with registration"), modelled on LogRunner's licensing.py.
//
// - Key "PT1-<base64url JSON>.<base64url Ed25519 signature>", bound to a
//   callsign, without expiry, verified offline. Signed with the same key as
//   LogRunner's licences; issued by the shared licence server (LogRunner
//   server/license). The applications are kept apart by "app" in the signed
//   JSON: {"v":2,"app":"styxmtr","id","call","name","iss"}. A key without
//   "app" or for another application is not valid (code "app").
// - A beta runs for 90 days from its build date, without registration; it
//   reminds the user 14 days before, after that it only starts with the notice
//   about the new version. A key does not extend a beta.
// - A full version runs for 30 days from its first start without registration,
//   after that only with a key.
// - Setting the clock back gains no days (last_seen, one day of tolerance).
//
// The service needs no key; only the application checks.
#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>

#include <optional>
#include <stdexcept>
#include <string>

#include "wire/value.h"

namespace styxmtr::licensing {

inline const std::string kKeyPrefix = "PT1-";
// The identifier on the licence server, signed into the key.
inline const std::string kAppId = "styxmtr";
// Only for an understandable message when someone pastes the LogRunner key.
inline const std::string kLogRunnerPrefix = "LR1-";
inline constexpr int kTrialDays = 30;
inline constexpr int kBetaDays = 90;
inline constexpr int kReminderDays = 14;
// Where to register: the single licence server address for all applications,
// with the identifier. The new version is still at kDownloadUrl (example
// address).
inline const char* const kRegisterUrl = "https://logrunner.dl1egl.de/lizenz/?app=styxmtr";
inline const char* const kDownloadUrl = "https://logrunner.dl1egl.de/styxmtr";

// The issuer's public key (like licensing.PUBLIC_KEY in LogRunner).
std::string publicKey();

struct Key {
    std::string id;
    std::string callsign;
    std::string holder;
    QDate issued;
};

// format: not a key; signature: not from us or modified;
// app: for another application (such as LogRunner);
// content: signed, but incomplete.
class InvalidKey : public std::runtime_error {
public:
    InvalidKey(std::string code, const std::string& text) : std::runtime_error(text), code_(std::move(code)) {}
    const std::string& code() const { return code_; }

private:
    std::string code_;
};

Key parseKey(const std::string& text, const std::string& publicKey = licensing::publicKey());

// "OE/DL1EGL/P" -> "DL1EGL" (like base_callsign in LogRunner).
std::string baseCallsign(const std::string& call);

// "0.1.0b1", "1.0rc2" ... is a pre-release.
bool isPrerelease(const std::string& version);

// mode: registered, trial, beta, beta_expired, expired. `usable`: whether the
// program may run. `problem`: callsign (key belongs to another callsign) or
// trial_over.
struct Status {
    std::string mode;
    bool usable = false;
    QDate expires;
    int daysLeft = 0;
    std::string callsign;
    std::string holder;
    std::string keyId;
    std::string problem;
    bool remind = false;
    wire::Value toValue() const;
};

// The decision without disk and clock. `state`: the stored state
// (key, trial_started, last_seen); `callsign`: the station's callsign
// (empty: the key determines it); `released`: build date of a beta.
Status evaluate(const std::string& version, const QDateTime& now, const wire::Value& state, const std::string& callsign,
                const std::optional<QDate>& released, const std::string& publicKey = licensing::publicKey());

// Checks and updates the state (the trial period begins at the first start of
// a full version; last_seen guards against setting the clock back).
Status check(const std::string& statePath, const std::string& version, const std::string& callsign,
             const std::optional<QDate>& released, const QDateTime& now = QDateTime::currentDateTimeUtc());

// Checks and stores an entered key. Throws InvalidKey.
Key installKey(const std::string& statePath, const std::string& text,
               const std::string& publicKey = licensing::publicKey());

// The state on disk: next to the configuration, styxmtr-activation.json.
std::string defaultStatePath();
wire::Value readState(const std::string& path);
void writeState(const std::string& path, const wire::Value& state);

// The build date of this version (STYXMTR_BUILD_DATE at build time), or nothing.
std::optional<QDate> releaseDate();

} // namespace styxmtr::licensing
