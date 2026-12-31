//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Applications/ApplicationService.h"
#include "Services/ServiceLoop.h"
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dewmorph {

// What an application is installed with, and removed with.
struct Package {
    enum class Source : uint8_t { System, Flatpak, UserFlatpak };

    Source source = Source::System;
    // As who installs it calls it.
    std::string name{};
    // The one that is opened. With an installed one its icon is there, and otherwise it is in `icon`.
    Application application{};
    // Of the rest that come in it.
    std::vector<std::string> others{};
    std::string version{};
    std::string summary{};
    // Installed, in bytes, or nothing while it is not.
    uint64_t size = 0;
    std::string icon{};
    bool isInstalled = false;
};

// What installing or removing one does.
struct PackageChange {
    bool isInstalling = false;
    // In bytes: what there is to download, or what is free afterwards.
    uint64_t size = 0;
    // What comes or goes with it.
    std::vector<std::string> others{};
    // What is installed and cannot be without it.
    std::vector<std::string> neededBy{};
    // Why it cannot be done, or empty.
    std::string problem{};

    bool operator==(const PackageChange &) const = default;
};

struct PackagesState {
    bool isRead = false;
    // Whether there is a list of those that can be installed.
    bool hasCatalog = true;
    std::vector<Package> installed{};
    // Of those that can be installed, the ones that have what was looked for.
    std::string wanted{};
    std::vector<Package> found{};
    // Of the last one that it was asked for.
    std::string asked{};
    std::optional<PackageChange> change{};
    // The one that is being installed or removed, or none.
    std::string changing{};
    // Of the last change, and of which one it was.
    std::string problem{};
    std::string refused{};
};

// What `pacman -Qo` writes, "/a/b.desktop is owned by one 1.2-3": the package of each file.
std::map<std::string, std::string> readOwners(std::string_view text);

// What `pacman -Qi` writes.
std::map<std::string, Package> readPackages(std::string_view text);

// What `pacman --print` writes with "%n %s", and what it says when it cannot be done.
PackageChange readChange(const std::string &name, std::string_view text, std::string_view problem);

// As "46.0 MB" or "12.34 MiB", in bytes.
uint64_t bytesOf(std::string_view size);

// A list of applications of AppStream, a part of it each time.
class CatalogReader final {
    public:
    // The languages of the user, the first one first.
    CatalogReader(std::vector<std::string> languages, std::vector<Package> &all);

    ~CatalogReader();

    CatalogReader(const CatalogReader &) = delete;

    CatalogReader &operator=(const CatalogReader &) = delete;

    // False once there is something in it that is not of one.
    bool read(std::string_view part);

    private:
    struct Parser;
    const std::unique_ptr<Parser> parser_;
};

// As systemd writes a text in the name of a unit.
std::string escapedForUnit(std::string_view text);

// The applications of the computer, to remove them and to install others: those of pacman, and those of
// Flatpak only to remove them. All of it is on a thread of its own. pacman runs in
// `dewmorph-package@.service`, for which systemd asks for the administrator, and it goes on without whoever
// asked for it: one that is left half done would have to be mended by hand.
class PackageService final {
    public:
    // Called on the main thread.
    using Handler = std::function<void(const PackagesState &)>;

    explicit PackageService(Handler changed);

    ~PackageService();

    PackageService(const PackageService &) = delete;

    PackageService &operator=(const PackageService &) = delete;

    // In the ones that can be installed.
    void find(const std::string &text);

    // What it would do, which `change` of the state gets.
    void ask(const Package &package);

    // Installs one that is not, and removes one that is.
    void change(const Package &package);

    private:
    void read();

    void readCatalog();

    void loadIcon(const std::string &text, size_t index);

    void end(const Package &package, const std::string &problem);

    void publish();

    const std::shared_ptr<Handler> handler_;
    PackagesState state_;
    // The same ones, for them to be found as those that are installed.
    std::vector<Package> catalog_;
    std::vector<Application> names_;
    bool hasReadCatalog_ = false;
    ServiceLoop loop_;
};

} // namespace dewmorph
