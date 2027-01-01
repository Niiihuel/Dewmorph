//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Editor/EditorController.h"
#include "Appearance/Accent.h"
#include "Appearance/AppearanceService.h"
#include "Files/FileChanges.h"
#include "Language/Language.h"
#include "Menus/MenuController.h"
#include "Morphglass/Application/Window.h"
#include "Morphglass/Controllers/AlertController/AlertController.h"
#include "Morphglass/Events/EventDispatcher.h"
#include "Morphglass/Events/Timer/Timer.h"
#include "Morphglass/Events/UndoManager/UndoManager.h"
#include "Morphglass/Interactions/FindInteraction/FindInteraction.h"
#include "Morphglass/Menus/Menu/Menu.h"
#include "Morphglass/Views/BarButtonItem/BarButtonItemGroup.h"
#include "Morphglass/Views/TextField/TextField.h"
#include "Windows/WindowFrame.h"
#include <algorithm>
#include <charconv>
#include <gio/gio.h>
#include <utility>

namespace dewmorph {
namespace {
using namespace morphglass;
using Elements = std::vector<std::shared_ptr<MenuElement>>;

// Those of the TextEdit of a Mac.
constexpr EdgeInsets textInset{0, 10, 10, 10};
constexpr int64_t usualFontSize = 11;
constexpr int64_t leastFontSize = 8;
constexpr int64_t mostFontSize = 72;
// Without anything written, before it goes to its file.
constexpr double saveDelay = 2;

std::shared_ptr<Action> action(const char *title, std::function<void()> act, bool isEnabled = true) {
    const auto made = Action::create(title, nullptr, "", [act = std::move(act)](Action &) { act(); });
    if (!isEnabled) {
        made->setAttributes(MenuElementAttributes::Disabled);
    }
    return made;
}

std::shared_ptr<Action> option(const char *title, bool isOn, std::function<void()> act) {
    const auto made = action(title, std::move(act));
    made->setState(isOn ? MenuElementState::On : MenuElementState::Off);
    return made;
}

// The accent with some gray, for what is selected to be read as well as the rest.
Color selectionColor() {
    return Color::dynamic([](const TraitCollection &traits) {
        const auto color = accentColor().components(traits);
        const auto quiet = [](float part) { return part * 0.6F + 0.22F; };
        const bool isDark = traits.userInterfaceStyle == UserInterfaceStyle::Dark;
        return Color(quiet(color.red), quiet(color.green), quiet(color.blue), isDark ? 0.42F : 0.3F);
    });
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

std::shared_ptr<Menu> group(const char *title, Elements elements) {
    return Menu::create(title, nullptr, "", MenuOptions::None, std::move(elements));
}

std::string uriOf(const std::string &path) {
    g_autofree char *uri = g_filename_to_uri(path.c_str(), nullptr, nullptr);
    return uri ? uri : "";
}

// Where it went, which is empty if it did not.
std::string placeOf(const FileOutcome &outcome) {
    if (outcome.change.places.empty()) {
        return "";
    }
    g_autofree char *path = g_filename_from_uri(outcome.change.places.front().to.c_str(), nullptr, nullptr);
    return path ? path : "";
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

    void insertText(std::string_view text) override {
        const auto range = selectedTextRange();
        const std::string before =
            range.location > 0 && !hasMarkedText() ? textInRange({range.location - 1, 1}) : "";
        if (hasSmartQuotes && !hasMarkedText() && (text == "\"" || text == "'")) {
            TextView::insertText(curvedQuote(text.front(), before));
        } else if (hasSmartDashes && text == "-" && before == "-") {
            replaceRange({range.location - 1, range.length + 1}, "—");
        } else {
            TextView::insertText(text);
        }
    }

    bool hasSmartQuotes = false;
    bool hasSmartDashes = false;
};

std::shared_ptr<TextView> EditorController::text() const {
    return text_;
}

std::shared_ptr<NavigationController>
EditorController::create(const std::shared_ptr<EditorController> &editor) {
    const auto window = std::make_shared<NavigationController>();
    window->setViewControllers({editor});
    window->setNavigationBarHidden(true);
    editor->addKeys(*window);
    return window;
}

EditorController::EditorController(std::string file, EditorActions actions, std::filesystem::path folder)
    : actions_(std::move(actions)), folder_(std::move(folder)), file_(std::move(file)),
      draft_(folder_ / "drafts"), fontSize_(kept("EditorFontSize", folder_)),
      isProportional_(kept("EditorIsProportional", folder_)),
      hasSmartQuotes_(kept("EditorHasSmartQuotes", folder_)),
      hasSmartDashes_(kept("EditorHasSmartDashes", folder_)) {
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
    text_->setContentInsetAdjustmentBehavior(ScrollViewContentInsetAdjustmentBehavior::Never);
    text_->setAlwaysBounceVertical(true);
    text_->setTextContainerInset(textInset);
    text_->setAccessibilityLabel(tr("Text"));
    text_->setBackgroundColor(Color::dynamic([](const TraitCollection &traits) {
        return traits.userInterfaceStyle == UserInterfaceStyle::Dark ? Color(0.118F, 0.118F, 0.118F)
                                                                     : Color::white();
    }));
    // Words that are not of any language, as those of code, stay as they are written.
    text_->setTextInputTraits({.autocapitalization = AutocapitalizationType::None});
    text_->setSelectionHugsText(true);
    text_->setSelectionColor(selectionColor());
    text_->setDelegate(std::static_pointer_cast<EditorController>(shared_from_this()));
    showFont();
    view()->addSubview(text_);

    title_ = TitleBar::create();
    view()->addSubview(title_);
    finding_ = FindBar::create(text_, [this] { view()->setNeedsLayout(); });
    view()->addSubview(finding_);
    if (!file_.empty()) {
        show(openText(file_));
    } else if (const auto left = draft_.take()) {
        text_->setText(*left);
        isEdited_ = true;
    }
    updateOptions();
}

void EditorController::viewDidAppear(bool animated) {
    ViewController::viewDidAppear(animated);
    text_->becomeFirstResponder();
    if (!problem_.empty()) {
        tell(tr("It cannot be opened"), std::exchange(problem_, ""));
    }
}

void EditorController::viewDidLayoutSubviews() {
    ViewController::viewDidLayoutSubviews();
    const auto size = view()->bounds().size;
    title_->setFrame({0, 0, size.width, TitleBar::height});
    const double top = TitleBar::height + finding_->height();
    finding_->setFrame({0, TitleBar::height, size.width, finding_->height()});
    text_->setFrame({0, top, size.width, std::max(0.0, size.height - top)});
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
    isEdited_ = false;
}

bool EditorController::isCovered() const {
    const auto window = navigationController();
    return presentedViewController() || (window && window->presentedViewController());
}

// MARK: Showing

void EditorController::updateTitle() {
    const std::string name =
        file_.empty() ? tr("Untitled") : std::filesystem::path(file_).filename().string();
    // That there is something to save is not told: it is saved by itself.
    title_->setTitle(text_->isEditable() ? name : name + " — " + tr("Locked"));
    actions_.rename(name);
}

void EditorController::updateMenu() {
    const bool hasFile = !file_.empty();
    const auto size = [this](const char *title, int64_t to) {
        return action(title, [this, to] { setFontSize(to); });
    };
    const auto letters = [this](const char *title, LetterCase to) {
        return action(title, [this, to] { changeCase(to); }, text_->isEditable());
    };
    const auto kept = [this](const char *title, bool &isOn, const char *name) {
        return option(title, isOn, [this, &isOn, name] { change(isOn, name); });
    };
    const std::string name = hasFile ? std::filesystem::path(file_).filename().string() : "";
    title_->setMenu(Menu::create(
        {part(
             {action(tr("New"), [this] { actions_.openWindow(""); }),
              action(tr("Open"), actions_.choose),
              action(tr("Save"), [this] { save(); }, !isLocked_)}
         ),
         part(
             {group(
                  tr("File"),
                  {part(
                       {action(tr("Save As"), [this] { saveAs(); }),
                        action(tr("Duplicate"), [this] { duplicate(); }, hasFile),
                        action(
                            tr("Rename"),
                            [this, name] {
                                ask(tr("Rename “") + name + "”", name, tr("Rename"), [this](const auto &to) {
                                    rename(to);
                                });
                            },
                            hasFile
                        ),
                        action(tr("Move To"), [this] { move(); }, hasFile)}
                   ),
                   part(
                       {action(tr("Show in Files"), [this] { actions_.showInFolder(file_); }, hasFile),
                        action(tr("Revert to Opened"), [this] { revert(); }, hasFile && text_->isEditable())}
                   )}
              ),
              group(
                  tr("Find"),
                  {action(tr("Find"), [this] { find(false); }),
                   action(tr("Find and Replace"), [this] { find(true); }, text_->isEditable()),
                   action(tr("Go to Line"), [this] { askForLine(); })}
              ),
              group(
                  tr("Text"),
                  {part(
                       {letters(tr("Make Upper Case"), LetterCase::Upper),
                        letters(tr("Make Lower Case"), LetterCase::Lower),
                        letters(tr("Capitalize"), LetterCase::Capitalized)}
                   ),
                   part(
                       {kept(tr("Smart Quotes"), hasSmartQuotes_, "EditorHasSmartQuotes"),
                        kept(tr("Smart Dashes"), hasSmartDashes_, "EditorHasSmartDashes")}
                   ),
                   part({option(tr("Prevent Editing"), !text_->isEditable(), [this] {
                       isPrevented_ = !isPrevented_;
                       updateOptions();
                   })})}
              ),
              group(
                  tr("Font"),
                  {option(
                       tr("Monospaced"),
                       !isProportional_,
                       [this] { change(isProportional_, "EditorIsProportional"); }
                   ),
                   part(
                       {size(tr("Bigger"), fontSize_ + 1),
                        size(tr("Smaller"), fontSize_ - 1),
                        size(tr("Actual Size"), usualFontSize)}
                   )}
              )}
         )}
    ));
}

void EditorController::updateOptions() {
    text_->setEditable(!isLocked_ && !isPrevented_);
    text_->hasSmartQuotes = hasSmartQuotes_;
    text_->hasSmartDashes = hasSmartDashes_;
    showFont();
    updateTitle();
    updateMenu();
}

void EditorController::change(bool &option, const char *name) {
    option = !option;
    updateOptions();
    keep(name, option, folder_);
}

void EditorController::showFont() {
    const auto size = static_cast<double>(fontSize_);
    text_->setFont(isProportional_ ? Font::systemFont(size) : monospaced(size));
}

void EditorController::setFontSize(int64_t size) {
    fontSize_ = std::clamp(size, leastFontSize, mostFontSize);
    showFont();
    updateMenu();
    keep("EditorFontSize", fontSize_, folder_);
}

void EditorController::find(bool replaces) {
    finding_->open(replaces);
}

void EditorController::ask(
    const std::string &title,
    const std::string &proposed,
    const char *accept,
    std::function<void(const std::string &answer)> done
) {
    const auto alert = AlertController::create(title, "");
    const auto field = alert->addTextField([&](const std::shared_ptr<TextField> &field) {
        field->setText(proposed);
        field->setAccessibilityLabel(title);
    });
    alert->addAction(AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel));
    const auto go = AlertAction::create(
        accept, AlertAction::Style::Default, [field, done = std::move(done)](AlertAction &) {
            done(field->text());
        }
    );
    alert->addAction(go);
    alert->setPreferredAction(go);
    present(alert);
}

void EditorController::askForLine() {
    ask(tr("Go to Line"), "", tr("Go"), [this](const std::string &answer) {
        size_t line = 0;
        const auto end = answer.data() + answer.size();
        if (std::from_chars(answer.data(), end, line).ptr == end && line > 0) {
            goToLine(line);
        }
    });
}

void EditorController::goToLine(size_t line) {
    const auto range = lineOf(text_->text(), line);
    text_->becomeFirstResponder();
    text_->setSelectedTextRange(range);
    text_->scrollRangeToVisible(range);
}

void EditorController::changeCase(LetterCase letters) {
    auto range = text_->selectedTextRange();
    if (!range.length) {
        range = wordAt(text_->text(), range.location);
    }
    if (!range.length || !text_->isEditable()) {
        return;
    }
    const size_t before = text_->textLength();
    text_->replaceRange(range, withCase(text_->textInRange(range), letters));
    // Some letters are two in capitals.
    text_->setSelectedTextRange({range.location, range.length + text_->textLength() - before});
}

void EditorController::tell(const std::string &title, const std::string &problem) {
    const auto alert = AlertController::create(title, problem);
    alert->addAction(AlertAction::create("OK", AlertAction::Style::Cancel));
    present(alert);
}

bool EditorController::isGrip(lightmorph::Point point) const {
    return isGripOver(*navigationController()->view(), point, TitleBar::height) && !isCovered();
}

// MARK: Files

void EditorController::textViewDidChange(TextView &) {
    isEdited_ = true;
    finding_->textDidChange();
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
                "“" + std::filesystem::path(file_).filename().string() + tr("” cannot be saved"),
                saved.problem
            );
            if (done) {
                // Or the window could not be closed.
                alert->addAction(
                    AlertAction::create(
                        tr("Don’t Save"), AlertAction::Style::Destructive, [this, done](AlertAction &) {
                            draft_.remove();
                            isEdited_ = false;
                            done();
                        }
                    )
                );
            }
            alert->addAction(
                AlertAction::create(tr("Save As"), AlertAction::Style::Default, [this, done](AlertAction &) {
                    saveAs(done);
                })
            );
            alert->addAction(AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel));
            present(alert);
            return;
        }
        version_ = saved.version;
        isEdited_ = false;
        draft_.remove();
    }
    if (done) {
        done();
    }
}

void EditorController::saveAs(std::function<void()> done) {
    const std::string proposed = file_.empty() ? tr("Untitled.txt") : file_;
    actions_.chooseNew(proposed, [this, done = std::move(done)](const std::string &chosen) {
        // The one that chooses has asked already whether it takes the place of another.
        const SavedText saved = saveText(chosen, text_->text(), form_, "");
        if (!saved.problem.empty()) {
            tell(tr("It cannot be saved there"), saved.problem);
            return;
        }
        file_ = chosen;
        version_ = saved.version;
        first_ = text_->text();
        isEdited_ = false;
        isLocked_ = false;
        draft_.remove();
        updateOptions();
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
        "“" + std::filesystem::path(file_).filename().string() + tr("” was changed by another program"),
        tr("Keep what is written here, or take what the file has now?")
    );
    alert->addAction(
        AlertAction::create(
            tr("Take the File"), AlertAction::Style::Destructive, [this, done](AlertAction &) {
                isAsking_ = false;
                const OpenedText opened = openText(file_);
                if (!opened.problem.empty()) {
                    tell(tr("It cannot be opened"), opened.problem);
                    return;
                }
                form_ = opened.form;
                version_ = opened.version;
                replace(opened.text);
                isEdited_ = false;
                if (done) {
                    done();
                }
            }
        )
    );
    const auto own =
        AlertAction::create(tr("Keep This"), AlertAction::Style::Default, [this, done](AlertAction &) {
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

void EditorController::duplicate() {
    save([this] {
        FileTask task;
        const FileOutcome made =
            copyFiles({uriOf(file_)}, uriOf(std::filesystem::path(file_).parent_path()), false, task);
        if (made.problem.empty()) {
            actions_.openWindow(placeOf(made));
        } else {
            tell(tr("It cannot be duplicated"), made.problem);
        }
    });
}

void EditorController::rename(const std::string &name) {
    if (name.empty() || name == std::filesystem::path(file_).filename()) {
        return;
    }
    save([this, name] {
        const FileOutcome renamed = renameFile(uriOf(file_), name);
        if (renamed.problem.empty()) {
            follow(placeOf(renamed));
        } else {
            tell(tr("It keeps its name"), renamed.problem);
        }
    });
}

void EditorController::move() {
    save([this] {
        actions_.chooseNew(file_, [this](const std::string &chosen) {
            if (chosen == file_) {
                return;
            }
            g_autoptr(GFile) from = g_file_new_for_path(file_.c_str());
            g_autoptr(GFile) to = g_file_new_for_path(chosen.c_str());
            g_autoptr(GError) error = nullptr;
            // The one that chooses has asked already whether it takes the place of another.
            if (g_file_move(from, to, G_FILE_COPY_OVERWRITE, nullptr, nullptr, nullptr, &error)) {
                follow(chosen);
            } else {
                tell(tr("It cannot be moved there"), error->message);
            }
        });
    });
}

void EditorController::follow(const std::string &file) {
    file_ = file;
    version_ = openText(file_).version;
    updateOptions();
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
        tr("Do you want to keep this new document?"), tr("It has not been saved in a file yet.")
    );
    alert->addAction(
        AlertAction::create(tr("Delete"), AlertAction::Style::Destructive, [this](AlertAction &) {
            draft_.remove();
            isEdited_ = false;
            actions_.close();
        })
    );
    alert->addAction(AlertAction::create(tr("Cancel"), AlertAction::Style::Cancel));
    const auto keeping = AlertAction::create(tr("Save"), AlertAction::Style::Default, [this](AlertAction &) {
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
    add({.input = "l"}, [this] { askForLine(); });
    add({.input = "f"}, [this] { find(false); });
    add({.input = "f", .modifiers = KeyCommand::Primary | Option}, [this] { find(true); });
    add({.input = "g"}, [this] { finding_->next(false); });
    add({.input = "g", .modifiers = KeyCommand::Primary | Shift}, [this] { finding_->next(true); });
    add({.input = "-"}, [this] { setFontSize(fontSize_ - 1); });
    add({.input = "0"}, [this] { setFontSize(usualFontSize); });
}

} // namespace dewmorph
