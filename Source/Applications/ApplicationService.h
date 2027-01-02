//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include "Services/Kept.h"
#include "Services/ServiceLoop.h"
#include <optional>

namespace dewmorph {

// What an application is for, in the order that they are offered. An application has one.
enum class ApplicationKind : uint8_t {
    Utilities,
    Productivity,
    DeveloperTools,
    Creativity,
    Social,
    Entertainment,
    Games,
    Reading,
    Other
};

inline constexpr size_t applicationKinds = static_cast<size_t>(ApplicationKind::Other) + 1;

const char *kindName(ApplicationKind kind);

// From the categories of its entry in the menus, "System;Monitor;".
ApplicationKind kindOf(const std::string &categories);

// One that can be opened.
struct Application {
    // Of its icon, in points.
    static constexpr double iconSide = 60;

    // The file of its entry.
    std::string id;
    // In the language of the user.
    std::string name;
    // What else it is found by.
    std::string words{};
    ApplicationKind kind = ApplicationKind::Other;
    // Null when it has none or only the names were requested.
    std::shared_ptr<const morphglass::Image> icon{};
    // Its name in the theme, or a file.
    std::string iconName{};
    // What its windows say that they are, when that is not the name of its entry.
    std::string windowClass{};

    // Finds it at the size of the menus if it has not been loaded yet.
    std::shared_ptr<const morphglass::Image> menuIcon() const;
};

// The place in `all` of the one that windows with this identifier are of.
std::optional<size_t> applicationOf(const std::vector<Application> &all, const std::string &identifier);

// The places in `all` of those that are found, the likeliest first and the others as they are there. All of
// them without a text.
std::vector<size_t> findApplications(
    const std::vector<Application> &all, const std::string &text, std::optional<ApplicationKind> kind
);

// What follows the text in a name that begins with it, or nothing.
std::optional<std::string> restOfName(const std::string &name, const std::string &text);

// The ones that the user opened last, the newest first.
void keepRecent(const std::vector<std::string> &ids, const std::filesystem::path &folder = keptFolder());

std::vector<std::string> keptRecent(const std::filesystem::path &folder = keptFolder());

// The Dock loads just the icons it shows, at its own size.
enum class ApplicationIcons { Load, NamesOnly };

// Those that are installed and the menus show, in the order of their names. It reads the disk.
std::vector<Application> installedApplications(ApplicationIcons icons = ApplicationIcons::Load);

// The applications that are installed, on a thread of its own.
// shortcut: their icons follow another theme once something is installed or the header starts again; read
// them on "changed::icon-theme" if themes are ever changed often.
class ApplicationService final {
    public:
    // Called on the main thread, in the order of their names, and again after one is installed or removed.
    using Handler = std::function<void(const std::vector<Application> &)>;

    explicit ApplicationService(Handler changed, ApplicationIcons icons = ApplicationIcons::Load);

    ~ApplicationService();

    ApplicationService(const ApplicationService &) = delete;

    ApplicationService &operator=(const ApplicationService &) = delete;

    void open(const std::string &id);

    private:
    void read() const;

    const std::shared_ptr<Handler> handler_;
    const ApplicationIcons icons_;
    ServiceLoop loop_;
};

} // namespace dewmorph
