//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "AwakeEngine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <gio/gio.h>
#include <gio/gunixfdlist.h>
#include <sstream>
#include <unistd.h>

namespace dewmorph::awake {
namespace {
namespace fs = std::filesystem;

constexpr std::array<Duration, 7> allDurations{
    Duration::Forever, Duration::Half, Duration::Hour, Duration::Two,
    Duration::Four,    Duration::Eight, Duration::Twelve
};
constexpr std::array<int, 6> allCutoffs{5, 10, 15, 20, 25, 30};
constexpr double hideDelaySeconds = 30.0;

std::string readText(const fs::path &path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return {};
    }
    std::ostringstream out;
    out << input.rdbuf();
    return out.str();
}

std::string trim(std::string text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::string jsonEscape(const std::string &raw) {
    std::string out;
    out.reserve(raw.size() + 4);
    for (unsigned char ch : raw) {
        switch (ch) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\r':
                out += "\\r";
                break;
            case '\t':
                out += "\\t";
                break;
            default:
                if (ch < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", ch);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(ch));
                }
        }
    }
    return out;
}

std::string q(const std::string &raw) {
    return "\"" + jsonEscape(raw) + "\"";
}

std::string durationLabel(Duration d) {
    switch (d) {
        case Duration::Forever:
            return "forever";
        case Duration::Half:
            return "30m";
        case Duration::Hour:
            return "1h";
        case Duration::Two:
            return "2h";
        case Duration::Four:
            return "4h";
        case Duration::Eight:
            return "8h";
        case Duration::Twelve:
            return "12h";
    }
    return "forever";
}

size_t durationIndex(Duration d) {
    for (size_t i = 0; i < allDurations.size(); ++i) {
        if (allDurations[i] == d) {
            return i;
        }
    }
    return 0;
}

std::optional<Duration> parseDuration(const std::string &raw) {
    if (raw == "∞" || raw == "forever" || raw == "Indefinitely" || raw == "indefinitely" || raw == "0") {
        return Duration::Forever;
    }
    if (raw == "30m" || raw == "30") return Duration::Half;
    if (raw == "1h" || raw == "60") return Duration::Hour;
    if (raw == "2h" || raw == "120") return Duration::Two;
    if (raw == "4h" || raw == "240") return Duration::Four;
    if (raw == "8h" || raw == "480") return Duration::Eight;
    if (raw == "12h" || raw == "720") return Duration::Twelve;
    return std::nullopt;
}

int sanitizeCutoff(int saved) {
    for (int c : allCutoffs) {
        if (c >= saved) {
            return c;
        }
    }
    return 30;
}

const char *thermalName(ThermalState state) {
    switch (state) {
        case ThermalState::Nominal:
            return "nominal";
        case ThermalState::Fair:
            return "fair";
        case ThermalState::Serious:
            return "serious";
        case ThermalState::Critical:
            return "critical";
        case ThermalState::Unknown:
            return "unknown";
    }
    return "unknown";
}

std::string formatClock(double epochSeconds) {
    const auto t = static_cast<std::time_t>(epochSeconds);
    std::tm local{};
    localtime_r(&t, &local);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", local.tm_hour, local.tm_min);
    return buf;
}

std::string formatIso8601(double epochSeconds) {
    const auto t = static_cast<std::time_t>(epochSeconds);
    std::tm utc{};
    gmtime_r(&t, &utc);
    char buf[32];
    std::snprintf(
        buf,
        sizeof(buf),
        "%04d-%02d-%02dT%02d:%02d:%02dZ",
        utc.tm_year + 1900,
        utc.tm_mon + 1,
        utc.tm_mday,
        utc.tm_hour,
        utc.tm_min,
        utc.tm_sec
    );
    return buf;
}

int cpuSensorPriority(const std::string &name) {
    if (name == "coretemp") return 100;
    if (name == "k10temp") return 95;
    if (name == "zenpower") return 90;
    if (name == "cpu_thermal") return 85;
    if (name == "thinkpad") return 70;
    if (name == "acpitz") return 50;
    return 0;
}

bool readTempMillideg(const fs::path &path, double &outC) {
    const std::string raw = trim(readText(path));
    if (raw.empty()) {
        return false;
    }
    char *end = nullptr;
    const double milli = std::strtod(raw.c_str(), &end);
    if (end == raw.c_str()) {
        return false;
    }
    const double c = milli / 1000.0;
    if (c <= 0.0 || c > 150.0) {
        return false;
    }
    outC = c;
    return true;
}

std::string blockerGuidance(const std::string &code) {
    if (code == "LID_MODE_OFF") {
        return "Enable Run with lid closed when idle, or run dewmorph-awake config set closed-mode on.";
    }
    if (code == "ALREADY_CLOSED") {
        return "The lid is already closed. Check protection with dewmorph-awake status.";
    }
    if (code == "BATTERY_CUTOFF" || code == "BATTERY_UNKNOWN") {
        return "Connect power before closing the lid.";
    }
    if (code == "NO_SESSION") {
        return "Start a session in Awake or run dewmorph-awake ensure <duration>.";
    }
    if (code == "EXPIRED") {
        return "The timer ended. Start another session if needed.";
    }
    if (code == "UNPLUGGED") {
        return "Reconnect power for the automatic session.";
    }
    if (code == "INHIBITOR_UNAVAILABLE") {
        return "systemd-logind did not grant an inhibit lock. Check D-Bus system bus.";
    }
    if (code == "THERMAL_PRESSURE") {
        return "Reduce the workload and let your computer cool on a ventilated surface.";
    }
    return "Check dewmorph-awake status.";
}

} // namespace

SystemBackend::SystemBackend(fs::path root) : root_(std::move(root)) {}

SystemBackend::~SystemBackend() {
    if (dimmed_) {
        setBacklightDimmed(false);
    }
    releaseInhibit();
}

bool SystemBackend::acquireInhibit(bool closedMode, const std::string &reason, std::string &error) {
    if (inhibitFd_ >= 0 && inhibitClosedMode_ == closedMode) {
        return true;
    }
    releaseInhibit();
    if (root_ != "/") {
        // Test mode with synthetic root.
        inhibitClosedMode_ = closedMode;
        return true;
    }
    g_autoptr(GError) gerr = nullptr;
    g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, &gerr);
    if (!bus) {
        error = gerr ? gerr->message : "System D-Bus unavailable";
        return false;
    }
    const char *what = closedMode ? "handle-lid-switch:sleep:idle" : "sleep:idle";
    g_autoptr(GUnixFDList) fdList = nullptr;
    g_autoptr(GVariant) reply = g_dbus_connection_call_with_unix_fd_list_sync(
        bus,
        "org.freedesktop.login1",
        "/org/freedesktop/login1",
        "org.freedesktop.login1.Manager",
        "Inhibit",
        g_variant_new("(ssss)", what, "Dewmorph Awake", reason.c_str(), "block"),
        G_VARIANT_TYPE("(h)"),
        G_DBUS_CALL_FLAGS_NONE,
        3000,
        nullptr,
        &fdList,
        nullptr,
        &gerr
    );
    if (!reply || !fdList) {
        error = gerr ? gerr->message : "systemd-logind refused inhibit lock";
        return false;
    }
    gint32 idx = 0;
    g_variant_get(reply, "(h)", &idx);
    const int fd = g_unix_fd_list_get(fdList, idx, &gerr);
    if (fd < 0) {
        error = gerr ? gerr->message : "Invalid inhibit file descriptor";
        return false;
    }
    inhibitFd_ = fd;
    inhibitClosedMode_ = closedMode;
    return true;
}

void SystemBackend::releaseInhibit() {
    if (inhibitFd_ >= 0) {
        ::close(inhibitFd_);
        inhibitFd_ = -1;
    }
}

PowerStatus SystemBackend::readPower() const {
    PowerStatus status{.hasBattery = false, .ac = true, .percent = std::nullopt};
    bool sawMains = false;
    bool mainsOnline = false;
    std::error_code ec;
    for (const auto &entry : fs::directory_iterator(root_ / "sys/class/power_supply", ec)) {
        const std::string type = trim(readText(entry.path() / "type"));
        if (type == "Mains" || type == "USB") {
            sawMains = true;
            if (trim(readText(entry.path() / "online")) == "1") {
                mainsOnline = true;
            }
        } else if (type == "Battery") {
            const std::string scope = trim(readText(entry.path() / "scope"));
            if (scope == "Device") {
                continue;
            }
            const std::string cap = trim(readText(entry.path() / "capacity"));
            if (!cap.empty()) {
                status.hasBattery = true;
                status.percent = std::clamp(std::atoi(cap.c_str()), 0, 100);
            }
            if (!mainsOnline && trim(readText(entry.path() / "status")) == "Charging") {
                mainsOnline = true;
            }
        }
    }
    if (status.hasBattery) {
        status.ac = sawMains ? mainsOnline : false;
    } else {
        status.ac = true;
    }
    return status;
}

std::optional<bool> SystemBackend::readLidClosed() const {
    std::error_code ec;
    const fs::path lidDir = root_ / "proc/acpi/button/lid";
    if (!fs::is_directory(lidDir, ec)) {
        return std::nullopt;
    }
    for (const auto &entry : fs::directory_iterator(lidDir, ec)) {
        const std::string state = readText(entry.path() / "state");
        if (state.find("closed") != std::string::npos) {
            return true;
        }
        if (state.find("open") != std::string::npos) {
            return false;
        }
    }
    return std::nullopt;
}

bool SystemBackend::hasExternalDisplay() const {
    std::error_code ec;
    const fs::path drmDir = root_ / "sys/class/drm";
    for (const auto &entry : fs::directory_iterator(drmDir, ec)) {
        const std::string name = entry.path().filename().string();
        const size_t dash = name.find('-');
        if (!name.starts_with("card") || dash == std::string::npos) {
            continue;
        }
        const std::string connector = name.substr(dash + 1);
        if (connector.starts_with("eDP") || connector.starts_with("LVDS") || connector.starts_with("DSI")) {
            continue;
        }
        if (trim(readText(entry.path() / "status")) == "connected") {
            return true;
        }
    }
    return false;
}

ThermalState SystemBackend::readThermalState() const {
    std::error_code ec;
    int bestPriority = -1;
    double bestTemp = 0;
    for (const auto &entry : fs::directory_iterator(root_ / "sys/class/hwmon", ec)) {
        const int prio = cpuSensorPriority(trim(readText(entry.path() / "name")));
        if (prio <= bestPriority) {
            continue;
        }
        for (const char *file : {"temp1_input", "temp2_input", "temp3_input"}) {
            double c = 0;
            if (readTempMillideg(entry.path() / file, c)) {
                bestPriority = prio;
                bestTemp = c;
                break;
            }
        }
    }
    if (bestPriority < 0) {
        return ThermalState::Unknown;
    }
    if (bestTemp >= 98.0) return ThermalState::Critical;
    if (bestTemp >= 90.0) return ThermalState::Serious;
    if (bestTemp >= 75.0) return ThermalState::Fair;
    return ThermalState::Nominal;
}

fs::path SystemBackend::findBacklight() const {
    std::error_code ec;
    fs::path best;
    for (const auto &entry : fs::directory_iterator(root_ / "sys/class/backlight", ec)) {
        const uint32_t maxVal = static_cast<uint32_t>(std::strtoul(readText(entry.path() / "max_brightness").c_str(), nullptr, 10));
        if (maxVal > 0 && (best.empty() || entry.path() < best)) {
            best = entry.path();
        }
    }
    return best;
}

bool SystemBackend::writeBacklight(const fs::path &device, uint32_t value) const {
    if (root_ != "/") {
        return true;
    }
    g_autoptr(GError) gerr = nullptr;
    g_autoptr(GDBusConnection) bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, &gerr);
    if (!bus) {
        return false;
    }
    g_autoptr(GVariant) reply = g_dbus_connection_call_sync(
        bus,
        "org.freedesktop.login1",
        "/org/freedesktop/login1/session/auto",
        "org.freedesktop.login1.Session",
        "SetBrightness",
        g_variant_new("(ssu)", "backlight", device.filename().c_str(), static_cast<guint32>(value)),
        nullptr,
        G_DBUS_CALL_FLAGS_NONE,
        2000,
        nullptr,
        &gerr
    );
    return reply != nullptr;
}

bool SystemBackend::setBacklightDimmed(bool dimmed) {
    if (dimmed == dimmed_) {
        return true;
    }
    if (dimmed) {
        const fs::path dev = findBacklight();
        if (dev.empty()) {
            return false;
        }
        const uint32_t cur = static_cast<uint32_t>(std::strtoul(readText(dev / "brightness").c_str(), nullptr, 10));
        if (cur == 0) {
            return true;
        }
        dimmedDevice_ = dev.string();
        savedBrightness_ = cur;
        if (writeBacklight(dev, 0)) {
            dimmed_ = true;
            return true;
        }
        return false;
    }
    const bool ok = dimmedDevice_.empty() || writeBacklight(dimmedDevice_, savedBrightness_);
    dimmed_ = false;
    dimmedDevice_.clear();
    savedBrightness_ = 0;
    return ok;
}

fs::path AwakeEngine::defaultStateFile() {
    if (const char *state = g_get_user_state_dir(); state && *state) {
        return fs::path(state) / "dewmorph" / "awake.ini";
    }
    return fs::path("/tmp") / "dewmorph-awake.ini";
}

AwakeEngine::AwakeEngine(fs::path root, fs::path stateFile, bool allowSystemBus)
    : backend_(std::move(root)), stateFile_(std::move(stateFile)), allowSystemBus_(allowSystemBus) {
    loadConfig();
    power_ = backend_.readPower();
    lidClosed_ = backend_.readLidClosed();
    wasLidClosed_ = lidClosed_.value_or(false);
    externalDisplay_ = backend_.hasExternalDisplay();
    thermal_ = backend_.readThermalState();
    lastAc_ = power_.ac;
}

AwakeEngine::~AwakeEngine() {
    stopSession("Stopped", 0);
}

void AwakeEngine::loadConfig() {
    g_autoptr(GKeyFile) file = g_key_file_new();
    if (!g_key_file_load_from_file(file, stateFile_.c_str(), G_KEY_FILE_NONE, nullptr)) {
        return;
    }
    const auto readBool = [&](const char *key, bool fallback) {
        g_autoptr(GError) err = nullptr;
        const gboolean v = g_key_file_get_boolean(file, "Awake", key, &err);
        return err ? fallback : (v != FALSE);
    };
    const auto readInt = [&](const char *key, int fallback) {
        g_autoptr(GError) err = nullptr;
        const gint v = g_key_file_get_integer(file, "Awake", key, &err);
        return err ? fallback : static_cast<int>(v);
    };
    if (const auto d = parseDuration(std::to_string(readInt("duration", 0)))) {
        config_.duration = *d;
    }
    config_.closedMode = readBool("closedMode", true);
    config_.keepDisplay = readBool("keepDisplay", false);
    config_.automatic = readBool("automatic", false);
    config_.cutoff = sanitizeCutoff(readInt("cutoff", 20));
    config_.hideWhenInactive = readBool("hideWhenInactive", false);
    config_.useAwakeAccent = readBool("useAwakeAccent", true);
}

void AwakeEngine::saveConfig() const {
    std::error_code ec;
    fs::create_directories(stateFile_.parent_path(), ec);
    g_autoptr(GKeyFile) file = g_key_file_new();
    g_key_file_set_integer(file, "Awake", "duration", static_cast<gint>(config_.duration));
    g_key_file_set_boolean(file, "Awake", "closedMode", config_.closedMode ? TRUE : FALSE);
    g_key_file_set_boolean(file, "Awake", "keepDisplay", config_.keepDisplay ? TRUE : FALSE);
    g_key_file_set_boolean(file, "Awake", "automatic", config_.automatic ? TRUE : FALSE);
    g_key_file_set_integer(file, "Awake", "cutoff", config_.cutoff);
    g_key_file_set_boolean(file, "Awake", "hideWhenInactive", config_.hideWhenInactive ? TRUE : FALSE);
    g_key_file_set_boolean(file, "Awake", "useAwakeAccent", config_.useAwakeAccent ? TRUE : FALSE);
    g_key_file_save_to_file(file, stateFile_.c_str(), nullptr);
}

bool AwakeEngine::needsPower() const {
    return power_.isLow(config_.cutoff);
}

bool AwakeEngine::shouldHideIcon(double nowMono) const {
    return config_.hideWhenInactive && !active_ && !popoverOpen_ && info_.empty() && hideAfterMono_ &&
           nowMono >= *hideAfterMono_;
}

std::string AwakeEngine::accentString() const {
    return config_.useAwakeAccent ? awakeOrangeHex : "accent";
}

std::string AwakeEngine::headerTitle() const {
    if (!active_) {
        return "Awake";
    }
    if (!config_.closedMode) {
        return "Keep the lid open";
    }
    return protected_ ? "Closed-lid mode on" : "Awake";
}

std::string AwakeEngine::headerSubtitle(double nowEpoch) const {
    (void)nowEpoch;
    if (active_) {
        const std::string end =
            endsAtEpoch_ ? "Until " + formatClock(*endsAtEpoch_) : "Indefinitely";
        if (origin_ == SessionOrigin::Manual && !endsAtEpoch_ && power_.hasBattery && !power_.ac) {
            return "Stops at " + std::to_string(config_.cutoff) + "%";
        }
        if (origin_ == SessionOrigin::Plugged) {
            return endsAtEpoch_ ? end + " or until unplugged" : "While plugged in";
        }
        return end;
    }
    if (needsPower()) {
        return "Plug in to start a session";
    }
    if (power_.ac) {
        return "Connected to power";
    }
    if (power_.percent) {
        return "Battery · " + std::to_string(*power_.percent) + "%";
    }
    return "Ready";
}

std::string AwakeEngine::displayNote() const {
    if (externalDisplay_) {
        return config_.keepDisplay
                   ? "Keeps external displays awake with the lid closed. Session may stay unlocked."
                   : "External displays follow desktop display sleep settings.";
    }
    return config_.keepDisplay
               ? "Dims screen to 0% on lid close. Your session may stay unlocked."
               : "Display turns off on lid close when no external monitor is connected.";
}

bool AwakeEngine::startSession(
    SessionOrigin origin,
    std::optional<Duration> requested,
    const std::string &startedBy,
    double nowEpoch,
    double nowMono
) {
    if (active_) {
        return false;
    }
    info_.clear();
    power_ = backend_.readPower();
    if (needsPower()) {
        return false;
    }
    const Duration chosen = origin == SessionOrigin::Plugged ? Duration::Forever : requested.value_or(config_.duration);
    if (allowSystemBus_) {
        std::string err;
        if (!backend_.acquireInhibit(config_.closedMode, "Awake session (" + durationLabel(chosen) + ")", err)) {
            info_ = "Couldn't acquire sleep lock: " + err;
            lastStopReason_ = info_;
            return false;
        }
    }
    active_ = true;
    protected_ = config_.closedMode && (!allowSystemBus_ || backend_.hasInhibit());
    origin_ = origin;
    startedBy_ = startedBy;
    activeDuration_ = chosen;
    endsAtEpoch_ =
        chosen == Duration::Forever ? std::nullopt : std::optional(nowEpoch + static_cast<double>(chosen) * 60.0);
    hideAfterMono_.reset();
    lastDimStatus_ = "idle";
    updateBacklightForLid();
    (void)nowMono;
    return true;
}

void AwakeEngine::stopSession(const std::string &reason, double nowMono) {
    if (backend_.isDimmed()) {
        backend_.setBacklightDimmed(false);
    }
    backend_.releaseInhibit();
    if (active_) {
        lastStopReason_ = reason;
    }
    active_ = false;
    protected_ = false;
    endsAtEpoch_.reset();
    if (config_.hideWhenInactive && !popoverOpen_) {
        hideAfterMono_ = nowMono + hideDelaySeconds;
    }
}

void AwakeEngine::applyDuration(Duration choice, double nowEpoch, double nowMono) {
    config_.duration = choice;
    saveConfig();
    if (!active_) {
        return;
    }
    activeDuration_ = choice;
    endsAtEpoch_ =
        choice == Duration::Forever ? std::nullopt : std::optional(nowEpoch + static_cast<double>(choice) * 60.0);
    tick(nowEpoch, nowMono);
}

void AwakeEngine::updateBacklightForLid() {
    const bool closed = lidClosed_.value_or(false);
    const bool wantDim = active_ && config_.closedMode && config_.keepDisplay && closed && !externalDisplay_;
    if (wantDim && !backend_.isDimmed()) {
        lastDimStatus_ = backend_.setBacklightDimmed(true) ? "confirmed" : "unconfirmed";
    } else if (!wantDim && backend_.isDimmed()) {
        backend_.setBacklightDimmed(false);
        lastDimStatus_ = "restored";
    }
}

void AwakeEngine::tick(double nowEpoch, double nowMono) {
    power_ = backend_.readPower();
    lidClosed_ = backend_.readLidClosed();
    externalDisplay_ = backend_.hasExternalDisplay();
    thermal_ = backend_.readThermalState();

    const bool pluggedIn = power_.ac && lastAc_.has_value() && !*lastAc_;
    lastAc_ = power_.ac;
    const bool closed = lidClosed_.value_or(false);
    wasLidClosed_ = closed;

    if (config_.automatic && pluggedIn && !active_) {
        startSession(SessionOrigin::Plugged, Duration::Forever, "automatic", nowEpoch, nowMono);
    }

    if (active_) {
        if (endsAtEpoch_ && nowEpoch >= *endsAtEpoch_) {
            stopSession("Timer finished", nowMono);
        } else if (power_.isLow(config_.cutoff)) {
            stopSession("Battery limit reached", nowMono);
        } else if (origin_ == SessionOrigin::Plugged && !power_.ac) {
            stopSession("Power disconnected", nowMono);
        } else {
            updateBacklightForLid();
        }
    }
}

void AwakeEngine::setPopoverOpen(bool isOpen, double nowMono) {
    popoverOpen_ = isOpen;
    if (isOpen) {
        hideAfterMono_.reset();
    } else {
        showDetails_ = false;
        if (config_.hideWhenInactive && !active_) {
            hideAfterMono_ = nowMono + hideDelaySeconds;
        }
    }
}

void AwakeEngine::handleAction(const std::string &actionId, const std::string &value, double nowEpoch, double nowMono) {
    if (actionId == "toggle-session") {
        if (active_) {
            stopSession("Stopped", nowMono);
        } else {
            startSession(SessionOrigin::Manual, config_.duration, "menu", nowEpoch, nowMono);
        }
    } else if (actionId == "duration") {
        if (const auto d = parseDuration(value)) {
            applyDuration(*d, nowEpoch, nowMono);
        }
    } else if (actionId == "closed-mode") {
        if (!active_) {
            config_.closedMode = (value == "on" || (value.empty() && !config_.closedMode));
            saveConfig();
        }
    } else if (actionId == "keep-display") {
        config_.keepDisplay = (value == "on" || (value.empty() && !config_.keepDisplay));
        saveConfig();
        updateBacklightForLid();
    } else if (actionId == "automatic") {
        config_.automatic = (value == "on" || (value.empty() && !config_.automatic));
        saveConfig();
        if (config_.automatic && power_.ac && !active_) {
            startSession(SessionOrigin::Plugged, Duration::Forever, "automatic", nowEpoch, nowMono);
        } else if (!config_.automatic && origin_ == SessionOrigin::Plugged && active_) {
            stopSession("Automatic start turned off", nowMono);
        }
    } else if (actionId == "cutoff") {
        const int parsed = std::atoi(value.c_str());
        config_.cutoff = sanitizeCutoff(parsed);
        saveConfig();
        tick(nowEpoch, nowMono);
    } else if (actionId == "hide") {
        config_.hideWhenInactive = (value == "on" || (value.empty() && !config_.hideWhenInactive));
        saveConfig();
        if (config_.hideWhenInactive && !active_ && !popoverOpen_) {
            hideAfterMono_ = nowMono + hideDelaySeconds;
        } else {
            hideAfterMono_.reset();
        }
    } else if (actionId == "system-accent") {
        config_.useAwakeAccent = !(value == "on" || (value.empty() && config_.useAwakeAccent));
        saveConfig();
    } else if (actionId == "toggle-settings") {
        showDetails_ = !showDetails_;
    } else if (actionId == "quit") {
        stopSession("Quit", nowMono);
        stopRequested_ = true;
    }
}

std::vector<std::string> AwakeEngine::blockers(double nowEpoch) const {
    std::vector<std::string> reasons;
    if (thermal_ == ThermalState::Serious || thermal_ == ThermalState::Critical) {
        reasons.push_back("THERMAL_PRESSURE");
    }
    if (!config_.closedMode) {
        reasons.push_back("LID_MODE_OFF");
    }
    if (lidClosed_ == true) {
        reasons.push_back("ALREADY_CLOSED");
    }
    if (power_.isLow(config_.cutoff)) {
        reasons.push_back(power_.percent ? "BATTERY_CUTOFF" : "BATTERY_UNKNOWN");
    }
    if (!active_) {
        reasons.push_back("NO_SESSION");
        return reasons;
    }
    if (endsAtEpoch_ && nowEpoch >= *endsAtEpoch_) {
        reasons.push_back("EXPIRED");
    }
    if (origin_ == SessionOrigin::Plugged && !power_.ac) {
        reasons.push_back("UNPLUGGED");
    }
    if (config_.closedMode && !protected_) {
        reasons.push_back("INHIBITOR_UNAVAILABLE");
    }
    return reasons;
}

std::string AwakeEngine::statusJson(
    const std::string &action,
    bool ok,
    const std::string &error,
    double nowEpoch,
    double nowMono,
    bool includeConfig
) const {
    (void)nowMono;
    const auto blks = blockers(nowEpoch);
    const bool ready = blks.empty();
    std::string out;
    out.reserve(1024);
    out += R"({"ok":)" + std::string(ok ? "true" : "false");
    out += R"(,"action":)" + q(action);
    out += R"(,"active":)" + std::string(active_ ? "true" : "false");
    out += R"(,"protected":)" + std::string(protected_ ? "true" : "false");
    out += R"(,"closedMode":)" + std::string(config_.closedMode ? "true" : "false");
    out += R"(,"readyToCloseLid":)" + std::string(ready ? "true" : "false");
    out += R"(,"blockers":[)";
    for (size_t i = 0; i < blks.size(); ++i) {
        if (i > 0) out += ',';
        out += q(blks[i]);
    }
    out += R"(],"nextSteps":[)";
    for (size_t i = 0; i < blks.size(); ++i) {
        if (i > 0) out += ',';
        out += q(blockerGuidance(blks[i]));
    }
    out += ']';
    out += R"(,"externalPower":)" + std::string(power_.ac ? "true" : "false");
    out += R"(,"batteryPercent":)" + (power_.percent ? std::to_string(*power_.percent) : "null");
    out += R"(,"batteryCutoff":)" + std::to_string(config_.cutoff);
    out += R"(,"lidClosed":)" + std::string(lidClosed_ ? (*lidClosed_ ? "true" : "false") : "null");
    out += R"(,"externalDisplay":)" + std::string(externalDisplay_ ? "true" : "false");
    out += R"(,"keepDisplayAwake":)" + std::string(config_.keepDisplay ? "true" : "false");
    out += R"(,"lastDimStatus":)" + q(lastDimStatus_);
    out += R"(,"thermalState":)" + q(thermalName(thermal_));
    if (active_) {
        out += R"(,"origin":)" + q(origin_ == SessionOrigin::Plugged ? "plugged" : "manual");
        out += R"(,"startedBy":)" + q(startedBy_);
        out += R"(,"endsAt":)" + (endsAtEpoch_ ? q(formatIso8601(*endsAtEpoch_)) : "null");
        out += R"(,"stopConditions":[)";
        std::vector<std::string> conds;
        if (power_.hasBattery) conds.push_back("batteryCutoff");
        if (endsAtEpoch_) conds.push_back("timer");
        if (origin_ == SessionOrigin::Plugged) conds.push_back("unplug");
        for (size_t i = 0; i < conds.size(); ++i) {
            if (i > 0) out += ',';
            out += q(conds[i]);
        }
        out += ']';
    } else if (!lastStopReason_.empty()) {
        out += R"(,"lastStopReason":)" + q(lastStopReason_);
    }
    if (includeConfig) {
        out += R"(,"config":{"closed-mode":)" + std::string(config_.closedMode ? "true" : "false");
        out += R"(,"display-sleep-prevention":)" + std::string(config_.keepDisplay ? "true" : "false");
        out += R"(,"battery-cutoff":)" + std::to_string(config_.cutoff);
        out += R"(,"start-on-power":)" + std::string(config_.automatic ? "true" : "false");
        out += R"(,"hide-when-inactive":)" + std::string(config_.hideWhenInactive ? "true" : "false");
        out += R"(,"use-system-accent":)" + std::string(config_.useAwakeAccent ? "false" : "true");
        out += '}';
    }
    if (!error.empty()) {
        out += R"(,"error":)" + q(error);
    }
    out += '}';
    return out;
}

CliReply AwakeEngine::handleCliCommand(
    const std::vector<std::string> &args, double nowEpoch, double nowMono
) {
    tick(nowEpoch, nowMono);
    if (args.empty() || args[0] == "status") {
        return {0, statusJson("status", true, "", nowEpoch, nowMono)};
    }
    if (args[0] == "preflight") {
        const auto blks = blockers(nowEpoch);
        if (blks.empty()) {
            return {0, statusJson("preflight", true, "", nowEpoch, nowMono)};
        }
        return {1, statusJson("preflight", false, blockerGuidance(blks.front()), nowEpoch, nowMono)};
    }
    if (args[0] == "config" && args.size() == 1) {
        return {0, statusJson("config", true, "", nowEpoch, nowMono, true)};
    }
    if (args[0] == "config" && args.size() == 4 && args[1] == "set") {
        const std::string &key = args[2];
        const std::string &val = args[3];
        if (key == "closed-mode") {
            if (active_ && (val == "on") != config_.closedMode) {
                return {1, statusJson("configure", false, "Change closed-mode only when idle.", nowEpoch, nowMono, true)};
            }
            if (val != "on" && val != "off") {
                return {64, statusJson("configure", false, "Expected on or off.", nowEpoch, nowMono, true)};
            }
            config_.closedMode = (val == "on");
            saveConfig();
        } else if (key == "display-sleep-prevention") {
            if (val != "on" && val != "off") {
                return {64, statusJson("configure", false, "Expected on or off.", nowEpoch, nowMono, true)};
            }
            config_.keepDisplay = (val == "on");
            saveConfig();
            updateBacklightForLid();
        } else if (key == "battery-cutoff") {
            const int num = std::atoi(val.c_str());
            if (std::find(allCutoffs.begin(), allCutoffs.end(), num) == allCutoffs.end()) {
                return {64, statusJson("configure", false, "Cutoff must be 5, 10, 15, 20, 25, or 30.", nowEpoch, nowMono, true)};
            }
            config_.cutoff = num;
            saveConfig();
            tick(nowEpoch, nowMono);
        } else if (key == "start-on-power") {
            if (val != "on" && val != "off") {
                return {64, statusJson("configure", false, "Expected on or off.", nowEpoch, nowMono, true)};
            }
            config_.automatic = (val == "on");
            saveConfig();
            if (config_.automatic && power_.ac && !active_) {
                startSession(SessionOrigin::Plugged, Duration::Forever, "automatic", nowEpoch, nowMono);
            } else if (!config_.automatic && origin_ == SessionOrigin::Plugged && active_) {
                stopSession("Automatic start turned off", nowMono);
            }
        } else if (key == "hide-when-inactive") {
            if (val != "on" && val != "off") {
                return {64, statusJson("configure", false, "Expected on or off.", nowEpoch, nowMono, true)};
            }
            config_.hideWhenInactive = (val == "on");
            saveConfig();
        } else if (key == "use-system-accent") {
            if (val != "on" && val != "off") {
                return {64, statusJson("configure", false, "Expected on or off.", nowEpoch, nowMono, true)};
            }
            config_.useAwakeAccent = (val == "off");
            saveConfig();
        } else {
            return {64, statusJson("configure", false, "Unknown setting: " + key, nowEpoch, nowMono, true)};
        }
        return {0, statusJson("configure", true, "", nowEpoch, nowMono, true)};
    }
    if (args[0] == "display" && args.size() == 2 && (args[1] == "on" || args[1] == "off")) {
        config_.keepDisplay = (args[1] == "on");
        saveConfig();
        updateBacklightForLid();
        return {0, statusJson("display", true, "", nowEpoch, nowMono, true)};
    }
    if (args[0] == "stop") {
        if (active_) {
            stopSession("Stopped", nowMono);
            return {0, statusJson("stopped", true, "", nowEpoch, nowMono)};
        }
        return {0, statusJson("idle", true, "", nowEpoch, nowMono)};
    }
    if (args[0] == "duration" && args.size() == 2) {
        const auto d = parseDuration(args[1]);
        if (!d) {
            return {64, statusJson("duration", false, "Invalid duration.", nowEpoch, nowMono)};
        }
        if (!active_) {
            return {1, statusJson("duration", false, "No active session. Use dewmorph-awake start.", nowEpoch, nowMono)};
        }
        applyDuration(*d, nowEpoch, nowMono);
        return {0, statusJson("retimed", true, "", nowEpoch, nowMono)};
    }
    if (args[0] == "start" && args.size() == 3 && args[2] == "--lid-open") {
        const auto d = parseDuration(args[1]);
        if (!d) {
            return {64, statusJson("start", false, "Invalid duration.", nowEpoch, nowMono)};
        }
        if (active_) {
            return {1, statusJson("start", false, "A session is already running.", nowEpoch, nowMono)};
        }
        if (config_.closedMode || lidClosed_ == true) {
            return {1, statusJson("start", false, "Open the lid and set closed-mode off first.", nowEpoch, nowMono)};
        }
        if (!startSession(SessionOrigin::Manual, *d, "cli", nowEpoch, nowMono)) {
            return {1, statusJson("start", false, info_.empty() ? "Plug in to start a session." : info_, nowEpoch, nowMono)};
        }
        return {0, statusJson("started", true, "", nowEpoch, nowMono)};
    }
    if ((args[0] == "start" || args[0] == "ensure") && args.size() == 2) {
        const auto d = parseDuration(args[1]);
        if (!d) {
            return {64, statusJson(args[0], false, "Invalid duration.", nowEpoch, nowMono)};
        }
        if (!active_) {
            if (!startSession(SessionOrigin::Manual, *d, "cli", nowEpoch, nowMono)) {
                return {1, statusJson(args[0], false, info_.empty() ? "Plug in to start a session." : info_, nowEpoch, nowMono)};
            }
            return {0, statusJson("started", true, "", nowEpoch, nowMono)};
        }
        if (args[0] == "start") {
            return {1, statusJson("start", false, "A session is running. Use ensure to extend it.", nowEpoch, nowMono)};
        }
        if (origin_ == SessionOrigin::Plugged) {
            return {1, statusJson("ensure", false, "Automatic session ends on unplug and cannot be extended.", nowEpoch, nowMono)};
        }
        const std::optional<double> candidateEnd =
            *d == Duration::Forever ? std::nullopt : std::optional(nowEpoch + static_cast<double>(*d) * 60.0);
        if (endsAtEpoch_ && (!candidateEnd || *candidateEnd > *endsAtEpoch_)) {
            applyDuration(*d, nowEpoch, nowMono);
            return {0, statusJson("extended", true, "", nowEpoch, nowMono)};
        }
        return {0, statusJson("unchanged", true, "", nowEpoch, nowMono)};
    }
    return {64, statusJson("error", false, "Unknown command. Run dewmorph-awake --help.", nowEpoch, nowMono)};
}

std::string AwakeEngine::toPluginJson(double nowEpoch, double nowMono) const {
    const std::string accent = accentString();
    const bool visible = !shouldHideIcon(nowMono);
    const char *symbol = active_ ? "awake.laptop.active" : "awake.laptop.idle";
    const Duration displayedDuration = active_ ? activeDuration_ : config_.duration;
    const size_t selIdx = durationIndex(displayedDuration);

    std::string out;
    out.reserve(2048);
    out += R"({"visible":)" + std::string(visible ? "true" : "false");
    out += R"(,"accessibility":)" + q(active_ ? "Awake, session active" : "Awake, idle");
    const auto onOff = [](bool isOn) { return std::string(isOn ? R"("on")" : R"("off")"); };
    out += R"(,"settings":{"duration":)" + q(durationLabel(config_.duration));
    out += R"(,"closed-mode":)" + onOff(config_.closedMode);
    out += R"(,"keep-display":)" + onOff(config_.keepDisplay);
    out += R"(,"automatic":)" + onOff(config_.automatic);
    out += R"(,"cutoff":)" + q(std::to_string(config_.cutoff));
    out += R"(,"hide":)" + onOff(config_.hideWhenInactive);
    out += R"(,"system-accent":)" + onOff(!config_.useAwakeAccent) + "}";
    out += R"(,"segments":[{"kind":"symbol","name":)" + q(symbol) + R"(,"size":15,"tone":"default"}])";

    // Section 1: Header (title, subtitle, Start/Stop capsule button).
    out += R"(,"menu":[{"id":"header","title":"","rows":[)";
    out += R"({"kind":"header","id":"header","buttonId":"toggle-session","title":)" + q(headerTitle());
    out += R"(,"detail":)" + q(headerSubtitle(nowEpoch));
    out += R"(,"buttonTitle":)" + q(active_ ? "Stop" : "Start");
    if (!active_ && power_.ac) {
        out += R"(,"buttonIcon":"bolt.fill")";
    }
    out += R"(,"buttonProminent":)" + std::string(active_ ? "false" : "true");
    out += R"(,"buttonEnabled":)" + std::string(active_ || !needsPower() ? "true" : "false");
    out += R"(,"tint":)" + q(accent) + "}]}";

    // Section 2: Capsule segmented duration picker.
    out += R"(,{"id":"duration","title":"","rows":[)";
    out += R"({"kind":"segmented","id":"duration","options":["∞","30m","1h","2h","4h","8h","12h"],"selected":)" +
           std::to_string(selIdx) + "}]}";

    // Section 3: Closed-lid and display sleep switches + contextual note.
    out += R"(,{"id":"controls","title":"","rows":[)";
    out += R"({"kind":"switch","id":"closed-mode","title":"Run with lid closed","icon":"laptopcomputer","on":)" +
           std::string(config_.closedMode ? "true" : "false") +
           R"(,"enabled":)" + std::string(active_ ? "false" : "true") +
           R"(,"tint":)" + q(accent) + "}";
    if (config_.closedMode) {
        out += R"(,{"kind":"switch","id":"keep-display","title":"Prevent display sleep","icon":"header.display","on":)" +
               std::string(config_.keepDisplay ? "true" : "false") +
               R"(,"tint":)" + q(accent) + "}";
        out += R"(,{"kind":"note","id":"display-note","title":)" + q(displayNote()) + "}";
    }
    if (active_ && (thermal_ == ThermalState::Serious || thermal_ == ThermalState::Critical)) {
        out += R"(,{"kind":"note","id":"thermal-note","title":"Your computer needs to cool down.","tint":"orange"})";
    }
    if (!info_.empty()) {
        out += R"(,{"kind":"note","id":"info-note","title":)" + q(info_) + R"(,"tint":"orange"})";
    }
    out += "]}";

    // Section 4: Expandable Settings (in-place).
    if (showDetails_) {
        out += R"(,{"id":"settings","title":"","rows":[)";
        out += R"({"kind":"switch","id":"automatic","title":"Start when plugged in","on":)" +
               std::string(config_.automatic ? "true" : "false") + R"(,"tint":)" + q(accent) + "}";
        if (config_.automatic) {
            out += R"(,{"kind":"note","id":"auto-note","title":"Unplugging only stops sessions that started automatically."})";
        }
        out += R"(,{"kind":"popup","id":"cutoff","title":"Stop when battery reaches","value":)" +
               q(std::to_string(config_.cutoff) + "%") +
               R"(,"options":["5%","10%","15%","20%","25%","30%"]})";
        out += R"(,{"kind":"switch","id":"hide","title":"Hide icon when no session is active","on":)" +
               std::string(config_.hideWhenInactive ? "true" : "false") + R"(,"tint":)" + q(accent) + "}";
        if (config_.hideWhenInactive) {
            out += R"(,{"kind":"note","id":"hide-note","title":"Re-enable Awake from Settings → Plugins to show the icon."})";
        }
        out += R"(,{"kind":"switch","id":"system-accent","title":"Use system accent color","on":)" +
               std::string(config_.useAwakeAccent ? "false" : "true") + R"(,"tint":)" + q(accent) + "}";
        out += "]}";
    }

    // Section 5: Footer (Settings disclosure + Quit Awake).
    out += R"(,{"id":"footer","title":"","rows":[)";
    out += R"({"kind":"footer","id":"toggle-settings","title":"Settings","icon":)" +
           q(showDetails_ ? "chevron.up" : "gearshape") +
           R"(,"secondaryId":"quit","secondaryTitle":"Quit Awake","secondaryClosesMenu":true,"shellAction":"disable-plugin"})";
    out += "]}]}";
    return out;
}

std::string defaultSocketPath() {
    if (const char *runtime = g_get_user_runtime_dir(); runtime && *runtime) {
        return (fs::path(runtime) / "dewmorph-awake.sock").string();
    }
    return "/tmp/dewmorph-awake-" + std::to_string(getuid()) + ".sock";
}

} // namespace dewmorph::awake
