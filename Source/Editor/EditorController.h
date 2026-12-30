//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Editor/TextFile.h"
#include "Files/FilesParts.h"
#include "Morphglass/Controllers/NavigationController/NavigationController.h"
#include "Morphglass/Views/TextView/TextView.h"
#include "Services/Kept.h"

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
    std::function<void()> close;
};

// A plain text, as the TextEdit of a Mac has it: what is written goes to its file by itself.
class EditorController final : public morphglass::ViewController, public morphglass::TextViewDelegate {
    public:
    static constexpr lightmorph::Size usualSize{680, 540};
    static constexpr lightmorph::Size leastSize{360, 240};

    static std::shared_ptr<morphglass::NavigationController>
    create(const std::shared_ptr<EditorController> &editor);

    // Without a file it is a new one, or what was left of one.
    EditorController(std::string file, EditorActions actions, std::filesystem::path folder = keptFolder());

    ~EditorController() override;

    const std::shared_ptr<morphglass::TextView> &text() const {
        return text_;
    }

    const std::string &file() const {
        return file_;
    }

    bool isEdited() const {
        return isEdited_;
    }

    // Whether it is asking something.
    bool isCovered() const;

    // Of the bar.
    const std::string &note() const {
        return note_;
    }

    // Then `done`, once it is in its file.
    void save(std::function<void()> done = {});

    void saveAs(std::function<void()> done = {});

    // With what was opened.
    void revert();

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

    void setFontSize(int64_t size);

    void setMonospaced(bool isMonospaced);

    void showFont();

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
    std::string note_;
    int64_t fontSize_;
    bool isMonospaced_;
    std::shared_ptr<morphglass::Timer> saving_;
    std::shared_ptr<morphglass::TextView> text_;
    std::optional<ContentBar> bar_;
    std::shared_ptr<morphglass::BarButtonItem> menuButton_;
};

} // namespace dewmorph
