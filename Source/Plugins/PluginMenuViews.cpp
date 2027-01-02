//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Plugins/PluginMenuViews.h"
#include "Language/Language.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/SegmentedControl/SegmentedControl.h"
#include "Morphglass/Views/ShapeView/ShapeView.h"
#include "Plugins/PluginView.h"
#include "Plugins/PluginWidgets.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace dewmorph {
namespace {
using namespace morphglass;

// MenuController already applies panelMargin = 7, so 7 + 7 = 14pt total inner padding.
constexpr double horizontalPadding = 7;
constexpr double panelMargin = 7;
constexpr double headerHeight = 46;
constexpr double headerTop = 8;
constexpr double headerBottom = 6;
constexpr double headerGap = 2;
constexpr double headerTitleSize = 13.5;
constexpr double headerSubtitleSize = 12.0;
constexpr double headerButtonHeight = 28;
constexpr double headerButtonPadding = 12;
constexpr double headerButtonTextSize = 13.0;
constexpr double headerButtonIconSize = 11.0;

constexpr double segmentedHeight = 38;
constexpr double segmentedControlHeight = 32;
constexpr double segmentedTop = 4;
constexpr double segmentedBottom = 2;

constexpr double footerHeight = 30;
constexpr double footerTextSize = 13.0;
constexpr double footerIconSize = 13.0;

// Compact header with title, subtitle, and trailing capsule action button (Start / Stop).
class PluginHeaderView final : public View {
    public:
    static std::shared_ptr<PluginHeaderView> create() {
        std::shared_ptr<PluginHeaderView> view(new PluginHeaderView());
        view->title_ = std::make_shared<Label>();
        view->title_->setFont(Font::systemFont(headerTitleSize, FontWeight::Semibold));
        view->title_->setTextColor(Color::label());
        view->title_->setNumberOfLines(1);
        view->addSubview(view->title_);

        view->subtitle_ = std::make_shared<Label>();
        view->subtitle_->setFont(Font::systemFont(headerSubtitleSize, FontWeight::Regular));
        view->subtitle_->setTextColor(Color::secondaryLabel());
        view->subtitle_->setNumberOfLines(1);
        view->addSubview(view->subtitle_);

        view->button_ = std::make_shared<Button>();
        view->button_->addAction(
            [self = view.get()](const auto &) {
                if (self->onPress_) {
                    self->onPress_();
                }
            },
            ControlEvent::TouchUpInside
        );
        view->addSubview(view->button_);
        return view;
    }

    void update(const PluginMenuRow &row, std::function<void()> onPress) {
        title_->setText(tr(row.title));
        subtitle_->setText(tr(row.detail));
        onPress_ = std::move(onPress);

        ButtonConfiguration config;
        config.cornerRadius = ButtonConfiguration::capsule;
        config.title = tr(row.buttonTitle);
        config.titleFont = Font::systemFont(headerButtonTextSize, FontWeight::Semibold);
        config.contentInsets = {4, headerButtonPadding, 4, headerButtonPadding};
        if (row.buttonProminent) {
            config.backgroundColor = row.tint ? pluginColor(*row.tint) : Color::tintColor();
            config.foregroundColor = Color::white();
        } else {
            config.backgroundColor = Color::secondarySystemFill();
            config.foregroundColor = Color::label();
        }
        if (!row.buttonIcon.empty()) {
            config.image = Image::systemNamed(
                row.buttonIcon,
                ImageSymbolConfiguration::withPointSize(headerButtonIconSize, ImageSymbolWeight::Semibold)
            );
            config.imagePadding = 4;
        }
        button_->setConfiguration(config);
        button_->setEnabled(row.buttonEnabled);
        button_->setAlpha(row.buttonEnabled ? 1.0 : 0.45);
        button_->setHidden(row.buttonTitle.empty());
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, headerHeight};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double width = bounds().size.width;
        const double height = bounds().size.height;
        double buttonWidth = 0;
        if (!button_->isHidden()) {
            const auto fit = button_->sizeThatFits({width, headerButtonHeight});
            buttonWidth = std::ceil(fit.width);
            button_->setFrame({
                width - horizontalPadding - buttonWidth,
                (height - headerButtonHeight) / 2,
                buttonWidth,
                headerButtonHeight
            });
        }
        const double textWidth =
            std::max(0.0, width - 2 * horizontalPadding - (buttonWidth > 0 ? buttonWidth + 10 : 0));
        const double h1 = std::ceil(title_->sizeThatFits({textWidth, height}).height);
        const double h2 = std::ceil(subtitle_->sizeThatFits({textWidth, height}).height);
        const bool hasSubtitle = !subtitle_->text().empty();
        const double total = h1 + (hasSubtitle ? headerGap + h2 : 0);
        const double top = std::max(headerTop, (height - total) / 2);
        title_->setFrame({horizontalPadding, top, textWidth, h1});
        subtitle_->setHidden(!hasSubtitle);
        subtitle_->setFrame({horizontalPadding, top + h1 + headerGap, textWidth, h2});
    }

    private:
    PluginHeaderView() = default;

    std::shared_ptr<Label> title_;
    std::shared_ptr<Label> subtitle_;
    std::shared_ptr<Button> button_;
    std::function<void()> onPress_;
};

// Capsule segmented duration picker using Morphglass's native SegmentedControl.
class PluginSegmentedView final : public View {
    public:
    static std::shared_ptr<PluginSegmentedView> create() {
        std::shared_ptr<PluginSegmentedView> view(new PluginSegmentedView());
        // Native Morphglass capsule track + hairline rim behind SegmentedControl so it stays crisp over
        // dark and light Liquid Glass popovers (matching macOS 27's lifted track).
        view->track_ = ShapeView::create(
            Shape::capsule(),
            Color::dynamic([](const TraitCollection &traits) {
                return traits.userInterfaceStyle == UserInterfaceStyle::Dark
                           ? Color::white().withAlphaComponent(0.08F)
                           : Color::black().withAlphaComponent(0.06F);
            })
        );
        view->track_->setStroke(Color::dynamic([](const TraitCollection &traits) {
            return traits.userInterfaceStyle == UserInterfaceStyle::Dark
                       ? Color::white().withAlphaComponent(0.14F)
                       : Color::black().withAlphaComponent(0.10F);
        }));
        view->track_->setStrokeStyle({.lineWidth = 1.0, .isInside = true});
        view->track_->setUserInteractionEnabled(false);
        view->addSubview(view->track_);

        view->control_ = std::make_shared<SegmentedControl>();
        view->control_->addAction(
            [self = view.get()](const auto &) {
                const auto index = self->control_->selectedSegmentIndex();
                if (index && *index < self->options_.size() && self->onSelect_) {
                    self->onSelect_(*index, self->options_[*index]);
                }
            },
            ControlEvent::ValueChanged
        );
        view->addSubview(view->control_);
        return view;
    }

    void update(const PluginMenuRow &row, std::function<void(size_t, const std::string &)> onSelect) {
        onSelect_ = std::move(onSelect);
        if (options_ != row.options) {
            options_ = row.options;
            std::vector<Segment> segments;
            segments.reserve(options_.size());
            for (const std::string &option : options_) {
                Segment seg;
                if (option == "∞") {
                    if (auto img = Image::systemNamed(
                            "infinity",
                            ImageSymbolConfiguration::withPointSize(12, ImageSymbolWeight::Medium)
                        )) {
                        seg.image = std::move(img);
                    } else {
                        seg.title = option;
                    }
                } else {
                    seg.title = tr(option);
                }
                segments.push_back(std::move(seg));
            }
            control_->setSegments(std::move(segments));
            control_->setApportionsSegmentWidthsByContent(false);
        }
        if (!options_.empty()) {
            const size_t clamped = std::min(row.selectedIndex, options_.size() - 1);
            const bool animate = window() != nullptr && control_->selectedSegmentIndex().has_value();
            if (control_->selectedSegmentIndex() != clamped) {
                control_->setSelectedSegmentIndex(clamped, animate);
            }
        }
        control_->setEnabled(row.isEnabled);
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, segmentedHeight};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double width = bounds().size.width;
        const lightmorph::Rect frame{
            horizontalPadding,
            segmentedTop,
            std::max(0.0, width - 2 * horizontalPadding),
            segmentedControlHeight
        };
        track_->setFrame(frame);
        control_->setFrame(frame);
    }

    private:
    PluginSegmentedView() = default;

    std::shared_ptr<ShapeView> track_;
    std::shared_ptr<SegmentedControl> control_;
    std::vector<std::string> options_;
    std::function<void(size_t, const std::string &)> onSelect_;
};

// Footer row with leading Settings disclosure toggle and trailing Quit button.
class PluginFooterView final : public View {
    public:
    static std::shared_ptr<PluginFooterView> create() {
        std::shared_ptr<PluginFooterView> view(new PluginFooterView());
        view->primary_ = std::make_shared<Button>();
        view->primary_->addAction(
            [self = view.get()](const auto &) {
                if (self->onPrimary_) {
                    self->onPrimary_();
                }
            },
            ControlEvent::TouchUpInside
        );
        view->addSubview(view->primary_);

        view->secondary_ = std::make_shared<Button>();
        view->secondary_->addAction(
            [self = view.get()](const auto &) {
                if (self->onSecondary_) {
                    self->onSecondary_();
                }
            },
            ControlEvent::TouchUpInside
        );
        view->addSubview(view->secondary_);
        return view;
    }

    void update(
        const PluginMenuRow &row, std::function<void()> onPrimary, std::function<void()> onSecondary
    ) {
        onPrimary_ = std::move(onPrimary);
        onSecondary_ = std::move(onSecondary);

        ButtonConfiguration left;
        left.title = tr(row.title);
        left.titleFont = Font::systemFont(footerTextSize, FontWeight::Regular);
        left.foregroundColor = Color::label();
        left.backgroundColor = Color::clear();
        left.contentInsets = {2, 0, 2, 0};
        if (!row.icon.empty()) {
            left.image = Image::systemNamed(
                row.icon, ImageSymbolConfiguration::withPointSize(footerIconSize, ImageSymbolWeight::Regular)
            );
            left.imagePadding = 5;
        }
        primary_->setConfiguration(left);
        primary_->setHidden(row.title.empty());

        ButtonConfiguration right;
        right.title = tr(row.secondaryTitle);
        right.titleFont = Font::systemFont(footerTextSize, FontWeight::Regular);
        right.foregroundColor = Color::label();
        right.backgroundColor = Color::clear();
        right.contentInsets = {2, 0, 2, 0};
        secondary_->setConfiguration(right);
        secondary_->setHidden(row.secondaryTitle.empty());
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, footerHeight};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const double width = bounds().size.width;
        const double height = bounds().size.height;
        if (!primary_->isHidden()) {
            const auto fit = primary_->sizeThatFits({width, height});
            primary_->setFrame({horizontalPadding, (height - fit.height) / 2, std::ceil(fit.width), fit.height});
        }
        if (!secondary_->isHidden()) {
            const auto fit = secondary_->sizeThatFits({width, height});
            secondary_->setFrame({
                width - horizontalPadding - std::ceil(fit.width),
                (height - fit.height) / 2,
                std::ceil(fit.width),
                fit.height
            });
        }
    }

    private:
    PluginFooterView() = default;

    std::shared_ptr<Button> primary_;
    std::shared_ptr<Button> secondary_;
    std::function<void()> onPrimary_;
    std::function<void()> onSecondary_;
};

std::string eachLineTranslated(const std::string &text) {
    std::istringstream lines(text);
    std::string result;
    for (std::string line; std::getline(lines, line);) {
        result += (result.empty() ? "" : "\n") + std::string(tr(line));
    }
    return result;
}

std::function<void()> makeActionCallback(
    const std::string &pluginId,
    const std::string &rowId,
    const std::string &shellAction,
    const std::string &value,
    bool closesMenu,
    const PluginActions &actions,
    const std::function<void(const std::string &)> &hear,
    const std::function<void()> &close
) {
    return [pluginId, rowId, shellAction, value, closesMenu, actions, hear, close] {
        if (shellAction == "disable-plugin") {
            if (close) {
                close();
            }
            if (actions.invoke) {
                actions.invoke(pluginId, rowId, value);
            }
            if (actions.setEnabled) {
                actions.setEnabled(pluginId, false);
            }
            return;
        }
        if (!shellAction.empty()) {
            if (close) {
                close();
            }
            if (hear) {
                // Its own page.
                hear(shellAction == "plugin-settings" ? "settings plugins " + pluginId : shellAction);
            }
            return;
        }
        if (closesMenu && close) {
            close();
        }
        if (actions.invoke) {
            actions.invoke(pluginId, rowId, value);
        }
    };
}

} // namespace

std::vector<MenuSection> pluginMenu(
    const PluginItem &item,
    const PluginActions &actions,
    const std::function<void(const std::string &shellAction)> &hear,
    PluginMenuCache *cache,
    const std::function<void()> &close
) {
    using Kind = MenuRow::Kind;
    std::vector<MenuSection> sections;
    sections.reserve(item.menu.size());
    const std::string &pluginId = item.manifest.id;
    const PluginPressHandler press = [actions, hear, close](const PluginPress &asked) {
        makeActionCallback(
            asked.plugin, asked.action, asked.shellAction, asked.value, false, actions, hear, close
        )();
    };
    for (const PluginMenuSection &srcSection : item.menu) {
        MenuSection dst{.title = tr(srcSection.title), .id = srcSection.id};
        for (const PluginMenuRow &src : srcSection.rows) {
            MenuRow row;
            row.id = src.id;
            row.title = tr(src.title);
            row.detail = tr(src.detail);
            row.value = tr(src.value);
            row.icon = src.icon;
            row.symbol = src.symbol;
            row.isOn = src.isOn;
            row.isEnabled = src.isEnabled;
            if (src.tint) {
                row.tint = pluginColor(*src.tint);
            }
            switch (src.kind) {
                case PluginMenuRow::Kind::Header: {
                    auto view = cache ? cache->getOrCreate<PluginHeaderView>(src.id)
                                      : PluginHeaderView::create();
                    const std::string btnId = src.buttonId.empty() ? src.id : src.buttonId;
                    view->update(
                        src,
                        makeActionCallback(
                            pluginId, btnId, src.shellAction, "", src.closesMenu, actions, hear, close
                        )
                    );
                    row.kind = Kind::View;
                    row.title.clear();
                    row.detail.clear();
                    row.value.clear();
                    row.icon.clear();
                    row.tint.reset();
                    row.view = std::move(view);
                    break;
                }
                case PluginMenuRow::Kind::Segmented: {
                    auto view = cache ? cache->getOrCreate<PluginSegmentedView>(src.id)
                                      : PluginSegmentedView::create();
                    view->update(src, [pluginId, rowId = src.id, invoke = actions.invoke](
                                          size_t, const std::string &value
                                      ) {
                        if (invoke) {
                            invoke(pluginId, rowId, value);
                        }
                    });
                    row.kind = Kind::View;
                    row.title.clear();
                    row.detail.clear();
                    row.value.clear();
                    row.icon.clear();
                    row.tint.reset();
                    row.view = std::move(view);
                    break;
                }
                case PluginMenuRow::Kind::Footer: {
                    auto view = cache ? cache->getOrCreate<PluginFooterView>(src.id)
                                      : PluginFooterView::create();
                    const std::string secId = src.secondaryId.empty() ? src.id + "-secondary" : src.secondaryId;
                    view->update(
                        src,
                        makeActionCallback(
                            pluginId, src.id, "", "", src.closesMenu, actions, hear, close
                        ),
                        makeActionCallback(
                            pluginId,
                            secId,
                            src.shellAction,
                            "",
                            src.secondaryClosesMenu,
                            actions,
                            hear,
                            close
                        )
                    );
                    row.kind = Kind::View;
                    row.title.clear();
                    row.detail.clear();
                    row.value.clear();
                    row.icon.clear();
                    row.tint.reset();
                    row.view = std::move(view);
                    break;
                }
                case PluginMenuRow::Kind::PopUp:
                    row.kind = Kind::PopUp;
                    row.isCompact = true;
                    row.options = src.options;
                    row.choose = [pluginId, rowId = src.id, options = src.options, invoke = actions.invoke](
                                     size_t index
                                 ) {
                        if (invoke && index < options.size()) {
                            invoke(pluginId, rowId, options[index]);
                        }
                    };
                    break;
                case PluginMenuRow::Kind::View: {
                    auto view = cache ? cache->getOrCreate<PluginWidgetView>(src.id, item.manifest, press)
                                      : PluginWidgetView::createRow(item.manifest, press);
                    view->setContent(src.content);
                    row.kind = Kind::View;
                    row.height = std::ceil(
                        view->sizeThatFits({MenuController::width - 2 * panelMargin, MenuController::maximumHeight})
                            .height
                    );
                    row.view = std::move(view);
                    break;
                }
                case PluginMenuRow::Kind::Title:
                    row.kind = Kind::Title;
                    row.detail = eachLineTranslated(src.detail);
                    if (src.hasSwitch) {
                        row.action = makeActionCallback(
                            pluginId, src.id, src.shellAction, src.isOn ? "off" : "on", false, actions, hear, close
                        );
                    }
                    break;
                case PluginMenuRow::Kind::Property:
                    row.kind = Kind::Property;
                    break;
                case PluginMenuRow::Kind::Note:
                    row.kind = Kind::Note;
                    row.isPlain = true;
                    row.isCompact = true;
                    break;
                case PluginMenuRow::Kind::Switch:
                    row.kind = Kind::Switch;
                    row.isCompact = true;
                    row.action = makeActionCallback(
                        pluginId,
                        src.id,
                        src.shellAction,
                        src.isOn ? "off" : "on",
                        src.closesMenu,
                        actions,
                        hear,
                        close
                    );
                    break;
                case PluginMenuRow::Kind::Choice:
                    row.kind = Kind::Choice;
                    row.action = makeActionCallback(
                        pluginId, src.id, src.shellAction, "", src.closesMenu, actions, hear, close
                    );
                    if (row.icon.empty() && row.symbol.empty()) {
                        row.isPlain = true;
                    }
                    break;
                case PluginMenuRow::Kind::Button:
                    row.kind = Kind::Button;
                    row.action = makeActionCallback(
                        pluginId, src.id, src.shellAction, "", src.closesMenu, actions, hear, close
                    );
                    break;
            }
            dst.rows.push_back(std::move(row));
        }
        sections.push_back(std::move(dst));
    }
    return sections;
}

} // namespace dewmorph
