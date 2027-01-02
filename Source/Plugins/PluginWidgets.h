//
//  Created by niihuel on 2027/01/02.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Morphglass/Views/Widget/Widget.h"
#include "Plugins/PluginTypes.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace morphglass {
class Button;
} // namespace morphglass

namespace dewmorph {

// What the press of a widget of a plugin asks for.
struct PluginPress {
    std::string plugin;
    std::string action;
    std::string value;
    // Of Dewmorph.
    std::string shellAction;

    bool operator==(const PluginPress &) const = default;
};

// In one line, for the program of the desktop to tell the shell.
std::string lineOf(const PluginPress &press);

// None when it is not one.
std::optional<PluginPress> pressOf(const std::string &line);

using PluginPressHandler = std::function<void(const PluginPress &press)>;

// What a plugin says that is in one of its widgets, made of the components of the kit. It changes in place.
class PluginWidgetView final : public morphglass::View {
    public:
    // Without `isFull` it has no background, for a widget that steps back.
    static std::shared_ptr<PluginWidgetView> create(
        PluginManifest manifest,
        PluginWidget widget,
        morphglass::WidgetFamily family,
        bool isFull,
        PluginPressHandler press
    );

    // For a row of its menu, as tall as its content, which reaches its sides.
    static std::shared_ptr<PluginWidgetView> createRow(const PluginManifest &manifest, PluginPressHandler press);

    // JSON, which waits while a button of it is pressed.
    void setContent(const std::string &content);

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    private:
    PluginWidgetView() = default;

    void rebuild();

    PluginManifest manifest_;
    PluginWidget widget_;
    morphglass::WidgetFamily family_ = morphglass::WidgetFamily::Small;
    bool isFull_ = true;
    bool isRow_ = false;
    PluginPressHandler press_;
    std::string content_;
    std::shared_ptr<morphglass::View> background_;
    std::shared_ptr<morphglass::View> root_;
    std::vector<std::shared_ptr<morphglass::Button>> buttons_;
};

// The widgets of the plugins that are on, for a board. Each is "plugin:ID/WIDGET" in it.
class PluginWidgets final : public std::enable_shared_from_this<PluginWidgets> {
    public:
    static std::shared_ptr<PluginWidgets> create(PluginPressHandler press);

    // Whether there are others, and the board must be given them.
    bool setPlugins(std::vector<PluginManifest> plugins);

    void setContent(const std::string &kind, const std::string &content);

    std::vector<morphglass::Widget> widgets() const;

    // A press of one, and not of a button in it.
    void press(const std::string &kind) const;

    static std::string kindOf(const PluginManifest &plugin, const PluginWidget &widget);

    private:
    explicit PluginWidgets(PluginPressHandler press) : press_(std::move(press)) {}

    const PluginPressHandler press_;
    std::vector<PluginManifest> plugins_;
    std::map<std::string, std::string> contents_;
    // Those that show one, by its kind.
    std::vector<std::pair<std::string, std::weak_ptr<PluginWidgetView>>> views_;
};

} // namespace dewmorph
