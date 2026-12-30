//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Editor/EditorController.h"
#include "Appearance/AppearanceService.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Events/UndoManager/UndoManager.h"
#include "Morphglass/Interactions/FindInteraction/FindInteraction.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include <algorithm>
#include <utility>

namespace dewmorph {
namespace {
using namespace morphglass;
using Elements = std::vector<std::shared_ptr<MenuElement>>;

constexpr double barMargin = 6;
constexpr EdgeInsets textInset{6, 16, 16, 16};
constexpr int64_t usualFontSize = 14;
constexpr int64_t leastFontSize = 8;
constexpr int64_t mostFontSize = 72;
// Without anything written, before it goes to its file.
constexpr double saveDelay = 2;

std::shared_ptr<const Image> symbol(const char *name, double size = 14) {
    return Image::systemNamed(name, ImageSymbolConfiguration::withPointSize(size, ImageSymbolWeight::Medium));
}

std::shared_ptr<Action>
action(const char *title, const char *image, std::function<void()> act, bool isEnabled = true) {
    const auto made =
        Action::create(title, image ? symbol(image) : nullptr, "", [act = std::move(act)](Action &) {
            act();
        });
    if (!isEnabled) {
        made->setAttributes(MenuElementAttributes::Disabled);
    }
    return made;
}

Font monospaced(double size) {
    static const std::string family = [] {
        const std::string chosen = monospacedFamily();
        if (!chosen.empty() && Font::ofFamily(chosen, usualFontSize)) {
            return chosen;
        }
        const auto families = Font::familyNames();
        const auto found =
            std::ranges::find_if(families, [](const std::string &each) { return each.ends_with(" Mono"); });
        return found != families.end() ? *found : "";
    }();
    const auto font = family.empty() ? std::nullopt : Font::ofFamily(family, size);
    return font.value_or(Font::systemFont(size));
}

std::shared_ptr<Menu> part(Elements elements) {
    return Menu::create("", nullptr, "", MenuOptions::DisplayInline, std::move(elements));
}

} // namespace

class EditorController::Text final : public TextView {
    public:
    // A tab is one, and does not go to the next button.
    bool handleKeyEvent(const KeyEvent &event) override {
        if (event.pressed && event.key == Key::Tab && !(event.modifiers & ~uint32_t{CapsLock}) &&
            isEditable() && !hasMarkedText()) {
            insertText("\t");
            return true;
        }
        return TextView::handleKeyEvent(event);
    }
};

std::shared_ptr<NavigationController>
EditorController::create(const std::shared_ptr<EditorController> &editor) {
    const auto window = std::make_shared<NavigationController>();
    window->setViewControllers({editor});
    window->setAdditionalSafeAreaInsets({barMargin, 0, 0, 0});
    editor->addKeys(*window);
    return window;
}

EditorController::EditorController(std::string file, EditorActions actions, std::filesystem::path folder)
    : actions_(std::move(actions)), folder_(std::move(folder)), file_(std::move(file)),
      draft_(folder_ / "drafts"), fontSize_(kept("EditorFontSize", folder_)),
      isMonospaced_(!kept("EditorIsProportional", folder_)) {
    fontSize_ = fontSize_ ? std::clamp(fontSize_, leastFontSize, mostFontSize) : usualFontSize;
}

EditorController::~EditorController() {
    // The window keeps the timer, and it would find nobody.
    if (saving_) {
        saving_->invalidate();
    }
}

void EditorController::viewDidLoad() {
    ViewController::viewDidLoad();
    text_ = std::make_shared<Text>();
    text_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Automatic);
    text_->setAlwaysBounceVertical(true);
    text_->setTextContainerInset(textInset);
    text_->setAccessibilityLabel("Text");
    text_->setBackgroundColor(Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? MenuController::formBackground()
                                                                     : Color::white();
    }));
    // Words that are not of any language, as those of code, stay as they are written.
    text_->setTextInputTraits({.autocapitalization = AutocapitalizationType::None});
    text_->setFindInteractionEnabled(true);
    text_->setDelegate(std::static_pointer_cast<EditorController>(shared_from_this()));
    showFont();
    view()->addSubview(text_);
    setContentScrollView(text_, ScreenEdge::Top);

    bar_.emplace(*this, nullptr, [this] { close(); });
    const auto find = std::make_shared<BarButtonItem>("Find", [this] {
        text_->becomeFirstResponder();
        text_->findInteraction()->presentFindNavigator(false);
    });
    find->setImage(symbol("magnifyingglass", 15));
    menuButton_ = std::make_shared<BarButtonItem>("Actions", std::function<void()>());
    menuButton_->setImage(symbol("ellipsis", 15));
    navigationItem()->setTrailingItemGroups(
        {std::make_shared<BarButtonItemGroup>(std::vector{find, menuButton_})}
    );

    if (!file_.empty()) {
        show(openText(file_));
    } else if (const auto left = draft_.take()) {
        text_->setText(*left);
        isEdited_ = true;
    }
    updateTitle();
    updateMenu();
}

void EditorController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    text_->becomeFirstResponder();
    if (!problem_.empty()) {
        tell("It cannot be opened", std::exchange(problem_, ""));
    }
}

void EditorController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    bar_->update();
    text_->setFrame(view()->bounds());
}

void EditorController::show(OpenedText opened) {
    if (!opened.problem.empty() && !opened.isMissing) {
        // The file stays as it is: what is written goes to another one.
        problem_ = "“" + std::filesystem::path(file_).filename().string() + "”: " + opened.problem;
        file_.clear();
        return;
    }
    // One that is not there is made once something is written.
    form_ = opened.form;
    version_ = opened.version;
    isLocked_ = opened.isLocked;
    first_ = std::move(opened.text);
    text_->setText(first_);
    text_->setSelectedTextRange({});
    text_->setEditable(!isLocked_);
    isEdited_ = false;
}

bool EditorController::isCovered() const {
    const auto window = navigationController();
    return presentedViewController() || (window && window->presentedViewController());
}

// MARK: Showing

void EditorController::updateTitle() {
    const std::string name = file_.empty() ? "Untitled" : std::filesystem::path(file_).filename().string();
    note_ = isLocked_ ? "Locked" : isEdited_ ? "Edited" : "";
    bar_->setTitle(name, note_);
    actions_.rename(name);
}

void EditorController::updateMenu() {
    const auto size = [this](const char *title, int64_t to) {
        return action(title, nullptr, [this, to] { setFontSize(to); });
    };
    const auto fixed = action("Monospaced", nullptr, [this] { setMonospaced(!isMonospaced_); });
    fixed->setState(isMonospaced_ ? MenuElementState::On : MenuElementState::Off);
    const bool hasFile = !file_.empty();
    menuButton_->setMenu(
        Menu::create(
            {part(
                 {action("New", "square.and.pencil", [this] { actions_.openWindow(""); }),
                  action("Open…", "folder", actions_.choose)}
             ),
             part(
                 {action(
                      "Save", "internaldrive", [this] { save(); }, !isLocked_
                  ),
                  action("Save As…", "doc.on.doc", [this] { saveAs(); }),
                  action(
                      "Revert to Opened", "arrow.uturn.backward", [this] { revert(); }, hasFile && !isLocked_
                  )}
             ),
             part({action(
                 "Find and Replace",
                 "magnifyingglass",
                 [this] {
                     text_->becomeFirstResponder();
                     text_->findInteraction()->presentFindNavigator(true);
                 }
             )}),
             Menu::create(
                 "Font",
                 symbol("textformat"),
                 "",
                 MenuOptions::None,
                 {fixed,
                  part(
                      {size("Bigger", fontSize_ + 1),
                       size("Smaller", fontSize_ - 1),
                       size("Actual Size", usualFontSize)}
                  )}
             )}
        )
    );
}

void EditorController::showFont() {
    const auto size = static_cast<double>(fontSize_);
    text_->setFont(isMonospaced_ ? monospaced(size) : Font::systemFont(size));
}

void EditorController::setFontSize(int64_t size) {
    fontSize_ = std::clamp(size, leastFontSize, mostFontSize);
    showFont();
    updateMenu();
    keep("EditorFontSize", fontSize_, folder_);
}

void EditorController::setMonospaced(bool isMonospaced) {
    isMonospaced_ = isMonospaced;
    showFont();
    updateMenu();
    keep("EditorIsProportional", !isMonospaced_, folder_);
}

void EditorController::tell(const std::string &title, const std::string &problem) {
    const auto alert = AlertController::create(title, problem);
    alert->addAction(AlertAction::create("OK", AlertAction::Style::Cancel));
    present(alert);
}

// MARK: Files

void EditorController::textViewDidChange(TextView &) {
    if (!isEdited_) {
        isEdited_ = true;
        updateTitle();
    }
    if (saving_) {
        saving_->invalidate();
    }
    saving_ = Timer::create(saveDelay, false, [this](Timer &) {
        if (isAsking_ || isCovered()) {
            return;
        }
        if (!file_.empty()) {
            save();
        } else if (const std::string text = text_->text(); !text.empty()) {
            draft_.write(text);
        } else {
            draft_.remove();
        }
    });
    if (const auto window = view()->window()) {
        window->eventDispatcher()->addTimer(saving_);
    }
}

// shortcut: on the main thread, which waits for the disk; take it to another one if files of slow shared
// folders are ever written here.
void EditorController::save(std::function<void()> done) {
    if (file_.empty()) {
        saveAs(std::move(done));
        return;
    }
    if (isEdited_) {
        const TextForm form = form_;
        const SavedText saved = saveText(file_, text_->text(), form_, version_);
        if (saved.isChanged) {
            form_ = form;
            askWhich(std::move(done));
            return;
        }
        if (!saved.problem.empty()) {
            // It is not lost with the program, at least.
            draft_.write(text_->text());
            const auto alert = AlertController::create(
                "“" + std::filesystem::path(file_).filename().string() + "” cannot be saved", saved.problem
            );
            if (done) {
                // Or the window could not be closed.
                alert->addAction(
                    AlertAction::create(
                        "Don’t Save", AlertAction::Style::Destructive, [this, done](AlertAction &) {
                            draft_.remove();
                            isEdited_ = false;
                            done();
                        }
                    )
                );
            }
            alert->addAction(
                AlertAction::create("Save As…", AlertAction::Style::Default, [this, done](AlertAction &) {
                    saveAs(done);
                })
            );
            alert->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel));
            present(alert);
            return;
        }
        version_ = saved.version;
        isEdited_ = false;
        draft_.remove();
        updateTitle();
    }
    if (done) {
        done();
    }
}

void EditorController::saveAs(std::function<void()> done) {
    const std::string proposed = file_.empty() ? "Untitled.txt" : file_;
    actions_.chooseNew(proposed, [this, done = std::move(done)](const std::string &chosen) {
        // The one that chooses has asked already whether it takes the place of another.
        const SavedText saved = saveText(chosen, text_->text(), form_, "");
        if (!saved.problem.empty()) {
            tell("It cannot be saved there", saved.problem);
            return;
        }
        file_ = chosen;
        version_ = saved.version;
        first_ = text_->text();
        isEdited_ = false;
        isLocked_ = false;
        text_->setEditable(true);
        draft_.remove();
        updateTitle();
        updateMenu();
        if (done) {
            done();
        }
    });
}

void EditorController::askWhich(std::function<void()> done) {
    if (std::exchange(isAsking_, true)) {
        return;
    }
    const auto alert = AlertController::create(
        "“" + std::filesystem::path(file_).filename().string() + "” was changed by another program",
        "Keep what is written here, or take what the file has now?"
    );
    alert->addAction(
        AlertAction::create("Take the File", AlertAction::Style::Destructive, [this, done](AlertAction &) {
            isAsking_ = false;
            const OpenedText opened = openText(file_);
            if (!opened.problem.empty()) {
                tell("It cannot be opened", opened.problem);
                return;
            }
            form_ = opened.form;
            version_ = opened.version;
            replace(opened.text);
            isEdited_ = false;
            updateTitle();
            if (done) {
                done();
            }
        })
    );
    const auto own =
        AlertAction::create("Keep This", AlertAction::Style::Default, [this, done](AlertAction &) {
            isAsking_ = false;
            version_.clear();
            save(done);
        });
    alert->addAction(own);
    alert->setPreferredAction(own);
    present(alert);
}

void EditorController::replace(const std::string &text) {
    text_->replaceRange({0, text_->textLength()}, text);
    text_->setSelectedTextRange({});
}

void EditorController::revert() {
    if (!file_.empty() && !isLocked_ && text_->text() != first_) {
        replace(first_);
        textViewDidChange(*text_);
    }
}

void EditorController::close() {
    if (isCovered() || isAsking_) {
        return;
    }
    if (!file_.empty()) {
        save(actions_.close);
        return;
    }
    if (text_->text().empty()) {
        draft_.remove();
        actions_.close();
        return;
    }
    const auto alert = AlertController::create(
        "Do you want to keep this new document?", "It has not been saved in a file yet."
    );
    alert->addAction(AlertAction::create("Delete", AlertAction::Style::Destructive, [this](AlertAction &) {
        draft_.remove();
        isEdited_ = false;
        actions_.close();
    }));
    alert->addAction(AlertAction::create("Cancel", AlertAction::Style::Cancel));
    const auto keeping = AlertAction::create("Save…", AlertAction::Style::Default, [this](AlertAction &) {
        saveAs(actions_.close);
    });
    alert->addAction(keeping);
    alert->setPreferredAction(keeping);
    present(alert);
}

void EditorController::finish() {
    if (!isEdited_ || !isViewLoaded()) {
        return;
    }
    const std::string text = text_->text();
    if (!file_.empty() && saveText(file_, text, form_, version_).problem.empty()) {
        draft_.remove();
    } else if (!text.empty()) {
        draft_.write(text);
    }
}

// MARK: Keyboard

void EditorController::addKeys(ViewController &window) {
    const auto add = [&](KeyCommand key, std::function<void()> act) {
        key.handler = [this, act = std::move(act)] {
            if (!isCovered()) {
                act();
            }
        };
        window.addKeyCommand(std::move(key));
    };
    for (const char *input : {"w", "q"}) {
        add({.input = input}, [this] { close(); });
    }
    add({.input = "n"}, [this] { actions_.openWindow(""); });
    add({.input = "o"}, actions_.choose);
    add({.input = "s"}, [this] {
        if (!isLocked_) {
            save();
        }
    });
    add({.input = "s", .modifiers = KeyCommand::Primary | Shift}, [this] { saveAs(); });
    for (const char *input : {"+", "="}) {
        for (const uint32_t shift : {0U, static_cast<uint32_t>(Shift)}) {
            add({.input = input, .modifiers = KeyCommand::Primary | shift},
                [this] { setFontSize(fontSize_ + 1); });
        }
    }
    add({.input = "-"}, [this] { setFontSize(fontSize_ - 1); });
    add({.input = "0"}, [this] { setFontSize(usualFontSize); });
}

} // namespace dewmorph
