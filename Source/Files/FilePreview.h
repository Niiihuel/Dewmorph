//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#pragma once

#include "Files/Folder.h"
#include "Morphglass/Images/Image.h"
#include "Morphglass/Views/Control/Control.h"
#include "Morphglass/Views/View/View.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace morphglass {
class ImageView;
class Label;
class TextView;
} // namespace morphglass

namespace dewmorph {

// What is in a file, as far as it can be seen without its application: a picture, or how a text begins. Of the
// others their icon.
class FilePreview final : public morphglass::View {
    public:
    // What there is around it.
    enum class Facts { None, Below, Beside };

    struct Content {
        std::shared_ptr<const morphglass::Image> picture;
        std::string text;
    };

    struct Handlers {
        std::function<void(const FileEntry &entry, std::function<void(Content content)> done)> load;
        // As `FilesView::Handlers::look`.
        std::function<std::shared_ptr<const morphglass::Image>(const FileEntry &entry, bool isSmall)> look;
    };

    static std::shared_ptr<FilePreview> create(Handlers handlers, Facts facts);

    void show(const FileEntry &entry);

    // None.
    void clear();

    void updateLook();

    const FileEntry &entry() const {
        return entry_;
    }

    const Content &content() const {
        return content_;
    }

    // How large it would be within this, for a window around it.
    lightmorph::Size sizeThatFits(lightmorph::Size size) const override;

    protected:
    void layoutSubviews() override;

    private:
    FilePreview() = default;

    void update();

    Handlers handlers_;
    Facts facts_ = Facts::None;
    FileEntry entry_;
    Content content_;
    // Answers of those before may still come.
    size_t loading_ = 0;
    std::shared_ptr<morphglass::View> shade_;
    std::shared_ptr<morphglass::ImageView> picture_;
    std::shared_ptr<morphglass::TextView> text_;
    std::shared_ptr<morphglass::Label> name_;
    std::shared_ptr<morphglass::Label> kind_;
    std::vector<std::shared_ptr<morphglass::Label>> titles_;
    std::vector<std::shared_ptr<morphglass::Label>> values_;
};

// The files over the window that they are in, as with the space bar in a Mac.
class QuickLook final : public morphglass::View {
    public:
    struct Handlers {
        std::function<void()> open;
        std::function<void()> close;
    };

    static std::shared_ptr<QuickLook> create(FilePreview::Handlers handlers, Handlers actions);

    void show(const FileEntry &entry);

    void updateLook() {
        preview_->updateLook();
    }

    // From where the file is in this view, and back.
    void appear(lightmorph::Rect from);

    void disappear(lightmorph::Rect to, std::function<void()> done);

    const std::shared_ptr<FilePreview> &preview() const {
        return preview_;
    }

    protected:
    void layoutSubviews() override;

    private:
    QuickLook() = default;

    void place(lightmorph::Rect from);

    std::shared_ptr<morphglass::View> panel_;
    std::shared_ptr<morphglass::Control> close_;
    std::shared_ptr<morphglass::Control> open_;
    std::shared_ptr<morphglass::Label> openText_;
    std::shared_ptr<morphglass::Label> name_;
    std::shared_ptr<FilePreview> preview_;
};

} // namespace dewmorph
