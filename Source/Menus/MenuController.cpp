//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Menus/MenuController.h"
#include "ControlCenter/SliderRow.h"
#include "Appearance/Accent.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Text/AttributedString/AttributedString.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Gestures/TapGestureRecognizer/TapGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/ContentConfiguration/HostingConfiguration.h"
#include "Morphglass/Views/GradientView/GradientView.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Menus/TileSymbols.h"
#include "Status/StatusIcons.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <iterator>
#include <ranges>
#include <sstream>
#include <tuple>
#include <utility>

namespace dewmorph {
namespace {
using namespace morphglass;
using Kind = MenuRow::Kind;
using Mark = MenuRow::Mark;

constexpr double margin = 8;
constexpr double rowRadius = MenuController::cornerRadius - margin;
constexpr double circleSide = 28;
constexpr double circleSymbol = 14;
constexpr double textAfterCircle = 10;
constexpr double lockSymbol = 12;
constexpr double backSymbol = 13;
constexpr double backWidth = 20;
constexpr double switchScale = 0.76;
// 36 points wide.
constexpr double formSwitchScale = 0.5625;
// Commands are as low as in the menus of a Mac, and the other rows as in its Control Center.
constexpr double commandText = 13;
constexpr double commandMargin = 5;
constexpr double iconSymbol = 13;
constexpr double iconWidth = 18;
constexpr double textAfterIcon = 8;
// It is drawn larger than the others.
constexpr double checkSymbol = 11;
constexpr double lineMargin = 5;
constexpr double fieldGap = 12;
// Of a panel, on those of a Mac: every group has the same room over it and under it, and a line between them.
constexpr double panelMargin = 7;
constexpr double panelInset = 7;
constexpr double panelRoom = 5.5;
constexpr double panelTitle = 32;
constexpr double panelDetail = 17.5;
constexpr double panelRow = 32;
constexpr double panelTallRow = 40;
constexpr double panelCommand = 22;
constexpr double panelCircle = 26;
// What fills one that is off is seen over dark glass too.
constexpr double panelCircleAlpha = 0.12;
constexpr double panelTextAfterCircle = 8.5;
constexpr double panelSmallText = 12;
constexpr double panelSwitch = 54;
constexpr double panelChevron = 11;
// Of the symbols that are drawn in points of the header.
constexpr double panelSymbol = 15;
constexpr double panelWiFi = 12.5;
constexpr double cardRowMargin = 7;
// Of a form: as wide as the settings of a Mac get, with what is small in it.
constexpr double formWidth = 702;
constexpr double formMargin = 20;
// Its rows are twice as tall as the curve of a corner, which would be tighter where it did not fit.
constexpr double formRadius = 13;
constexpr double formRowMargin = 11;
constexpr double formTileMargin = 16.5;
constexpr double formCheckMargin = 13.5;
constexpr double formPushMargin = 10;
// The middle of the first line of a row, where what is at its end goes when there are more.
constexpr double formFirstLine = 18.5;
constexpr double formTileTop = 12;
constexpr double formViewHeight = 40;
constexpr double formGap = 10;
// Under the bar of the window.
constexpr double formTop = 10;
// Under what is pinned at the top.
constexpr double formPinnedTop = 20;
// Over the name of a section, and under it.
constexpr double formTitleTop = 32;
constexpr double formTitleBottom = 10;
// Of the text and the lines, from the edges of the card.
constexpr double formInset = 10;
constexpr double formIconWidth = 24;
constexpr double formTileWidth = 38;
// Of the larger ones, which begin where the text of the other rows does.
constexpr double formLargeTile = 26;
constexpr double formCheckStart = 3.5;
constexpr double formCheckTile = 27.5;
constexpr double formCheckWidth = 53;
constexpr double formChevron = 10;
constexpr double formDetailGap = 1.5;
constexpr double formDot = 8;
constexpr double pushHeight = 24;
constexpr double pushRadius = 6;
constexpr double popUpCircle = 20;
constexpr double formSmallText = 11;
// What it has beside its symbols, which are the ones that end where the other rows do.
constexpr double sliderEnd = 16;
constexpr double imageSide = 26;
constexpr double litTime = 1.2;
constexpr float litAlpha = 0.35F;
// A context menu's room for the corners, in the kit.
constexpr double indicatorInset = 24;

// Whether the cell of one shows the other as it is. The switch is told apart, for it to move.
bool looksLike(const MenuRow &one, const MenuRow &other) {
    const auto look = [](const MenuRow &row) {
        return std::tuple(
            row.kind,
            row.title,
            row.detail,
            row.detailName,
            row.height,
            // It is written there already.
            row.kind == Kind::Field ? std::string() : row.value,
            row.placeholder,
            row.isWrong,
            row.symbol,
            row.strength,
            row.icon,
            row.tile.has_value(),
            row.tint,
            row.dot.has_value(),
            row.button,
            row.hidesIcon,
            row.isPlain,
            row.mark,
            row.isPage,
            row.details != nullptr,
            row.kind != Kind::Title && row.kind != Kind::Switch && row.kind != Kind::Check && row.isOn,
            row.isEnabled,
            row.isCompact,
            row.image,
            row.options,
            row.beside.size()
        );
    };
    return look(one) == look(other);
}

// Of a section, whose title no menu starts like this.
std::string identifierOf(const MenuSection &section, size_t index) {
    if (!section.title.empty()) {
        return section.title;
    }
    return "\n" + (section.id.empty() ? std::to_string(index) : section.id);
}

bool hasTitle(const std::optional<std::string> &section) {
    return section && !section->starts_with('\n');
}

bool canBePressed(const MenuRow *row) {
    return row && row->isEnabled && row->kind != Kind::Title && row->kind != Kind::Password &&
           row->kind != Kind::Field && row->kind != Kind::Note && row->kind != Kind::Switch &&
           row->kind != Kind::Check && row->button.empty() && (row->action || row->enter);
}

// At the end of a row, as large as it wants.
class EndView final : public View {
    public:
    explicit EndView(std::vector<std::shared_ptr<View>> views) : views_(std::move(views)) {}

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override {
        return {available.width, pushHeight};
    }

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        double end = bounds().size.width;
        for (const auto &view : views_ | std::views::reverse) {
            if (!view->superview()) {
                addSubview(view);
            }
            const auto size = view->sizeThatFits({});
            const double height = std::min(size.height, pushHeight);
            end -= size.width;
            view->setFrame({end, (bounds().size.height - height) / 2, size.width, height});
            end -= fieldGap;
        }
    }

    private:
    const std::vector<std::shared_ptr<View>> views_;
};

// Between the groups of commands.
class LineView final : public View {
    public:
    lightmorph::Size sizeThatFits(lightmorph::Size available) const override {
        return {available.width, 1};
    }
};

// The circle of a row, with the room up to its text.
class CircleView final : public View {
    public:
    explicit CircleView(lightmorph::Size size) : size_(size) {}

    // Its bounds are on their way while a row changes, and the cell places its text by this.
    lightmorph::Size sizeThatFits(lightmorph::Size) const override {
        return size_;
    }

    private:
    const lightmorph::Size size_;
};

std::shared_ptr<View> makeCircle(const MenuRow &row, bool isPanel) {
    const double side = isPanel ? panelCircle : circleSide;
    const auto circle = std::make_shared<View>();
    circle->layer()->setCornerRadius(side / 2);
    circle->setBackgroundColor(
        row.isOn  ? row.color.value_or(accentColor())
        : isPanel ? Color::label().withAlphaComponent(panelCircleAlpha)
                  : Color::secondarySystemFill()
    );
    circle->setTintColor(row.isOn ? Color::white() : Color::label());
    const lightmorph::Rect frame{0, 0, side, side};
    circle->setFrame(frame);
    if (row.strength) {
        const auto wifi = WiFiIcon::create(isPanel ? panelWiFi : circleSymbol);
        wifi->setStrength(*row.strength);
        wifi->setFrame(frame);
        circle->addSubview(wifi);
    } else {
        const auto symbol = std::make_shared<ImageView>();
        symbol->setContentGravity(lightmorph::ContentGravity::Center);
        symbol->setImage(
            Image::systemNamed(
                row.symbol,
                ImageSymbolConfiguration::withPointSize(
                    row.symbol.starts_with("header.") ? panelSymbol : circleSymbol
                )
                    .applying(
                        ImageSymbolConfiguration::withRenderingMode(ImageSymbolRenderingMode::Hierarchical)
                    )
            )
        );
        symbol->setFrame(frame);
        circle->addSubview(symbol);
    }
    const auto room = std::make_shared<CircleView>(
        lightmorph::Size{side + (isPanel ? panelTextAfterCircle : textAfterCircle), side}
    );
    room->addSubview(circle);
    return room;
}

} // namespace

std::shared_ptr<View> makeTile(const std::string &symbol, const Color &color, double side) {
    // A little lighter at the top, as if the light came from there.
    const auto tile = GradientView::create(
        Gradient::linear(
            {{Color::dynamic([color](const TraitCollection &traits) {
                  const auto own = color.components(traits);
                  const auto lit = [](float part) { return part + (1 - part) * 0.14F; };
                  return Color(lit(own.red), lit(own.green), lit(own.blue));
              }),
              0},
             {color, 1}},
            {0.5, 0},
            {0.5, 1}
        )
    );
    tile->setUserInteractionEnabled(false);
    tile->setClipsToBounds(true);
    tile->layer()->setCornerRadius(side * 0.26);
    tile->layer()->setCornerCurve(lightmorph::CornerCurve::Continuous);
    tile->setFrame({0, 0, side, side});
    if (const auto own = makeTileSymbol(symbol, color, side)) {
        tile->addSubview(own);
        return tile;
    }
    const auto icon = std::make_shared<ImageView>(Image::systemNamed(
        symbol, ImageSymbolConfiguration::withPointSize(side * 0.68, ImageSymbolWeight::Medium)
    ));
    icon->setContentGravity(lightmorph::ContentGravity::Center);
    icon->setTintColor(Color::white());
    icon->setFrame({0, 0, side, side});
    tile->addSubview(icon);
    return tile;
}

// The kit's, with the row under the pointer filled as in a menu.
class MenuController::Cell : public CollectionViewListCell {
    public:
    explicit Cell(bool isForm = false) : isForm_(isForm) {}

    protected:
    void didMoveToWindow() override {
        CollectionViewListCell::didMoveToWindow();
        if (!hover_) {
            hover_ = std::make_shared<HoverGestureRecognizer>();
            hover_->addTarget(std::static_pointer_cast<Cell>(shared_from_this()), &Cell::hover);
            addGestureRecognizer(hover_);
        }
    }

    void prepareForReuse() override {
        CollectionViewListCell::prepareForReuse();
        isHovered_ = false;
        isLit_ = false;
    }

    // The list rounds its cards as those of a phone.
    void applyLayoutAttributes(const CollectionViewLayoutAttributes &attributes) override {
        auto own = attributes;
        if (attributes.cornerRadius() > 0) {
            const double radius = isForm_ ? formRadius : rowRadius;
            const auto list = std::make_shared<ListLayoutAttributes>(*attributes.listAttributes());
            list->cornerRadius = radius;
            if (isForm_) {
                list->layoutMargins.leading = formInset;
                list->layoutMargins.trailing = formInset;
            }
            own.setListAttributes(list);
            own.setCornerRadius(radius);
            // The list has rounded the cell already.
            const auto at = [&](CornerMask corner) {
                return contains(attributes.maskedCorners(), corner)
                           ? std::min(radius, attributes.size().height / 2)
                           : 0.0;
            };
            layer()->setCornerRadii(
                {at(CornerMask::MinXMinY),
                 at(CornerMask::MinXMaxY),
                 at(CornerMask::MaxXMaxY),
                 at(CornerMask::MaxXMinY)}
            );
        }
        CollectionViewListCell::applyLayoutAttributes(own);
    }

    void updateConfiguration(const CellConfigurationState &state) override {
        CollectionViewListCell::updateConfiguration(state);
        auto background = BackgroundConfiguration::clear();
        const bool isFilled = state.isHighlighted || (isHovered_ && canBeHovered);
        if (state.isInSidebar) {
            background.cornerRadius = rowRadius;
            background.backgroundColor = isFilled ? Color::tertiarySystemFill() : Color::clear();
        } else {
            background.backgroundColor =
                isLit_    ? accentColor().withAlphaComponent(litAlpha)
                : isBare  ? Color::clear()
                : isForm_ ? formCardColor(state.isHighlighted)
                          : (isFilled ? Color::systemGray4() : Color::systemGroupedBackground())
                                .withAlphaComponent(cardAlpha);
        }
        setBackgroundConfiguration(background);
    }

    public:
    bool canBeHovered = false;
    bool isBare = false;

    void light() {
        isLit_ = true;
        setNeedsUpdateConfiguration();
        litTimer_ = Timer::create(litTime, false, [weak = weak_from_this()](Timer &) {
            if (const auto cell = std::static_pointer_cast<Cell>(weak.lock())) {
                cell->isLit_ = false;
                cell->setNeedsUpdateConfiguration();
            }
        });
    }

    private:
    void hover(HoverGestureRecognizer &gesture) {
        isHovered_ = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        setNeedsUpdateConfiguration();
    }

    const bool isForm_;
    std::shared_ptr<HoverGestureRecognizer> hover_;
    std::shared_ptr<Timer> litTimer_;
    bool isHovered_ = false;
    bool isLit_ = false;
};

// The list makes its cells by their class.
class MenuController::FormCell final : public Cell {
    public:
    FormCell() : Cell(true) {}

    // Those at the sides of a row with several lines, and where the middle of each is.
    std::vector<std::pair<std::shared_ptr<View>, double>> raised;

    protected:
    void layoutSubviews() override {
        Cell::layoutSubviews();
        for (const auto &[view, middle] : raised) {
            if (const auto slot = view->superview()) {
                slot->setCenter({slot->center().x, middle});
            }
        }
    }
};

// Its text begins where that of the rows does.
class MenuController::FormHeader final : public CollectionViewListCell {
    protected:
    void applyLayoutAttributes(const CollectionViewLayoutAttributes &attributes) override {
        auto own = attributes;
        const auto list = std::make_shared<ListLayoutAttributes>(*attributes.listAttributes());
        list->layoutMargins.leading = formInset;
        list->layoutMargins.trailing = formInset;
        own.setListAttributes(list);
        CollectionViewListCell::applyLayoutAttributes(own);
    }
};

// As high as it is told, with its text where that of its panel is.
class MenuController::PanelCell final : public Cell {
    public:
    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        if (height <= 0) {
            return Cell::sizeThatFits(size);
        }
        if (growsToFit) {
            return {size.width, std::max(height, Cell::sizeThatFits(size).height)};
        }
        return {size.width, height};
    }

    double height = 0;
    bool growsToFit = false;
    std::function<void()> tell;

    protected:
    void didMoveToWindow() override {
        Cell::didMoveToWindow();
        if (!other_) {
            other_ = std::make_shared<TapGestureRecognizer>();
            other_->setButtonMaskRequired(EventButtonMask::Secondary);
            // A finger has no buttons, and would count as this one.
            other_->setAllowedPointerKinds({PointerKind::Mouse});
            other_->addTarget(std::static_pointer_cast<PanelCell>(shared_from_this()), &PanelCell::press);
            addGestureRecognizer(other_);
        }
    }

    void applyLayoutAttributes(const CollectionViewLayoutAttributes &attributes) override {
        auto own = attributes;
        const auto list = std::make_shared<ListLayoutAttributes>(*attributes.listAttributes());
        list->layoutMargins.leading = panelInset;
        list->layoutMargins.trailing = panelInset;
        own.setListAttributes(list);
        Cell::applyLayoutAttributes(own);
    }

    private:
    void press(TapGestureRecognizer &) {
        if (tell) {
            // The row may go with what it opens.
            const auto act = tell;
            act();
        }
    }

    std::shared_ptr<TapGestureRecognizer> other_;
};

// The line over a group of a panel, and the name of the group if it has one.
class MenuController::PanelHeader final : public CollectionViewListCell {
    public:
    void setTitle(const std::string &title) {
        if (!label_) {
            line_ = std::make_shared<View>();
            line_->setBackgroundColor(Color::separator());
            addSubview(line_);
            label_ = std::make_shared<Label>();
            label_->setFont(Font::systemFont(panelSmallText, FontWeight::Semibold));
            label_->setTextColor(Color::secondaryLabel());
            addSubview(label_);
        }
        label_->setText(title);
        setNeedsLayout();
    }

    lightmorph::Size sizeThatFits(lightmorph::Size size) const override {
        return {size.width, 2 * panelRoom + (label_ && !label_->text().empty() ? panelCommand : 0)};
    }

    protected:
    void layoutSubviews() override {
        CollectionViewListCell::layoutSubviews();
        if (label_) {
            const double width = bounds().size.width - 2 * panelInset;
            line_->setFrame({panelInset, panelRoom - 0.5, width, 1});
            label_->setFrame({panelInset, 2 * panelRoom, width, panelCommand});
        }
    }

    private:
    std::shared_ptr<View> line_;
    std::shared_ptr<Label> label_;
};

// It can be written in as soon as it is there.
class MenuController::PasswordField final : public TextField {
    public:
    explicit PasswordField(std::string row) : row(std::move(row)) {}

    const std::string row;

    protected:
    void didMoveToWindow() override {
        TextField::didMoveToWindow();
        if (window()) {
            becomeFirstResponder();
        }
    }
};

// What is asked for, and at its end where it is written.
class MenuController::FieldView final : public View {
    public:
    FieldView() {
        title->setFont(Font::systemFont(commandText));
        field->setFont(Font::systemFont(commandText));
        field->setTextAlignment(TextAlignment::Right);
    }

    void build() {
        addSubview(title);
        addSubview(field);
    }

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override {
        return {available.width, std::ceil(field->sizeThatFits(available).height)};
    }

    // While it is being written it is not right yet, which is no reason to say so.
    void color() {
        field->setTextColor(isWrong && !field->isEditing() ? Color::systemRed() : Color::label());
    }

    const std::shared_ptr<Label> title = std::make_shared<Label>();
    const std::shared_ptr<TextField> field = std::make_shared<TextField>();
    bool isWrong = false;

    protected:
    void layoutSubviews() override {
        View::layoutSubviews();
        const auto size = bounds().size;
        const double name = std::ceil(title->sizeThatFits(size).width);
        title->setFrame({0, 0, name, size.height});
        field->setFrame({name + fieldGap, 0, std::max(0.0, size.width - name - fieldGap), size.height});
    }
};

// The choice, and a circle with the arrows at its end.
class MenuController::PopUp final : public Button {
    public:
    PopUp() {
        circle_->setUserInteractionEnabled(false);
        circle_->setBackgroundColor(buttonFill());
        circle_->layer()->setCornerRadius(popUpCircle / 2);
        arrows_->setImage(
            Image::systemNamed(
                "chevron.up.chevron.down",
                ImageSymbolConfiguration::withPointSize(9.5, ImageSymbolWeight::Semibold)
            )
        );
        arrows_->setContentGravity(lightmorph::ContentGravity::Center);
        arrows_->setTintColor(Color::label());
        arrows_->setFrame({0, 0, popUpCircle, popUpCircle});
    }

    protected:
    void layoutSubviews() override {
        Button::layoutSubviews();
        if (!circle_->superview()) {
            circle_->addSubview(arrows_);
            addSubview(circle_);
        }
        const auto size = bounds().size;
        circle_->setFrame(
            {size.width - popUpCircle, (size.height - popUpCircle) / 2, popUpCircle, popUpCircle}
        );
    }

    private:
    const std::shared_ptr<View> circle_ = std::make_shared<View>();
    const std::shared_ptr<ImageView> arrows_ = std::make_shared<ImageView>();
};

// Of what can be pressed on a card, and of the tracks there.
Color MenuController::buttonFill() {
    return Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark
                   ? Color::white().withAlphaComponent(0.1F)
                   : Color::black().withAlphaComponent(0.07F);
    });
}

Color MenuController::formCardColor(bool isPressed) {
    return Color::dynamic([isPressed](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark
                   ? Color::white().withAlphaComponent(isPressed ? 0.08F : 0.033F)
                   : Color::black().withAlphaComponent(isPressed ? 0.08F : 0.031F);
    });
}

Color MenuController::formBackground() {
    return Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? tintedGray(28)
                                                                     : Color(0.933F, 0.941F, 0.961F);
    });
}

void MenuController::viewDidLoad() {
    ViewController::viewDidLoad();
    // The sizes of a menu: 15 points, and 12 for what is small.
    TraitCollection small;
    small.preferredContentSizeCategory = ContentSizeCategory::Small;
    setTraitOverrides(small);

    const auto self = [weak = weak_from_this()] {
        return std::static_pointer_cast<MenuController>(weak.lock());
    };
    list_ = std::make_shared<CollectionView>(std::make_shared<CollectionViewCompositionalLayout>(
        [self](size_t index, const CollectionLayoutEnvironment &environment) {
            const auto menu = self();
            const bool isForm = menu && menu->isForm();
            const bool isPage = menu && menu->hasCards();
            const bool isCard = isPage && (index > 0 || isForm);
            const double top = menu && menu->top_ ? formPinnedTop : formTop;
            CollectionLayoutListConfiguration list(
                isCard ? CollectionLayoutListAppearance::InsetGrouped
                       : CollectionLayoutListAppearance::Sidebar
            );
            list.backgroundColor = Color::clear();
            if (menu && menu->isPanel()) {
                list.headerTopPadding = 0;
                if (index > 0) {
                    list.headerMode = CollectionLayoutListHeaderMode::Supplementary;
                }
                const auto section = CollectionLayoutSection::list(list, environment);
                auto insets = section->contentInsets();
                insets.top = index > 0 ? 0 : panelRoom;
                insets.bottom = menu->data_->sectionIdentifierForIndex(index + 1) ? 0 : panelRoom;
                section->setContentInsets(insets);
                return section;
            }
            if (menu && hasTitle(menu->data_->sectionIdentifierForIndex(index))) {
                list.headerMode = CollectionLayoutListHeaderMode::Supplementary;
                if (isForm) {
                    list.headerTopPadding = index > 0 ? formTitleTop : top;
                }
            } else if (index > 0 && !isCard) {
                list.headerMode = CollectionLayoutListHeaderMode::Supplementary;
                list.headerTopPadding = 0;
            } else {
                list.headerTopPadding = !isForm ? margin : index > 0 ? formGap : top;
            }
            if (isForm) {
                const DirectionalEdgeInsets whole{0, formInset, 0, formInset};
                list.separatorConfiguration.topSeparatorInsets = whole;
                list.separatorConfiguration.bottomSeparatorInsets = whole;
                list.separatorConfiguration.color = Color::dynamic([](const TraitCollection &traits) {
                    return traits.userInterfaceStyle == UserInterfaceStyle::Dark
                               ? Color::white().withAlphaComponent(0.08F)
                               : Color::black().withAlphaComponent(0.08F);
                });
            }
            const auto section = CollectionLayoutSection::list(list, environment);
            const auto next = menu ? menu->data_->sectionIdentifierForIndex(index + 1) : std::nullopt;
            auto insets = section->contentInsets();
            if (next && (isPage || !hasTitle(next))) {
                // The line and the cards have their own room.
                insets.bottom = 0;
            } else if (isCard) {
                insets.bottom = margin;
            }
            if (isForm) {
                const double width = environment.container.contentSize.width;
                double side = std::max(formMargin, (width - formWidth) / 2);
                const auto own = menu->data_->sectionIdentifierForIndex(index);
                if (own && menu->bareSections_.contains(*own)) {
                    // Its text and its buttons go from edge to edge of the cards.
                    side -= formInset;
                }
                insets.leading = side;
                insets.trailing = side;
                insets.bottom = !next ? formMargin : 0;
            }
            section->setContentInsets(insets);
            return section;
        }
    ));
    list_->setBackgroundColor(Color::clear());
    list_->setPreservesSuperviewLayoutMargins(false);
    list_->setLayoutMargins({0, margin, 0, margin});
    list_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    list_->setScrollIndicatorInsets({indicatorInset, 0, indicatorInset, 0});
    list_->setDelegate(self());
    view()->addSubview(list_);
    if (top_) {
        view()->addSubview(top_);
    }

    const auto fill = [self](Cell &cell, const IndexPath &, const std::string &id) {
        if (const auto menu = self()) {
            // What it shows is new, and does not come from anywhere.
            View::performWithoutAnimation([&] {
                menu->configure(cell, menu->rows_.at(id));
                cell.layoutIfNeeded();
            });
        }
    };
    const CollectionView::CellRegistration<Cell, std::string> cells(fill);
    const CollectionView::CellRegistration<FormCell, std::string> formCells(fill);
    const CollectionView::CellRegistration<PanelCell, std::string> panelCells(fill);
    data_ = DataSource::make(
        list_,
        [cells, formCells, panelCells, self, isForm = isForm()](
            CollectionView &list, const IndexPath &path, const std::string &id
        ) -> std::shared_ptr<CollectionViewCell> {
            if (isForm) {
                return list.dequeueConfiguredReusableCell(formCells, path, id);
            }
            if (const auto menu = self(); menu && menu->isPanel()) {
                return list.dequeueConfiguredReusableCell(panelCells, path, id);
            }
            return list.dequeueConfiguredReusableCell(cells, path, id);
        }
    );
    const auto fillHeader = [self](CollectionViewListCell &cell, const std::string &, const IndexPath &path) {
        const auto menu = self();
        const auto title = menu ? menu->data_->sectionIdentifierForIndex(path.section) : std::nullopt;
        if (!hasTitle(title)) {
            const auto view = std::make_shared<LineView>();
            view->setBackgroundColor(Color::separator());
            HostingConfiguration line(view);
            line.verticalMargin = lineMargin;
            line.minimumHeight = 0;
            cell.setContentConfiguration(std::make_shared<HostingConfiguration>(line));
            return;
        }
        auto content = cell.defaultContentConfiguration();
        content.text = title;
        content.textProperties.font =
            menu->isForm() ? Font::systemFont(commandText, FontWeight::Bold)
                           : Font::preferredFont(FontTextStyle::Footnote).withWeight(FontWeight::Medium);
        if (menu->isForm()) {
            content.textProperties.color = Color::label();
            content.directionalLayoutMargins = {0, 0, formTitleBottom, 0};
            if (const auto detail = menu->details_.find(*title); detail != menu->details_.end()) {
                content.secondaryText = detail->second;
                content.secondaryTextProperties.numberOfLines = 0;
                content.secondaryTextProperties.font = Font::systemFont(formSmallText);
                content.secondaryTextProperties.color = Color::secondaryLabel();
            }
        }
        cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
    };
    const CollectionView::SupplementaryRegistration<CollectionViewListCell> headers(
        CollectionElementKindSectionHeader, fillHeader
    );
    const CollectionView::SupplementaryRegistration<FormHeader> formHeaders(
        CollectionElementKindSectionHeader, fillHeader
    );
    const CollectionView::SupplementaryRegistration<PanelHeader> panelHeaders(
        CollectionElementKindSectionHeader,
        [self](PanelHeader &header, const std::string &, const IndexPath &path) {
            const auto menu = self();
            const auto title = menu ? menu->data_->sectionIdentifierForIndex(path.section) : std::nullopt;
            header.setTitle(hasTitle(title) ? *title : "");
        }
    );
    data_->setSupplementaryViewProvider(
        [headers, formHeaders, panelHeaders, self, isForm = isForm()](
            CollectionView &list, const std::string &, const IndexPath &path
        ) -> std::shared_ptr<CollectionReusableView> {
            if (isForm) {
                return list.dequeueConfiguredReusableSupplementary(formHeaders, path);
            }
            if (const auto menu = self(); menu && menu->isPanel()) {
                return list.dequeueConfiguredReusableSupplementary(panelHeaders, path);
            }
            return list.dequeueConfiguredReusableSupplementary(headers, path);
        }
    );
}

void MenuController::configure(Cell &cell, const MenuRow &row) {
    cell.canBeHovered = canBePressed(&row);
    cell.isBare = bare_.contains(row.id);
    cell.setNeedsUpdateConfiguration();
    auto *const form = isForm() ? static_cast<FormCell *>(&cell) : nullptr;
    if (form) {
        form->raised.clear();
    }
    auto *const panel = isPanel() ? static_cast<PanelCell *>(&cell) : nullptr;
    if (panel) {
        panel->tell = row.details;
        panel->height = row.height > 0                                                          ? row.height
                        : row.kind == Kind::View                                                ? 0
                        : row.kind == Kind::Note && row.isCompact                               ? 0
                        : row.kind == Kind::Title                                               ? panelTitle
                        : row.kind == Kind::Note && row.isPlain                                 ? panelDetail
                        : row.kind == Kind::Note || row.kind == Kind::Disclosure || row.isPlain ? panelCommand
                        : row.detail.empty() ? panelRow
                                             : panelTallRow;
        panel->growsToFit = row.isCompact && row.kind != Kind::View && row.kind != Kind::Note;
    }
    if (row.kind == Kind::View) {
        cell.setAccessories({});
        HostingConfiguration whole(row.view);
        whole.verticalMargin = 0;
        whole.minimumHeight = isForm() ? formViewHeight : 0;
        whole.ignoresMargins = true;
        cell.setContentConfiguration(std::make_shared<HostingConfiguration>(whole));
        return;
    }
    if (row.kind == Kind::Password || row.kind == Kind::Field) {
        cell.setAccessories({});
        HostingConfiguration field(row.kind == Kind::Field ? makeWritable(row) : makeField(row));
        field.verticalMargin = isForm() && row.kind == Kind::Field ? formRowMargin : cardRowMargin;
        field.minimumHeight = 0;
        cell.setContentConfiguration(std::make_shared<HostingConfiguration>(field));
        return;
    }
    if (isForm() && row.kind == Kind::Button) {
        cell.setAccessories({});
        std::vector<std::shared_ptr<View>> views;
        for (size_t index = 0; index < row.beside.size(); ++index) {
            views.push_back(makePush(row.beside[index], [index, id = row.id](const MenuController &menu) {
                return menu.rows_.at(id).beside.at(index);
            }));
        }
        views.push_back(makePush(row, [id = row.id](const MenuController &menu) {
            return menu.rows_.at(id);
        }));
        if (row.mark == Mark::Progress) {
            const auto progress = std::make_shared<ActivityIndicatorView>();
            progress->startAnimating();
            views.insert(views.begin(), progress);
        }
        HostingConfiguration button(std::make_shared<EndView>(std::move(views)));
        button.verticalMargin = cell.isBare ? 0 : formPushMargin;
        button.minimumHeight = 0;
        cell.setContentConfiguration(std::make_shared<HostingConfiguration>(button));
        return;
    }
    const bool isCommand = !row.icon.empty() || row.isPlain;
    const bool isProperty = row.kind == Kind::Property;
    const bool isInCard = hasCards() && row.kind != Kind::Back && !row.title.empty();
    // The kit's own for a cell has the least height of a row.
    auto content = isCommand || isInCard ? ListContentConfiguration() : cell.defaultContentConfiguration();
    const bool isTall = isForm() && !row.detail.empty();
    const double vertical = !isForm()                                   ? isInCard ? cardRowMargin : 4
                            : isTall                                    ? formRowMargin
                            : row.kind == Kind::Check || row.hasBoxRoom ? formCheckMargin
                            : row.tile                                  ? formTileMargin
                                                                        : formRowMargin;
    content.directionalLayoutMargins = {vertical, 0, vertical, 0};
    if (!row.title.empty()) {
        content.text = row.title;
    }
    if (isProperty) {
        content.textProperties.font = Font::systemFont(commandText);
        content.secondaryText = row.value;
        content.secondaryTextProperties.font = Font::systemFont(commandText);
        content.secondaryTextProperties.color = Color::secondaryLabel();
        content.prefersSideBySideTextAndSecondaryText = true;
    }
    // That of a panel has rows of its own.
    if (!row.detail.empty() && !(panel && row.kind == Kind::Title)) {
        content.secondaryText = row.detail;
        content.secondaryTextProperties.numberOfLines = 0;
        if (isForm()) {
            content.textToSecondaryTextVerticalPadding = formDetailGap;
        }
        if (row.dot && isForm()) {
            AttributedString text("●", {.font = Font::systemFont(formDot), .foregroundColor = *row.dot});
            text.append("  " + row.detail);
            content.secondaryAttributedText = text;
        }
    }
    if (isForm()) {
        content.textProperties.font = Font::systemFont(commandText);
        if (!isProperty) {
            content.secondaryTextProperties.font = Font::systemFont(formSmallText);
            content.secondaryTextProperties.color = Color::secondaryLabel();
        }
    } else if (panel) {
        content.directionalLayoutMargins = {};
        content.textProperties.font = Font::systemFont(commandText);
        content.secondaryTextProperties.font = Font::systemFont(formSmallText);
        content.secondaryTextProperties.color = Color::secondaryLabel();
        content.textToSecondaryTextVerticalPadding = 0;
        if (row.kind == Kind::Note || row.kind == Kind::Disclosure) {
            content.textProperties.font = Font::systemFont(
                panelSmallText, row.kind == Kind::Note ? FontWeight::Regular : FontWeight::Semibold
            );
            content.textProperties.color =
                row.kind == Kind::Note && row.tint ? *row.tint : Color::secondaryLabel();
            if (row.kind == Kind::Note && row.isCompact) {
                content.textProperties.numberOfLines = 0;
                content.directionalLayoutMargins = {2, 0, 4, 0};
            }
        } else if (row.isCompact && (row.kind == Kind::Switch || row.kind == Kind::PopUp)) {
            content.textProperties.numberOfLines = 0;
            content.directionalLayoutMargins = {4, 0, 4, 0};
        }
        if (row.kind == Kind::Note && !row.detailName.empty()) {
            AttributedString text(
                row.detailName, {.font = Font::systemFont(panelSmallText, FontWeight::Semibold)}
            );
            text.append(" " + row.title);
            content.attributedText = text;
        }
    } else if (isCommand) {
        // One that tells something is among others that do.
        const double margin = isInCard && !row.value.empty() ? cardRowMargin : commandMargin;
        content.directionalLayoutMargins = {margin, 0, margin, 0};
        content.textProperties.font = Font::systemFont(commandText);
    }
    if (!row.icon.empty() && !row.tile) {
        auto symbolConfig = ImageSymbolConfiguration::withPointSize(iconSymbol);
        if (row.icon.starts_with("header.")) {
            symbolConfig = symbolConfig.applying(
                ImageSymbolConfiguration::withRenderingMode(ImageSymbolRenderingMode::Hierarchical)
            );
        }
        content.image = Image::systemNamed(row.icon, symbolConfig);
        if (row.icon == "checkmark") {
            content.imageProperties.preferredSymbolConfiguration =
                ImageSymbolConfiguration::withPointSize(checkSymbol, ImageSymbolWeight::Semibold);
        }
        content.imageProperties.tintColor = row.hidesIcon  ? Color::clear()
                                            : row.isCompact ? Color::secondaryLabel()
                                                            : Color::label();
        content.imageProperties.reservedLayoutSize = {isForm() ? formIconWidth : iconWidth, 0};
        content.imageToTextPadding = textAfterIcon;
    }
    if (row.image) {
        content.image = row.image;
        content.imageProperties.maximumSize = {imageSide, imageSide};
        content.imageProperties.reservedLayoutSize = {imageSide, imageSide};
        content.imageToTextPadding = textAfterCircle;
    }
    if (row.kind == Kind::Title || row.kind == Kind::Back) {
        content.textProperties.font = panel      ? Font::systemFont(commandText, FontWeight::Bold)
                                      : isForm() ? Font::systemFont(commandText, FontWeight::Semibold)
                                                 : Font::preferredFont(FontTextStyle::Headline);
    } else if (row.kind == Kind::PopUp) {
        content.textProperties.font = Font::systemFont(commandText);
    } else if (row.kind == Kind::Button) {
        content.textProperties.font = Font::systemFont(commandText);
        content.textProperties.color = accentColor();
    } else if (row.kind == Kind::Note && row.tint) {
        content.textProperties.color = *row.tint;
    }
    if (!row.isEnabled) {
        content.textProperties.color = Color::tertiaryLabel();
    }

    std::vector<CellAccessory> accessories;
    const auto add = [&](std::shared_ptr<View> view, CellAccessoryPlacement placement) -> CellAccessory & {
        return accessories.emplace_back(CellAccessory::customView(std::move(view), placement));
    };
    if (row.kind == Kind::Back) {
        const auto arrow = std::make_shared<ImageView>();
        arrow->setImage(
            Image::systemNamed(
                "chevron.backward",
                ImageSymbolConfiguration::withPointSize(backSymbol, ImageSymbolWeight::Semibold)
            )
        );
        arrow->setTintColor(Color::secondaryLabel());
        add(arrow, CellAccessoryPlacement::Leading).reservedLayoutWidth = backWidth;
    }
    // What is at the end of a row with several lines is beside the first.
    const auto raise = [&](const std::shared_ptr<View> &view, double middle) {
        if (isTall) {
            form->raised.emplace_back(view, middle);
        }
    };
    const bool isCheck = row.kind == Kind::Check || row.hasBoxRoom;
    if (row.tile || isCheck) {
        const double width = isCheck ? formCheckWidth : formTileWidth;
        const auto room = std::make_shared<View>();
        room->setFrame({0, 0, width, std::max(row.tileSide, popUpCircle)});
        if (row.tile) {
            const auto tile = makeTile(row.icon, *row.tile, row.tileSide);
            tile->setFrame(
                {isCheck ? formCheckTile : (formLargeTile - row.tileSide) / 2, 0, row.tileSide, row.tileSide}
            );
            room->addSubview(tile);
        }
        if (row.kind == Kind::Check) {
            const auto box = makeSwitch(row);
            const auto size = box->sizeThatFits({});
            box->setFrame(
                {formCheckStart, (room->frame().size.height - size.height) / 2, size.width, size.height}
            );
            room->addSubview(box);
        }
        add(room, CellAccessoryPlacement::Leading).reservedLayoutWidth = width;
        raise(room, formTileTop + row.tileSide / 2);
    }
    if ((row.strength && !isForm()) || !row.symbol.empty()) {
        add(makeCircle(row, panel != nullptr), CellAccessoryPlacement::Leading);
    }
    if (row.kind == Kind::Slider) {
        const auto slider = std::dynamic_pointer_cast<SliderRow>(row.view);
        add(row.view, CellAccessoryPlacement::Trailing).reservedLayoutWidth =
            row.view->sizeThatFits({0, 0}).width - (slider && slider->hasSymbols() ? 2 * sliderEnd : 0);
    } else if (row.kind == Kind::PopUp) {
        const auto menu = makePopUp(row);
        add(menu, CellAccessoryPlacement::Trailing);
        raise(menu, formFirstLine);
    } else if (!row.value.empty() && (isForm() || panel || isCommand) && !isProperty) {
        const auto value = std::make_shared<Label>();
        value->setText(row.value);
        value->setFont(Font::systemFont(commandText));
        value->setTextColor(Color::secondaryLabel());
        add(value, CellAccessoryPlacement::Trailing);
        if (!row.isPage) {
            raise(value, formFirstLine);
        }
    } else if (!row.value.empty() && !isProperty) {
        accessories.push_back(CellAccessory::label(row.value));
    }
    if ((row.kind == Kind::Title && row.action) || row.kind == Kind::Switch) {
        const auto toggle = makeSwitch(row);
        const double scale = row.isCompact ? formSwitchScale : isForm() ? formSwitchScale : switchScale;
        add(toggle, CellAccessoryPlacement::Trailing).reservedLayoutWidth =
            panel && !row.isCompact ? panelSwitch : toggle->sizeThatFits({}).width * scale;
        raise(toggle, formFirstLine);
    }
    switch (row.mark) {
        case Mark::None:
            break;
        case Mark::Check:
            accessories.push_back(CellAccessory::checkmark());
            break;
        case Mark::Lock: {
            const auto lock = std::make_shared<ImageView>();
            lock->setImage(
                panel
                    ? Image::systemNamed("header.lock", ImageSymbolConfiguration::withPointSize(panelSymbol))
                    : Image::systemNamed("lock.fill", ImageSymbolConfiguration::withPointSize(lockSymbol))
            );
            lock->setTintColor(panel ? Color::secondaryLabel() : Color::tertiaryLabel());
            add(lock, CellAccessoryPlacement::Trailing);
            break;
        }
        case Mark::Progress: {
            const auto progress = std::make_shared<ActivityIndicatorView>();
            progress->startAnimating();
            add(progress, CellAccessoryPlacement::Trailing);
            break;
        }
    }
    if (row.details && !panel) {
        accessories.push_back(CellAccessory::detail([weak = weak_from_this(), id = row.id] {
            if (const auto menu = std::static_pointer_cast<MenuController>(weak.lock())) {
                const auto details = menu->rows_.at(id).details;
                details();
            }
        }));
    }
    if (row.strength && isForm()) {
        const auto wifi = WiFiIcon::create(circleSymbol);
        wifi->setStrength(*row.strength);
        wifi->setTintColor(Color::label());
        const auto size = wifi->sizeThatFits({});
        wifi->setFrame({0, 0, size.width, size.height});
        add(wifi, CellAccessoryPlacement::Trailing);
    }
    if (!row.button.empty()) {
        const auto button =
            makePush(row, [id = row.id](const MenuController &menu) { return menu.rows_.at(id); });
        add(button, CellAccessoryPlacement::Trailing).reservedLayoutWidth = button->sizeThatFits({}).width;
    }
    if (row.kind == Kind::Disclosure) {
        const auto chevron = std::make_shared<ImageView>(Image::systemNamed(
            row.isOn ? "chevron.down" : "chevron.forward",
            ImageSymbolConfiguration::withPointSize(panelChevron, ImageSymbolWeight::Medium)
        ));
        chevron->setTintColor(Color::secondaryLabel());
        add(chevron, CellAccessoryPlacement::Trailing).reservedLayoutWidth = chevron->sizeThatFits({}).width;
    } else if (row.isPage && isForm()) {
        const auto chevron = std::make_shared<ImageView>(Image::systemNamed(
            "chevron.forward", ImageSymbolConfiguration::withPointSize(formChevron, ImageSymbolWeight::Medium)
        ));
        chevron->setTintColor(Color::tertiaryLabel());
        add(chevron, CellAccessoryPlacement::Trailing).reservedLayoutWidth = chevron->sizeThatFits({}).width;
    } else if (row.isPage) {
        accessories.push_back(CellAccessory::disclosureIndicator());
    }
    cell.setAccessories(std::move(accessories));
    cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
}

std::shared_ptr<Switch> MenuController::makeSwitch(const MenuRow &row) {
    auto &toggle = switches_[row.id];
    if (!toggle) {
        toggle = std::make_shared<Switch>();
        if (row.kind == Kind::Check) {
            toggle->setPreferredStyle(SwitchStyle::Checkbox);
        } else {
            const double scale = row.isCompact ? formSwitchScale
                                 : isPanel()   ? panelSwitch / toggle->sizeThatFits({}).width
                                 : isForm()    ? formSwitchScale
                                               : switchScale;
            toggle->setTransform(lightmorph::Transform3D::scale(scale, scale));
        }
        toggle->setOn(row.isOn);
        toggle->setAccessibilityLabel(row.title);
        toggle->addAction(
            [weak = weak_from_this(), id = row.id](const auto &) {
                if (const auto menu = std::static_pointer_cast<MenuController>(weak.lock())) {
                    const auto action = menu->rows_.at(id).action;
                    action();
                }
            },
            ControlEvent::ValueChanged
        );
    }
    // As a Mac has them, with optional per-row tint override.
    toggle->setOnTintColor(row.tint.value_or(accentColor()));
    if (isForm()) {
        toggle->setOffTintColor(Color::label().withAlphaComponent(0.1F));
    } else if (row.isCompact) {
        toggle->setOffTintColor(Color::label().withAlphaComponent(0.14F));
    }
    toggle->setEnabled(row.isEnabled);
    toggle->setAlpha(row.isEnabled ? 1.0 : 0.55);
    return toggle;
}

std::shared_ptr<Button> MenuController::makePopUp(const MenuRow &row) {
    auto &button = popUps_[row.id];
    if (!button) {
        button = isForm() ? std::make_shared<PopUp>() : std::make_shared<Button>();
        button->setShowsMenuAsPrimaryAction(true);
    }
    auto configuration = ButtonConfiguration();
    configuration.title = row.value;
    configuration.titleFont = Font::systemFont(commandText);
    configuration.foregroundColor = isForm() ? Color::label() : Color::secondaryLabel();
    // For the ring of the focus.
    configuration.contentInsets = {3, 6, 3, isForm() ? popUpCircle + 8 : 4};
    configuration.indicator =
        isForm() ? ButtonConfiguration::Indicator::None : ButtonConfiguration::Indicator::Popup;
    button->setConfiguration(configuration);
    button->setAccessibilityLabel(row.title);
    button->setAccessibilityValue(row.value);
    std::vector<std::shared_ptr<MenuElement>> choices;
    for (size_t index = 0; index < row.options.size(); ++index) {
        const auto choice =
            Action::create(row.options[index], [weak = weak_from_this(), id = row.id, index](auto &&...) {
                if (const auto menu = std::static_pointer_cast<MenuController>(weak.lock())) {
                    const auto choose = menu->rows_.at(id).choose;
                    choose(index);
                }
            });
        choice->setState(row.options[index] == row.value ? MenuElementState::On : MenuElementState::Off);
        choices.push_back(choice);
    }
    button->setMenu(Menu::create(std::move(choices)));
    return button;
}

ButtonConfiguration MenuController::pushConfiguration(const std::string &title, bool isEnabled) {
    auto configuration = ButtonConfiguration();
    configuration.title = title;
    configuration.titleFont = Font::systemFont(commandText);
    configuration.foregroundColor = isEnabled ? Color::label() : Color::tertiaryLabel();
    configuration.backgroundColor = buttonFill();
    configuration.cornerRadius = pushRadius;
    configuration.contentInsets = {4, fieldGap, 4, fieldGap};
    return configuration;
}

std::shared_ptr<Button>
MenuController::makePush(const MenuRow &row, std::function<MenuRow(const MenuController &)> now) {
    const auto button = std::make_shared<Button>();
    button->setConfiguration(pushConfiguration(row.button.empty() ? row.title : row.button, row.isEnabled));
    button->setEnabled(row.isEnabled);
    button->addAction(
        [weak = weak_from_this(), now = std::move(now)](const auto &) {
            if (const auto menu = std::static_pointer_cast<MenuController>(weak.lock())) {
                menu->press(now(*menu));
            }
        },
        ControlEvent::TouchUpInside
    );
    return button;
}

std::shared_ptr<View> MenuController::makeField(const MenuRow &row) {
    if (!field_ || field_->row != row.id) {
        field_ = std::make_shared<PasswordField>(row.id);
        field_->setSecureTextEntry(!row.isReadable);
        field_->setFont(Font::systemFont(commandText));
        field_->setPlaceholder(row.title);
        field_->addAction(
            [weak = weak_from_this()](const auto &) {
                if (const auto menu = std::static_pointer_cast<MenuController>(weak.lock())) {
                    menu->enterPassword();
                }
            },
            ControlEvent::PrimaryActionTriggered
        );
    }
    return field_;
}

std::shared_ptr<View> MenuController::makeWritable(const MenuRow &row) {
    auto &view = writables_[row.id];
    if (!view) {
        view = std::make_shared<FieldView>();
        view->build();
        view->field->setText(row.value);
        const auto on = [&](ControlEvent event, auto action) {
            view->field->addAction(
                [weak = weak_from_this(), id = row.id, action](const auto &) {
                    if (const auto menu = std::static_pointer_cast<MenuController>(weak.lock())) {
                        action(*menu, id);
                    }
                },
                event
            );
        };
        const auto color = [](MenuController &menu, const std::string &id) {
            menu.writables_.at(id)->color();
        };
        on(ControlEvent::EditingDidBegin, color);
        on(ControlEvent::EditingDidEnd, color);
        on(ControlEvent::EditingChanged, [](MenuController &menu, const std::string &id) {
            const auto change = menu.rows_.at(id).change;
            change(std::string(menu.writables_.at(id)->field->text()));
        });
        on(ControlEvent::PrimaryActionTriggered, [](MenuController &menu, const std::string &id) {
            if (const auto enter = menu.rows_.at(id).enter) {
                enter(std::string(menu.writables_.at(id)->field->text()));
            }
        });
    }
    view->title->setText(row.title);
    view->field->setAccessibilityLabel(row.title);
    view->field->setPlaceholder(row.placeholder);
    view->isWrong = row.isWrong;
    view->color();
    return view;
}

void MenuController::enterPassword() {
    if (!field_ || field_->text().empty()) {
        return;
    }
    // It takes the field away.
    const std::string password = field_->text();
    const auto enter = rows_.at(field_->row).enter;
    enter(password);
}

void MenuController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    // The arrow is in the safe area.
    const auto safe = view()->safeAreaInsets();
    const auto size = view()->bounds().size;
    const double width = std::max(0.0, size.width - safe.left - safe.right);
    double top = safe.top;
    if (top_) {
        const double height = top_->sizeThatFits({width, 0}).height;
        top_->setFrame({safe.left, top, width, height});
        top += height;
    }
    list_->setFrame(
        {safe.left,
         top,
         width,
         // The popover goes a little beyond as it grows, and the list would scroll with it.
         std::clamp(size.height - top - safe.bottom, 0.0, isForm() ? size.height : maximumHeight)}
    );
    resize();
}

void MenuController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    list_->flashScrollIndicators();
    // The end of the transition moves the page to another view, and the window forgets who had the keyboard.
    if (field_) {
        field_->becomeFirstResponder();
    }
}

void MenuController::resize() {
    list_->layoutIfNeeded();
    if (isForm()) {
        updateFade();
        return;
    }
    // The list has its new size at the end of the animation, and its layout at once.
    const double height = list_->collectionViewLayout()->collectionViewContentSize().height;
    if (height <= maximumHeight && list_->contentOffset().y != 0) {
        list_->setContentOffset({0, 0}, false);
    }
    setPreferredContentSize({width_, std::min(height, maximumHeight)});
    updateFade();
}

void MenuController::updateFade() {
    if (top_) {
        return;
    }
    // As it grows it is lower than its rows for a moment.
    const double most = isForm() ? list_->bounds().size.height : maximumHeight;
    // That of a window goes on to its edge.
    fade_.update(*view(), *list_, list_->contentSize().height > most, !isForm());
}

void MenuController::setSections(const std::vector<MenuSection> &given) {
    const auto root = view();
    auto sections = given;
    const auto first = given.empty() || given[0].rows.empty() ? MenuRow::Kind::Button : given[0].rows[0].kind;
    isPanel_ = first == MenuRow::Kind::Title || first == MenuRow::Kind::View;
    if (isPanel() && first == MenuRow::Kind::Title) {
        list_->setLayoutMargins({0, panelMargin, 0, panelMargin});
        // Each line that tells of its name is a row of its own.
        auto &rows = sections[0].rows;
        const MenuRow title = rows[0];
        std::istringstream lines(title.detail);
        size_t count = 0;
        for (std::string line; std::getline(lines, line);) {
            ++count;
            rows.insert(
                rows.begin() + static_cast<std::ptrdiff_t>(count),
                {.kind = Kind::Note,
                 .id = "title " + std::to_string(count),
                 .title = line,
                 .detailName = count == 1 ? title.detailName : "",
                 .isPlain = true}
            );
        }
    } else if (isPanel()) {
        list_->setLayoutMargins({0, panelMargin, 0, panelMargin});
    }
    isPage_ =
        !sections.empty() && !sections[0].rows.empty() && sections[0].rows[0].kind == MenuRow::Kind::Back;
    DataSource::Snapshot snapshot;
    std::vector<std::string> changed;
    const auto wereBare = std::exchange(bare_, {});
    details_.clear();
    bareSections_.clear();
    for (size_t index = 0; index < sections.size(); ++index) {
        const MenuSection &section = sections[index];
        const std::string sectionId = identifierOf(section, index);
        snapshot.appendSections({sectionId});
        if (isForm() &&
            std::ranges::all_of(section.rows, [](const MenuRow &row) { return row.kind == Kind::Button; })) {
            std::ranges::transform(section.rows, std::inserter(bare_, bare_.end()), &MenuRow::id);
            bareSections_.insert(sectionId);
        }
        if (!section.detail.empty()) {
            details_.emplace(section.title, section.detail);
        }
        for (const MenuRow &row : section.rows) {
            if (row.isBare) {
                bare_.insert(row.id);
                bareSections_.insert(sectionId);
            }
            snapshot.appendItems({row.id});
            const auto known = rows_.find(row.id);
            if (known != rows_.end() &&
                (!looksLike(known->second, row) || bare_.contains(row.id) != wereBare.contains(row.id))) {
                changed.push_back(row.id);
            }
            if (const auto toggle = switches_.find(row.id);
                toggle != switches_.end() && toggle->second->isOn() != row.isOn) {
                toggle->second->setOn(row.isOn, true);
            }
            if (const auto written = writables_.find(row.id);
                written != writables_.end() && written->second->field->text() != row.value) {
                written->second->field->setText(row.value);
            }
            rows_.insert_or_assign(row.id, row);
        }
    }
    snapshot.reconfigureItems(changed);
    const bool isShown = root->window() != nullptr;
    if (!isShown && !isForm()) {
        // The room that it measures its rows in.
        root->setFrame({0, 0, width_, maximumHeight});
        root->layoutIfNeeded();
    }
    if (isShown && !isForm()) {
        // The list makes no rows while others move, so it is already as tall as it may get.
        View::performWithoutAnimation([&] {
            const auto frame = list_->frame();
            list_->setFrame({frame.origin.x, frame.origin.y, frame.size.width, maximumHeight});
            list_->layoutIfNeeded();
        });
        root->setNeedsLayout();
    }
    // The new rows have told by then how tall they are.
    const auto finish = [weak = weak_from_this()] {
        if (const auto menu = std::static_pointer_cast<MenuController>(weak.lock())) {
            menu->resize();
            menu->resizeTimer_ = Timer::create(0, false, [weak](Timer &) {
                if (const auto m = std::static_pointer_cast<MenuController>(weak.lock())) {
                    m->list_->setNeedsLayout();
                    m->resize();
                }
            });
        }
    };
    data_->apply(snapshot, isShown && !root->traitCollection().accessibilityReduceMotion, finish);
    const auto isGone = [&](const auto &each) { return !snapshot.indexOfItem(each.first); };
    std::erase_if(rows_, isGone);
    std::erase_if(switches_, isGone);
    std::erase_if(popUps_, isGone);
    std::erase_if(writables_, [&](const auto &each) {
        return isGone(each) || rows_.at(each.first).kind != Kind::Field;
    });
    if (field_ && !rows_.contains(field_->row)) {
        field_.reset();
    }
    resize();
}

void MenuController::reveal(const std::string &id) {
    if (const auto path = data_->indexPathForItemIdentifier(id)) {
        list_->layoutIfNeeded();
        list_->scrollToItemAtIndexPath(*path, CollectionViewScrollPosition::CenteredVertically, false);
        list_->layoutIfNeeded();
        if (const auto cell = std::dynamic_pointer_cast<Cell>(this->cell(id))) {
            cell->light();
        }
    }
}

std::shared_ptr<CollectionViewCell> MenuController::cell(const std::string &id) const {
    const auto path = data_->indexPathForItemIdentifier(id);
    return path ? list_->cellForItemAtIndexPath(*path) : nullptr;
}

const MenuRow *MenuController::rowAt(const IndexPath &path) const {
    const auto id = data_->itemIdentifierForIndexPath(path);
    const auto found = id ? rows_.find(*id) : rows_.end();
    return found != rows_.end() ? &found->second : nullptr;
}

bool MenuController::shouldHighlightItemAtIndexPath(CollectionView &list, const IndexPath &path) {
    return shouldSelectItemAtIndexPath(list, path);
}

bool MenuController::shouldSelectItemAtIndexPath(CollectionView &, const IndexPath &path) {
    const MenuRow *row = rowAt(path);
    // In a form the button has its own press.
    return canBePressed(row) && !(isForm() && row->kind == Kind::Button);
}

void MenuController::didSelectItemAtIndexPath(CollectionView &list, const IndexPath &path) {
    list.deselectItemAtIndexPath(path, true);
    press(*rowAt(path));
}

void MenuController::press(const MenuRow &row) {
    // It may take this row away.
    if (const auto action = row.action) {
        action();
    } else {
        enterPassword();
    }
}

} // namespace dewmorph
