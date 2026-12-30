//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Images/Image.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace dewmorph {

// A place in a document, in the points of its page from the corner above at the left, however it is turned.
struct Spot {
    size_t page = 0;
    lightmorph::Point point;
};

// Where something is in a document.
struct Mark {
    size_t page = 0;
    std::vector<lightmorph::Rect> places;
};

struct SelectedText {
    std::string text;
    std::vector<Mark> marks;
};

// Where a link goes: in the document, or out of it.
struct DocumentLink {
    std::optional<Spot> spot;
    std::string address;
};

// The same place once its page is turned to the right this many times.
lightmorph::Point turned(lightmorph::Point point, lightmorph::Size page, int turns);

lightmorph::Rect turned(lightmorph::Rect rect, lightmorph::Size page, int turns);

lightmorph::Size turned(lightmorph::Size page, int turns);

// A picture, or a PDF. What it is does not change, and all the rest is asked of it on one thread at a time, which
// is not the main one, since it can take long.
class Document {
    public:
    enum class Unit { Glyph, Word, Everything };

    virtual ~Document() = default;

    // In points, and in pixels for a picture.
    const std::vector<lightmorph::Size> &pages() const {
        return pages_;
    }

    bool isPicture() const {
        return isPicture_;
    }

    // To show, each with its name.
    const std::vector<std::pair<std::string, std::string>> &facts() const {
        return facts_;
    }

    // With this many pixels for each point. Those of a picture are its own.
    virtual std::shared_ptr<const morphglass::Image> draw(size_t page, double scale, int turns) = 0;

    // How long the last one that was drawn is seen before the next, in seconds. Zero for what does not move.
    virtual double delay() const {
        return 0;
    }

    // The next of a picture that moves is what is drawn from now on.
    virtual void advance() {}

    virtual SelectedText select(Spot, Spot, Unit) {
        return {};
    }

    virtual std::vector<lightmorph::Rect> find(size_t, const std::string &) {
        return {};
    }

    virtual std::optional<DocumentLink> linkAt(Spot) {
        return std::nullopt;
    }

    protected:
    std::vector<lightmorph::Size> pages_;
    std::vector<std::pair<std::string, std::string>> facts_;
    bool isPicture_ = false;
};

struct OpenedDocument {
    // Null when it could not be, and then why.
    std::shared_ptr<Document> document;
    std::string problem;
    bool needsPassword = false;
};

OpenedDocument openDocument(const std::string &file, const std::string &password = "");

bool isPictureFile(const std::string &file);

// Those of its folder, by their names, with it among them.
std::vector<std::string> picturesBeside(const std::string &file);

} // namespace dewmorph
