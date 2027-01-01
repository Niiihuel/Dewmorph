//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Editor/TextChanges.h"
#include "Editor/TextFile.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Editor/FindBar.h"
#include "Windows/TitleBar.h"
#include "Morphglass/Views/TextView/TextView.h"
#include "Services/Kept.h"
#include <functional>

namespace morphglass {
class Menu;
class Timer;
} // namespace morphglass

namespace dewmorph {

struct EditorActions {
    // For the window to say what is in it.
    std::function<void(const std::string &name)> rename;
    // For another file, in a window of its own.
    std::function<void()> choose;
    // Where a text goes, which begins in this folder or with this file.
    std::function<void(const std::string &file, std::function<void(std::string chosen)> done)> chooseNew;
    // Of a file, or an empty one.
    std::function<void(const std::string &file)> openWindow;
    std::function<void(const std::string &file)> showInFolder;
    std::function<void()> close;
};

// A plain text, as the TextEdit of a Mac has it: what is written goes to its file by itself.
class EditorController final : public morphglass::ViewController, public morphglass::TextViewDelegate {
    public:
    static constexpr lightmorph::Size usualSize{680, 520};
    static constexpr lightmorph::Size leastSize{360, 240};

    static std::shared_ptr<morphglass::NavigationController>
    create(const std::shared_ptr<EditorController> &editor);

    // Without a file it is a new one, or what was left of one.
    EditorController(std::string file, EditorActions actions, std::filesystem::path folder = keptFolder());

    ~EditorController() override;

    std::shared_ptr<morphglass::TextView> text() const;

    const std::string &file() const {
        return file_;
    }

    bool isEdited() const {
        return isEdited_;
    }

    const std::shared_ptr<TitleBar> &title() const {
        return title_;
    }

    const std::shared_ptr<FindBar> &finding() const {
        return finding_;
    }

    // Whether a press there moves the window.
    bool isGrip(lightmorph::Point point) const;

    // Whether it is asking something.
    bool isCovered() const;

    // Then `done`, once it is in its file.
    void save(std::function<void()> done = {});

    void saveAs(std::function<void()> done = {});

    // With what was opened.
    void revert();

    // Beside it, in a window of its own.
    void duplicate();

    void rename(const std::string &name);

    // To a file that is chosen.
    void move();

    // Of what is selected, or of the word where the caret is.
    void changeCase(LetterCase letters);

    // Selects it, from 1.
    void goToLine(size_t line);

    // Asks what to do with a new one that has something.
    void close();

    // The program ends, and there is nobody to ask: nothing is lost.
    void finish();

    void textViewDidChange(morphglass::TextView &text) override;

    protected:
    void viewDidLoad() override;

    void viewDidAppear(bool animated) override;

    void viewDidLayoutSubviews() override;

    private:
    class Text;

    void addKeys(morphglass::ViewController &window);

    void show(OpenedText opened);

    void updateTitle();

    void updateMenu();

    // All that goes with them.
    void updateOptions();

    void setFontSize(int64_t size);

    void showFont();

    void find(bool replaces);

    void askForLine();

    // Something to write in an alert, and what to do with it.
    void
    ask(const std::string &title,
        const std::string &proposed,
        const char *accept,
        std::function<void(const std::string &answer)> done);

    // The file has another place.
    void follow(const std::string &file);

    // An option that stays from one time to the next.
    void change(bool &option, const char *name);

    void tell(const std::string &title, const std::string &problem);

    // It is not the one that was opened any more.
    void askWhich(std::function<void()> done);

    // Puts another text in the place of all of it, which can be undone.
    void replace(const std::string &text);

    const EditorActions actions_;
    const std::filesystem::path folder_;
    std::string file_;
    Draft draft_;
    TextForm form_;
    std::string version_;
    // To go back to.
    std::string first_;
    std::string problem_;
    bool isLocked_ = false;
    bool isEdited_ = false;
    // It is being asked about, and nothing is written by itself meanwhile.
    bool isAsking_ = false;
    // By the user, who only wants to read it.
    bool isPrevented_ = false;
    int64_t fontSize_;
    bool isProportional_;
    bool hasSmartQuotes_;
    bool hasSmartDashes_;
    std::shared_ptr<morphglass::Timer> saving_;
    std::shared_ptr<Text> text_;
    std::shared_ptr<TitleBar> title_;
    std::shared_ptr<FindBar> finding_;
};

} // namespace dewmorph
