//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace dewmorph::awake {

inline constexpr int apiSchemaVersion = 1;
inline constexpr const char *cliVersion = "1.0.0";
inline constexpr const char *awakeOrangeHex = "#FF6912";

enum class Duration : int {
    Forever = 0,
    Half = 30,
    Hour = 60,
    Two = 120,
    Four = 240,
    Eight = 480,
    Twelve = 720
};

enum class SessionOrigin : uint8_t { Manual, Plugged };

enum class ThermalState : uint8_t { Nominal, Fair, Serious, Critical, Unknown };

struct PowerStatus {
    bool hasBattery = false;
    bool ac = true;
    std::optional<int> percent{};

    bool isLow(int cutoff) const {
        return hasBattery && !ac && percent.value_or(0) <= std::max(5, cutoff);
    }

    bool operator==(const PowerStatus &) const = default;
};

struct Config {
    Duration duration = Duration::Forever;
    bool closedMode = true;
    bool keepDisplay = false;
    bool automatic = false;
    int cutoff = 20;
    bool hideWhenInactive = false;
    bool useAwakeAccent = true;
};

struct CliReply {
    int exitCode = 0;
    std::string json{};
};

// Linux systemd-logind + sysfs backend (rootless, FD-scoped inhibition).
class SystemBackend final {
    public:
    explicit SystemBackend(std::filesystem::path root = "/");
    ~SystemBackend();

    SystemBackend(const SystemBackend &) = delete;
    SystemBackend &operator=(const SystemBackend &) = delete;

    bool acquireInhibit(bool closedMode, const std::string &reason, std::string &error);
    void releaseInhibit();
    bool hasInhibit() const {
        return inhibitFd_ >= 0;
    }

    PowerStatus readPower() const;
    std::optional<bool> readLidClosed() const;
    bool hasExternalDisplay() const;
    ThermalState readThermalState() const;

    // Dims the built-in backlight to 0 (saving previous level) or restores it.
    bool setBacklightDimmed(bool dimmed);
    bool isDimmed() const {
        return dimmed_;
    }

    private:
    std::filesystem::path findBacklight() const;
    bool writeBacklight(const std::filesystem::path &device, uint32_t value) const;

    const std::filesystem::path root_;
    int inhibitFd_ = -1;
    bool inhibitClosedMode_ = false;
    bool dimmed_ = false;
    std::string dimmedDevice_{};
    uint32_t savedBrightness_ = 0;
};

class AwakeEngine final {
    public:
    AwakeEngine(
        std::filesystem::path root = "/",
        std::filesystem::path stateFile = defaultStateFile(),
        bool allowSystemBus = true
    );
    ~AwakeEngine();

    AwakeEngine(const AwakeEngine &) = delete;
    AwakeEngine &operator=(const AwakeEngine &) = delete;

    static std::filesystem::path defaultStateFile();

    void tick(double nowEpoch, double nowMono);
    void setPopoverOpen(bool isOpen, double nowMono);
    void handleAction(const std::string &actionId, const std::string &value, double nowEpoch, double nowMono);
    CliReply handleCliCommand(const std::vector<std::string> &args, double nowEpoch, double nowMono);

    // Emits the single-line Dewmorph plugin NDJSON update payload.
    std::string toPluginJson(double nowEpoch, double nowMono) const;

    bool isActive() const {
        return active_;
    }

    bool shouldStop() const {
        return stopRequested_;
    }

    private:
    void loadConfig();
    void saveConfig() const;

    bool startSession(SessionOrigin origin, std::optional<Duration> requested, const std::string &startedBy, double nowEpoch, double nowMono);
    void stopSession(const std::string &reason, double nowMono);
    void applyDuration(Duration choice, double nowEpoch, double nowMono);
    void updateBacklightForLid();

    bool needsPower() const;
    bool shouldHideIcon(double nowMono) const;
    std::string accentString() const;
    std::string headerTitle() const;
    std::string headerSubtitle(double nowEpoch) const;
    std::string displayNote() const;
    std::vector<std::string> blockers(double nowEpoch) const;
    std::string statusJson(const std::string &action, bool ok, const std::string &error, double nowEpoch, double nowMono, bool includeConfig = false) const;

    SystemBackend backend_;
    const std::filesystem::path stateFile_;
    const bool allowSystemBus_;

    Config config_{};
    PowerStatus power_{};
    std::optional<bool> lidClosed_{};
    bool wasLidClosed_ = false;
    bool externalDisplay_ = false;
    ThermalState thermal_ = ThermalState::Unknown;
    std::optional<bool> lastAc_{};

    bool active_ = false;
    bool protected_ = false;
    SessionOrigin origin_ = SessionOrigin::Manual;
    std::string startedBy_{"menu"};
    Duration activeDuration_ = Duration::Forever;
    std::optional<double> endsAtEpoch_{};
    std::string lastStopReason_{};
    std::string info_{};
    std::string lastDimStatus_{"idle"};

    bool showDetails_ = false;
    bool popoverOpen_ = false;
    std::optional<double> hideAfterMono_{};
    bool stopRequested_ = false;
};

std::string defaultSocketPath();

} // namespace dewmorph::awake
