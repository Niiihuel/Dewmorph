//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/View/View.h"
#include "Storage/StorageScan.h"
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class Chart;
class HoverGestureRecognizer;
class Label;
class TableView;
class TapGestureRecognizer;
} // namespace morphglass

namespace dewmorph {

// The largest ones of a folder have a color each, which they keep while others come and go.
using StorageColors = std::map<std::string, size_t>;

// With those of before, if it is the same folder.
StorageColors storageColors(const StorageItem &folder, const StorageColors &before = {});

// Text for the user, whatever the disk has.
std::string storageTitle(const StorageItem &item);

// What a folder has as a ring, and around it what is in each: the names are in the list beside it.
class StorageRing final : public morphglass::View {
    public:
    struct Handlers {
        // Under the pointer, or none.
        std::function<void(const std::string &name)> point;
        std::function<void(const std::string &name)> press;
        // The middle.
        std::function<void()> leave;
    };

    struct Slice {
        std::string name;
        // None for what is too small, all of it together.
        std::optional<size_t> color;
        uint64_t size = 0;
        // Of a folder, what is in it, and the last one what is left.
        std::vector<uint64_t> parts{};

        bool operator==(const Slice &) const = default;
    };

    static std::vector<Slice> slices(const StorageItem &folder, const StorageColors &colors);

    static std::shared_ptr<StorageRing> create(Handlers handlers);

    // Another folder comes at once, and the same one goes on from what it had.
    void show(const StorageItem &folder, const StorageColors &colors, bool isOther);

    // The others are paler. None has them all as they are.
    void setHighlighted(const std::string &name);

    // In the middle, and under it all.
    void setText(const std::string &size, const std::string &name, const std::string &note);

    const std::string &size() const;

    // The one at a place, which has no name between them.
    std::string sliceAt(lightmorph::Point point) const;

    protected:
    void layoutSubviews() override;

    private:
    StorageRing() = default;

    void draw(bool isAnimated);

    lightmorph::Rect circle() const;

    bool isMiddle(lightmorph::Point point) const;

    void hover(morphglass::HoverGestureRecognizer &gesture);

    void tap(morphglass::TapGestureRecognizer &gesture);

    Handlers handlers_;
    std::vector<Slice> slices_;
    std::string highlighted_;
    std::string pointed_;
    std::shared_ptr<morphglass::Chart> inner_;
    std::shared_ptr<morphglass::Chart> outer_;
    std::shared_ptr<morphglass::Label> size_;
    std::shared_ptr<morphglass::Label> name_;
    std::shared_ptr<morphglass::Label> note_;
};

// What a folder has, from the largest.
class StorageList final : public morphglass::View {
    public:
    struct Handlers {
        std::function<void()> select;
        std::function<void(const std::string &name)> point;
        std::function<void(const std::string &name)> open;
        std::function<void()> leave;
        std::function<void(const std::string &name)> showInFolder;
        std::function<void()> trash;
        std::function<bool(const std::string &name)> canTrash;
    };

    static std::shared_ptr<StorageList> create(Handlers handlers);

    void show(const std::vector<StorageItem> &items, const StorageColors &colors);

    size_t count() const {
        return rows_.size();
    }

    // Empty when there is none.
    const std::string &selected() const {
        return selected_;
    }

    void select(const std::string &name);

    // For the arrows, after something else was pressed.
    void takeKeyboard();

    // From the ring.
    void setPointed(const std::string &name);

    const std::shared_ptr<morphglass::TableView> &list() const {
        return list_;
    }

    protected:
    void layoutSubviews() override;

    private:
    class Content;
    class List;
    class Row;
    class Cell;

    struct Line {
        std::string name;
        std::string title;
        std::string size;
        StorageItem::Kind kind;
        std::optional<size_t> color;
    };

    StorageList() = default;

    std::optional<size_t> indexOf(const std::string &name) const;

    bool hasFocus() const;

    void focus(size_t row);

    void showSelection();

    Handlers handlers_;
    std::vector<Line> rows_;
    std::string selected_;
    std::string pointed_;
    std::shared_ptr<Content> content_;
    std::shared_ptr<morphglass::TableView> list_;
};

} // namespace dewmorph
