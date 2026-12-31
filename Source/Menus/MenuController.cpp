//
//  Created by niihuel on 2026/12/27.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Menus/MenuController.h"
#include "Appearance/Accent.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Gestures/HoverGestureRecognizer/HoverGestureRecognizer.h"
#include "Morphglass/Menus/Action/Action.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/ActivityIndicatorView/ActivityIndicatorView.h"
#include "Morphglass/Views/Button/Button.h"
#include "Morphglass/Views/CollectionViewCompositionalLayout/CollectionViewCompositionalLayout.h"
#include "Morphglass/Views/CollectionViewListCell/CollectionViewListCell.h"
#include "Morphglass/Views/ContentConfiguration/HostingConfiguration.h"
#include "Morphglass/Views/ImageView/ImageView.h"
#include "Morphglass/Views/Label/Label.h"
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
constexpr double fieldGap = 12;
constexpr double cardRowMargin = 7;
// Of a form: as wide as the settings of a Mac get, with what is small in it.
constexpr double formWidth = 702;
constexpr double formMargin = 22;
// Its rows are twice as tall as the curve of a corner, which would be tighter where it did not fit.
constexpr double formRadius = 13;
constexpr double formRowMargin = 12;
constexpr double formViewHeight = 40;
constexpr double formGap = 12;
constexpr double formIconWidth = 24;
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
            // It is written there already.
            row.kind == Kind::Field ? std::string() : row.value,
            row.placeholder,
            row.isWrong,
            row.symbol,
            row.strength,
            row.icon,
            row.hidesIcon,
            row.isPlain,
            row.mark,
            row.isPage,
            row.details != nullptr,
            row.kind != Kind::Title && row.kind != Kind::Switch && row.isOn,
            row.isEnabled,
            row.image,
            row.options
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
           row->kind != Kind::Field && row->kind != Kind::Switch && (row->action || row->enter);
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
    circle->setBackgroundColor(row.isOn ? accentColor() : Color::secondarySystemFill());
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
            own.setListAttributes(list);
            own.setCornerRadius(radius);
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
                : isForm_ ? formCardColor(isFilled)
                          : (isFilled ? Color::systemGray4() : Color::systemGroupedBackground())
                                .withAlphaComponent(cardAlpha);
        }
        setBackgroundConfiguration(background);
    }

    public:
    bool canBeHovered = false;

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

Color MenuController::formCardColor(bool isHovered) {
    return Color::dynamic([isHovered](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark
                   ? Color::white().withAlphaComponent(isHovered ? 0.13F : 0.08F)
                   : Color::white().withAlphaComponent(isHovered ? 0.85F : 0.56F);
    });
}

Color MenuController::formBackground() {
    // The dark one is the gray of what a window of a Mac has in it, #1E1E1E.
    return Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? Color(0.118F, 0.118F, 0.118F)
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
                list.headerTopPadding = isForm && index > 0 ? formGap : margin;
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
                const double side = std::max(formMargin, (width - formWidth) / 2);
                insets.leading = side;
                insets.trailing = side;
                insets.bottom = !next ? formMargin : hasTitle(next) ? formGap - margin : 0;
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
    data_ = DataSource::make(
        list_,
        [cells, formCells, isForm = isForm()](
            CollectionView &list, const IndexPath &path, const std::string &id
        ) -> std::shared_ptr<CollectionViewCell> {
            if (isForm) {
                return list.dequeueConfiguredReusableCell(formCells, path, id);
            }
            return list.dequeueConfiguredReusableCell(cells, path, id);
        }
    );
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
    const bool isCommand = !row.icon.empty() || row.isPlain;
    const bool isProperty = row.kind == Kind::Property;
    const bool isInCard = hasCards() && row.kind != Kind::Back && !row.title.empty();
    // The kit's own for a cell has the least height of a row.
    auto content = isCommand || isInCard ? ListContentConfiguration() : cell.defaultContentConfiguration();
    const double vertical = isForm() ? formRowMargin : isInCard ? cardRowMargin : 4;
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
    if (isForm()) {
        content.textProperties.font = Font::systemFont(commandText);
        if (!isProperty) {
            content.secondaryTextProperties.font = Font::systemFont(formSmallText);
            content.secondaryTextProperties.color = Color::secondaryLabel();
        }
    } else if (isCommand) {
        // One that tells something is among others that do.
        const double margin = isInCard && !row.value.empty() ? cardRowMargin : commandMargin;
        content.directionalLayoutMargins = {margin, 0, margin, 0};
        content.textProperties.font = Font::systemFont(commandText);
    }
    if (!row.icon.empty()) {
        content.image = Image::systemNamed(row.icon, ImageSymbolConfiguration::withPointSize(iconSymbol));
        if (row.icon == "checkmark") {
            content.imageProperties.preferredSymbolConfiguration =
                ImageSymbolConfiguration::withPointSize(checkSymbol, ImageSymbolWeight::Semibold);
        }
        content.imageProperties.tintColor = row.hidesIcon ? Color::clear() : Color::label();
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
        content.textProperties.font = isForm() ? Font::systemFont(commandText, FontWeight::Semibold)
                                               : Font::preferredFont(FontTextStyle::Headline);
    } else if (row.kind == Kind::PopUp) {
        content.textProperties.font = Font::systemFont(commandText);
    } else if (row.kind == Kind::Button) {
        content.textProperties.font = Font::systemFont(commandText);
        content.textProperties.color = accentColor();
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
    if (row.kind == Kind::Slider) {
        add(row.view, CellAccessoryPlacement::Trailing).reservedLayoutWidth =
            row.view->sizeThatFits({0, 0}).width - 2 * sliderEnd;
    } else if (row.kind == Kind::PopUp) {
        add(makePopUp(row), CellAccessoryPlacement::Trailing);
    } else if (!row.value.empty() && (isForm() || isCommand) && !isProperty) {
        const auto value = std::make_shared<Label>();
        value->setText(row.value);
        value->setFont(Font::systemFont(commandText));
        value->setTextColor(Color::secondaryLabel());
        add(value, CellAccessoryPlacement::Trailing);
    } else if (!row.value.empty() && !isProperty) {
        accessories.push_back(CellAccessory::label(row.value));
    }
    if ((row.kind == Kind::Title && row.action) || row.kind == Kind::Switch) {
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
    auto &toggle = switches_[row.id];
    if (!toggle) {
        toggle = std::make_shared<Switch>();
        toggle->setTransform(lightmorph::Transform3D::scale(switchScale, switchScale));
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
    // As a Mac has them.
    toggle->setOnTintColor(accentColor());
    toggle->setEnabled(row.isEnabled);
    return toggle;
}

std::shared_ptr<Button> MenuController::makePopUp(const MenuRow &row) {
    auto &button = popUps_[row.id];
    if (!button) {
        button = std::make_shared<Button>();
        button->setShowsMenuAsPrimaryAction(true);
    }
    auto configuration = ButtonConfiguration();
    configuration.title = row.value;
    configuration.titleFont = Font::systemFont(commandText);
    configuration.foregroundColor = Color::secondaryLabel();
    // For the ring of the focus.
    configuration.contentInsets = {3, 6, 3, 4};
    configuration.indicator = ButtonConfiguration::Indicator::Popup;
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
    list_->setFrame(
        {safe.left,
         safe.top,
         std::max(0.0, size.width - safe.left - safe.right),
         // The popover goes a little beyond as it grows, and the list would scroll with it.
         std::clamp(size.height - safe.top - safe.bottom, 0.0, isForm() ? size.height : maximumHeight)}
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
    setPreferredContentSize({width_, std::min(height, maximumHeight)});
    updateFade();
}

void MenuController::updateFade() {
    // As it grows it is lower than its rows for a moment.
    const double most = isForm() ? list_->bounds().size.height : maximumHeight;
    fade_.update(*view(), *list_, list_->contentSize().height > most);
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
