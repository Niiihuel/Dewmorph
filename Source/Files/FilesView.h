//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/Folder.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Interactions/DragSession/DragSession.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace morphglass {
class CollectionView;
class CollectionViewFlowLayout;
class ImageView;
class Label;
class Menu;
class TextField;
} // namespace morphglass

namespace dewmorph {

// As icons, as a list with their dates, sizes and kinds, as one of the columns of a path, or in a line under
// what is in the one that is selected.
enum class FilesWay { Icons, List, Columns, Gallery };

// The files of a folder.
class FilesView final : public morphglass::View {
    public:
    // Of the titles over a list.
    static constexpr double headerHeight = 27;

    struct Handlers {
        // Those that are selected.
        std::function<void()> open;
        std::function<void()> select;
        std::function<void(FileOrder order)> sort;
        std::function<void(const FileEntry &entry, const std::string &name)> rename;
        // Of what is selected, or of the folder when nothing is.
        std::function<std::shared_ptr<morphglass::Menu>()> menu;
        // What it is drawn with. Null while it is looked for, and then `updateLooks` is called.
        std::function<std::shared_ptr<const morphglass::Image>(const FileEntry &entry, bool isSmall)> look;
        // The user turns to these files, of those that are seen.
        std::function<void()> activate;
        // To the column at one side, or at the other.
        std::function<void(int step)> across;
        // To see what is in the one that is selected.
        std::function<void()> peek;
        // Escape. Whether there was something to leave.
        std::function<bool()> leave;
        // Return, when it is not for the name. Whether it was for something else.
        std::function<bool()> enter;
        // What would happen to what is dragged to a folder, which is empty for the one that is seen, and to
        // do it.
        std::function<
            morphglass::DropOperation(const std::string &folder, const morphglass::DragSession &session)>
            propose;
        std::function<void(const std::string &folder, const morphglass::DragSession &session)> drop;
        // What is dragged leaves the window.
        std::function<void(const std::vector<std::string> &uris)> dragOut;
    };

    static std::shared_ptr<FilesView> create(Handlers handlers);

    // Of another folder, or what there is now in the same one, where what was selected stays so.
    void setEntries(std::vector<FileEntry> entries, bool isOther);

    void setOrder(FileOrder order, bool isAscending);

    void setWay(FilesWay way);

    // Whether the keyboard is for these ones, or for those of another column.
    void setActive(bool isActive);

    // The keyboard goes to the one that it was at, or to the first one.
    void focus();

    void updateLooks();

    const std::vector<FileEntry> &entries() const {
        return entries_;
    }

    std::vector<FileEntry> selected() const;

    // Those of these addresses that are there. The first one comes into sight.
    void select(const std::vector<std::string> &uris);

    // The name of the one that is selected becomes a field.
    void beginRenaming();

    void endRenaming(bool isKept);

    const std::shared_ptr<morphglass::TextField> &field() const {
        return field_;
    }

    // The arrows, Home and End, and the first letters of a name.
    bool handleKeyEvent(const morphglass::KeyEvent &event) override;

    const std::shared_ptr<morphglass::CollectionView> &grid() const {
        return grid_;
    }

    // Null when it is not in sight.
    std::shared_ptr<morphglass::View> cell(size_t index) const;

    // The title of a column, which sorts by it.
    std::shared_ptr<morphglass::Control> title(FileOrder order) const;

    protected:
    void layoutSubviews() override;

    private:
    class Cell;
    class Content;
    class Grid;

    struct Title {
        FileOrder order;
        std::shared_ptr<morphglass::Control> control;
        std::shared_ptr<morphglass::Label> label;
        std::shared_ptr<morphglass::ImageView> arrow;
        std::shared_ptr<morphglass::View> line;
    };

    FilesView() = default;

    std::optional<size_t> indexOf(const std::string &uri) const;

    void press(std::optional<size_t> index, bool isAdded, bool isRange);

    // From the anchor to it.
    void extendTo(size_t index);

    void setSelected(std::set<std::string> uris);

    void showSelection();

    void focusLead();

    void showLead(bool isAnimated);

    void find(const std::string &letters);

    void placeField();

    void placeStripes();

    bool isRow() const {
        return way_ == FilesWay::List || way_ == FilesWay::Columns;
    }

    // A folder that something is dragged over.
    void setTarget(const std::string &uri);

    Handlers handlers_;
    std::vector<FileEntry> entries_;
    std::set<std::string> selected_;
    // Where the keyboard is, and where a range begins.
    std::string lead_;
    std::string anchor_;
    FilesWay way_ = FilesWay::Icons;
    bool isActive_ = true;
    std::string target_;
    FileOrder order_ = FileOrder::Name;
    bool isAscending_ = true;
    // What was typed of a name, and when.
    std::string typed_;
    double typedAt_ = 0;
    std::string renamed_;
    std::shared_ptr<Content> content_;
    std::shared_ptr<morphglass::CollectionViewFlowLayout> layout_;
    std::shared_ptr<morphglass::CollectionView> grid_;
    std::shared_ptr<morphglass::View> line_;
    std::shared_ptr<morphglass::View> stripes_;
    std::vector<Title> titles_;
    std::shared_ptr<morphglass::TextField> field_;
};

} // namespace dewmorph
