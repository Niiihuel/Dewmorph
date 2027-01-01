//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/FilesParts.h"
#include "Morphglass/Controllers/SearchController/SearchController.h"
#include "Morphglass/Controllers/SplitViewController/SplitViewController.h"
#include "Viewer/Document.h"
#include "Viewer/SheetsView.h"
#include "Viewer/ThumbnailsView.h"

namespace dewmorph {

// Where the work is done, each one a thread that does one thing at a time.
enum class ViewerQueue { Document, Thumbnails };
inline constexpr size_t viewerQueueCount = 2;

struct ViewerActions {
    // `done` comes back on the main thread.
    std::function<void(
        ViewerQueue queue,
        std::function<void()> work,
        std::function<void()> done,
        unsigned delayInMilliseconds
    )>
        perform;
    std::function<void(const std::string &text)> copy;
    std::function<void(const std::string &address)> openAddress;
    // For the window to say what is in it.
    std::function<void(const std::string &name)> rename;
    std::function<void()> fillScreen;
    // For another file.
    std::function<void()> choose;
    std::function<void()> close;
};

// A document, or the pictures of a folder one at a time, as in the Preview of a Mac.
class ViewerController final : public morphglass::ViewController, public morphglass::SearchResultsUpdating {
    public:
    static constexpr lightmorph::Size leastSize{700, 460};

    // For this document, on a screen of this size.
    static lightmorph::Size windowSize(const Document *document, lightmorph::Size screen, double density);

    // The window, which has it beside the thumbnails.
    static std::shared_ptr<morphglass::SplitViewController>
    create(const std::shared_ptr<ViewerController> &viewer);

    // What was opened of one of the files that are given.
    ViewerController(
        std::vector<std::string> files, size_t file, OpenedDocument first, ViewerActions actions
    );

    ~ViewerController() override;

    // Whether a press there moves the window.
    bool isGrip(lightmorph::Point point) const;

    const std::shared_ptr<SheetsView> &sheets() const {
        return sheets_;
    }

    const std::shared_ptr<ThumbnailsView> &thumbnails() const {
        return thumbnails_;
    }

    const std::string &file() const {
        return files_[file_];
    }

    const std::string &selectedText() const {
        return selected_;
    }

    // Of what was found, and how many there are.
    std::pair<size_t, size_t> found() const {
        return {current_, found_.size()};
    }

    void open(size_t file);

    void setShowsThumbnails(bool shows);

    void showInfo();

    void updateSearchResults(morphglass::SearchController &search) override;

    protected:
    void viewDidLoad() override;

    void viewDidLayoutSubviews() override;

    private:
    void show(OpenedDocument opened);

    void showProblem();

    void askForPassword(bool isWrong);

    void tell(const std::string &title, const std::string &problem);

    void addKeys(morphglass::ViewController &window);

    bool isCovered() const;

    // The next page, or the next picture.
    void step(int by);

    std::shared_ptr<morphglass::Menu> viewMenu();

    std::shared_ptr<morphglass::Menu> shareMenu();

    void updateTitle();

    void updateButtons();

    void press(Spot spot);

    void select(Spot from, Spot to, Document::Unit unit);

    // One page after another, for what is seen to be drawn in between.
    void find(size_t page);

    void goToFound(int by);

    // The next picture of one that moves.
    void animate(double delay);

    std::vector<std::string> files_;
    size_t file_ = 0;
    OpenedDocument first_;
    bool needsPassword_ = false;
    std::string problem_;
    const ViewerActions actions_;
    std::shared_ptr<Document> document_;
    // Of the document that is seen: what comes later for another one is of no use.
    std::shared_ptr<std::atomic<bool>> isOpen_ = std::make_shared<std::atomic<bool>>(true);
    std::shared_ptr<std::atomic<bool>> isFinding_ = std::make_shared<std::atomic<bool>>(false);
    std::shared_ptr<ContentSheet> ground_;
    std::shared_ptr<SheetsView> sheets_;
    std::shared_ptr<ThumbnailsView> thumbnails_;
    std::shared_ptr<morphglass::SearchController> search_;
    std::optional<ContentBar> bar_;
    std::shared_ptr<morphglass::BarButtonItem> smaller_;
    std::shared_ptr<morphglass::BarButtonItem> larger_;
    std::shared_ptr<morphglass::BarButtonItem> turn_;
    std::shared_ptr<morphglass::BarButtonItem> actual_;
    std::shared_ptr<morphglass::BarButtonItem> markup_;
    std::shared_ptr<morphglass::BarButtonItem> info_;
    std::shared_ptr<morphglass::BarButtonItem> share_;
    std::shared_ptr<morphglass::View> line_;
    std::weak_ptr<morphglass::SplitViewController> window_;
    std::weak_ptr<morphglass::ViewController> sheet_;
    std::string selected_;
    size_t selecting_ = 0;
    std::string searched_;
    std::vector<Mark> found_;
    size_t current_ = 0;
};

} // namespace dewmorph
