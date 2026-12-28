//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Menus/MenuController.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/ContentConfiguration/HostingConfiguration.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Switch/Switch.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Status/StatusIcons.h"
#include <algorithm>
#include <tuple>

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
// Commands are as low as in the menus of a Mac, and the other rows as in its Control Center.
constexpr double commandText = 13;
constexpr double commandMargin = 5;
constexpr double iconSymbol = 13;
constexpr double iconWidth = 18;
constexpr double textAfterIcon = 8;
// It is drawn larger than the others.
constexpr double checkSymbol = 11;
constexpr double lineMargin = 5;
constexpr double cardRowMargin = 7;
// A context menu's room for the corners, in the kit.
constexpr double indicatorInset = 24;

// Whether the cell of one shows the other as it is. The switch is told apart, for it to move.
bool looksLike(const MenuRow &one, const MenuRow &other) {
    const auto look = [](const MenuRow &row) {
        return std::tuple(
            row.kind,
            row.title,
            row.detail,
            row.value,
            row.symbol,
            row.strength,
            row.icon,
            row.hidesIcon,
            row.isPlain,
            row.mark,
            row.isPage,
            row.details != nullptr,
            row.kind != Kind::Title && row.isOn,
            row.isEnabled
        );
    };
    return look(one) == look(other);
}

// Of a section, whose title no menu starts like this.
std::string identifierOf(const std::string &title, size_t index) {
    return title.empty() ? "\n" + std::to_string(index) : title;
}

bool hasTitle(const std::optional<std::string> &section) {
    return section && !section->starts_with('\n');
}

bool canBePressed(const MenuRow *row) {
    return row && row->isEnabled && row->kind != Kind::Title && row->kind != Kind::Password &&
           (row->action || row->enter);
}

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
    // Its bounds are on their way while a row changes, and the cell places its text by this.
    lightmorph::Size sizeThatFits(lightmorph::Size) const override {
        return {circleSide + textAfterCircle, circleSide};
    }
};

std::shared_ptr<View> makeCircle(const MenuRow &row) {
    const auto circle = std::make_shared<View>();
    circle->layer()->setCornerRadius(circleSide / 2);
    circle->setBackgroundColor(row.isOn ? Color::systemBlue() : Color::secondarySystemFill());
    circle->setTintColor(row.isOn ? Color::white() : Color::label());
    const lightmorph::Rect frame{0, 0, circleSide, circleSide};
    circle->setFrame(frame);
    if (row.strength) {
        const auto wifi = WiFiIcon::create(circleSymbol);
        wifi->setStrength(*row.strength);
        wifi->setFrame(frame);
        circle->addSubview(wifi);
    } else {
        const auto symbol = std::make_shared<ImageView>();
        symbol->setContentGravity(lightmorph::ContentGravity::Center);
        symbol->setImage(
            Image::systemNamed(row.symbol, ImageSymbolConfiguration::withPointSize(circleSymbol))
        );
        symbol->setFrame(frame);
        circle->addSubview(symbol);
    }
    const auto room = std::make_shared<CircleView>();
    room->addSubview(circle);
    return room;
}

} // namespace

// The kit's, with the row under the pointer filled as in a menu.
class MenuController::Cell final : public CollectionViewListCell {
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
    }

    // The list rounds its cards as those of a phone.
    void applyLayoutAttributes(const CollectionViewLayoutAttributes &attributes) override {
        auto own = attributes;
        if (attributes.cornerRadius() > 0) {
            const auto list = std::make_shared<ListLayoutAttributes>(*attributes.listAttributes());
            list->cornerRadius = rowRadius;
            own.setListAttributes(list);
            own.setCornerRadius(rowRadius);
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
            background.backgroundColor = (isFilled ? Color::systemGray4() : Color::systemGroupedBackground())
                                             .withAlphaComponent(cardAlpha);
        }
        setBackgroundConfiguration(background);
    }

    public:
    bool canBeHovered = false;

    private:
    void hover(HoverGestureRecognizer &gesture) {
        isHovered_ = gesture.state() == GestureState::Began || gesture.state() == GestureState::Changed;
        setNeedsUpdateConfiguration();
    }

    std::shared_ptr<HoverGestureRecognizer> hover_;
    bool isHovered_ = false;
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
            const bool isPage = menu && menu->isPage_;
            const bool isCard = isPage && index > 0;
            CollectionLayoutListConfiguration list(
                isCard ? CollectionLayoutListAppearance::InsetGrouped
                       : CollectionLayoutListAppearance::Sidebar
            );
            list.backgroundColor = Color::clear();
            if (menu && hasTitle(menu->data_->sectionIdentifierForIndex(index))) {
                list.headerMode = CollectionLayoutListHeaderMode::Supplementary;
            } else if (index > 0 && !isCard) {
                list.headerMode = CollectionLayoutListHeaderMode::Supplementary;
                list.headerTopPadding = 0;
            } else {
                list.headerTopPadding = margin;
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

    const CollectionView::CellRegistration<Cell, std::string> cells(
        [self](Cell &cell, const IndexPath &, const std::string &id) {
            if (const auto menu = self()) {
                // What it shows is new, and does not come from anywhere.
                View::performWithoutAnimation([&] {
                    menu->configure(cell, menu->rows_.at(id));
                    cell.layoutIfNeeded();
                });
            }
        }
    );
    data_ =
        DataSource::make(list_, [cells](CollectionView &list, const IndexPath &path, const std::string &id) {
            return list.dequeueConfiguredReusableCell(cells, path, id);
        });
    const CollectionView::SupplementaryRegistration<CollectionViewListCell> headers(
        CollectionElementKindSectionHeader,
        [self](CollectionViewListCell &cell, const std::string &, const IndexPath &path) {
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
                Font::preferredFont(FontTextStyle::Footnote).withWeight(FontWeight::Medium);
            cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
        }
    );
    data_->setSupplementaryViewProvider(
        [headers](CollectionView &list, const std::string &, const IndexPath &path) {
            return list.dequeueConfiguredReusableSupplementary(headers, path);
        }
    );
}

void MenuController::configure(Cell &cell, const MenuRow &row) {
    cell.canBeHovered = canBePressed(&row);
    cell.setNeedsUpdateConfiguration();
    if (row.kind == Kind::View) {
        cell.setAccessories({});
        HostingConfiguration whole(row.view);
        whole.verticalMargin = 0;
        whole.minimumHeight = 0;
        whole.ignoresMargins = true;
        cell.setContentConfiguration(std::make_shared<HostingConfiguration>(whole));
        return;
    }
    if (row.kind == Kind::Password) {
        cell.setAccessories({});
        HostingConfiguration field(makeField(row));
        field.verticalMargin = cardRowMargin;
        field.minimumHeight = 0;
        cell.setContentConfiguration(std::make_shared<HostingConfiguration>(field));
        return;
    }
    const bool isCommand = !row.icon.empty() || row.isPlain;
    const bool isProperty = row.kind == Kind::Property;
    const bool isInCard = isPage_ && row.kind != Kind::Back && !row.title.empty();
    // The kit's own for a cell has the least height of a row.
    auto content = isCommand || isInCard ? ListContentConfiguration() : cell.defaultContentConfiguration();
    const double vertical = isInCard ? cardRowMargin : 4;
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
    if (!row.detail.empty()) {
        content.secondaryText = row.detail;
        content.secondaryTextProperties.numberOfLines = 0;
    }
    if (isCommand) {
        content.directionalLayoutMargins = {commandMargin, 0, commandMargin, 0};
        content.textProperties.font = Font::systemFont(commandText);
    }
    if (!row.icon.empty()) {
        content.image = Image::systemNamed(row.icon, ImageSymbolConfiguration::withPointSize(iconSymbol));
        if (row.icon == "checkmark") {
            content.imageProperties.preferredSymbolConfiguration =
                ImageSymbolConfiguration::withPointSize(checkSymbol, ImageSymbolWeight::Semibold);
        }
        content.imageProperties.tintColor = row.hidesIcon ? Color::clear() : Color::label();
        content.imageProperties.reservedLayoutSize = {iconWidth, 0};
        content.imageToTextPadding = textAfterIcon;
    }
    if (row.kind == Kind::Title || row.kind == Kind::Back) {
        content.textProperties.font = Font::preferredFont(FontTextStyle::Headline);
    } else if (row.kind == Kind::Button) {
        content.textProperties.font = Font::systemFont(commandText);
        content.textProperties.color = Color::tintColor();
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
    if (row.strength || !row.symbol.empty()) {
        add(makeCircle(row), CellAccessoryPlacement::Leading);
    }
    if (!row.value.empty() && !isProperty) {
        accessories.push_back(CellAccessory::label(row.value));
    }
    if (row.kind == Kind::Title && row.action) {
        const auto toggle = makeSwitch(row);
        add(toggle, CellAccessoryPlacement::Trailing).reservedLayoutWidth =
            toggle->sizeThatFits({}).width * switchScale;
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
                Image::systemNamed("lock.fill", ImageSymbolConfiguration::withPointSize(lockSymbol))
            );
            lock->setTintColor(Color::tertiaryLabel());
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
    if (row.details) {
        accessories.push_back(CellAccessory::detail([weak = weak_from_this(), id = row.id] {
            if (const auto menu = std::static_pointer_cast<MenuController>(weak.lock())) {
                const auto details = menu->rows_.at(id).details;
                details();
            }
        }));
    }
    if (row.isPage) {
        accessories.push_back(CellAccessory::disclosureIndicator());
    }
    cell.setAccessories(std::move(accessories));
    cell.setContentConfiguration(std::make_shared<ListContentConfiguration>(content));
}

std::shared_ptr<Switch> MenuController::makeSwitch(const MenuRow &row) {
    if (!switch_) {
        switch_ = std::make_shared<Switch>();
        // As a Mac has them.
        switch_->setOnTintColor(Color::systemBlue());
        switch_->setTransform(lightmorph::Transform3D::scale(switchScale, switchScale));
        switch_->setOn(row.isOn);
        switch_->setAccessibilityLabel(row.title);
        switch_->addAction(
            [weak = weak_from_this(), id = row.id](const auto &) {
                if (const auto menu = std::static_pointer_cast<MenuController>(weak.lock())) {
                    const auto action = menu->rows_.at(id).action;
                    action();
                }
            },
            ControlEvent::ValueChanged
        );
    }
    return switch_;
}

std::shared_ptr<View> MenuController::makeField(const MenuRow &row) {
    if (!field_ || field_->row != row.id) {
        field_ = std::make_shared<PasswordField>(row.id);
        field_->setSecureTextEntry(true);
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
    list_->setFrame(
        {safe.left,
         safe.top,
         std::max(0.0, size.width - safe.left - safe.right),
         // The popover goes a little beyond as it grows, and the list would scroll with it.
         std::clamp(size.height - safe.top - safe.bottom, 0.0, maximumHeight)}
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
    // The list has its new size at the end of the animation, and its layout at once.
    const double height = list_->collectionViewLayout()->collectionViewContentSize().height;
    setPreferredContentSize({width_, std::min(height, maximumHeight)});
    updateFade();
}

void MenuController::updateFade() {
    // As it grows it is lower than its rows for a moment.
    fade_.update(*view(), *list_, list_->contentSize().height > maximumHeight);
}

void MenuController::setSections(const std::vector<MenuSection> &sections) {
    const auto root = view();
    isPage_ =
        !sections.empty() && !sections[0].rows.empty() && sections[0].rows[0].kind == MenuRow::Kind::Back;
    DataSource::Snapshot snapshot;
    std::vector<std::string> changed;
    for (size_t index = 0; index < sections.size(); ++index) {
        const MenuSection &section = sections[index];
        snapshot.appendSections({identifierOf(section.title, index)});
        for (const MenuRow &row : section.rows) {
            snapshot.appendItems({row.id});
            const auto known = rows_.find(row.id);
            if (known != rows_.end() && !looksLike(known->second, row)) {
                changed.push_back(row.id);
            }
            if (row.kind == Kind::Title && switch_ && switch_->isOn() != row.isOn) {
                switch_->setOn(row.isOn, true);
            }
            rows_.insert_or_assign(row.id, row);
        }
    }
    snapshot.reconfigureItems(changed);
    const bool isShown = root->window() != nullptr;
    if (!isShown) {
        // The room that it measures its rows in.
        root->setFrame({0, 0, width_, maximumHeight});
        root->layoutIfNeeded();
    }
    if (isShown) {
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
        }
    };
    data_->apply(snapshot, isShown && !root->traitCollection().accessibilityReduceMotion, finish);
    std::erase_if(rows_, [&](const auto &each) { return !snapshot.indexOfItem(each.first); });
    if (field_ && !rows_.contains(field_->row)) {
        field_.reset();
    }
    resize();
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

bool MenuController::shouldHighlightItemAtIndexPath(CollectionView &, const IndexPath &path) {
    return canBePressed(rowAt(path));
}

bool MenuController::shouldSelectItemAtIndexPath(CollectionView &, const IndexPath &path) {
    return canBePressed(rowAt(path));
}

void MenuController::didSelectItemAtIndexPath(CollectionView &list, const IndexPath &path) {
    list.deselectItemAtIndexPath(path, true);
    // It may take this row away.
    if (const MenuRow row = *rowAt(path); row.action) {
        row.action();
    } else {
        enterPassword();
    }
}

} // namespace dewmorph
