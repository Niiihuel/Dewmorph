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
#include <optional>
#include <string>
#include <vector>

namespace morphglass {
class Button;
class ImageView;
class Label;
class Menu;
class TextView;
class VisualEffectView;
} // namespace morphglass

namespace dewmorph {

// What is in a file, as far as it can be seen without its application: a picture, or how a text begins. Of
// the others their icon.
class FilePreview final : public morphglass::View {
    public:
    // What there is around it.
    enum class Facts { None, Below, Beside };

    struct Content {
        std::shared_ptr<const morphglass::Image> picture;
        std::string text;
        int64_t created = 0;
        int64_t opened = 0;
        // Of the picture as it is in the file.
        lightmorph::Size pixels;
    };

    // It waits for the disk.
    static Content read(const FileEntry &entry);

    struct Handlers {
        std::function<void(const FileEntry &entry, std::function<void(Content content)> done)> load;
        // As `FilesView::Handlers::look`.
        std::function<std::shared_ptr<const morphglass::Image>(const FileEntry &entry, bool isSmall)> look;
    };

    // What can be done with the file, at the foot of what is told of it.
    struct Actions {
        std::function<void()> markup;
        std::function<void()> info;
    };

    static std::shared_ptr<FilePreview> create(Handlers handlers, Facts facts, Actions actions = {});

    // The rest of what can be done with it.
    void setMenu(std::shared_ptr<morphglass::Menu> menu);

    void show(const FileEntry &entry);

    // What is seen has all of the room and these corners, without a shadow: there is a panel around it.
    void setFills(double radius);

    // None.
    void clear();

    void updateLook();

    // What is told beside it has a surface of its own, which goes on over the bar above. Under the picture
    // there is something else.
    void setEdges(double above, double foot);

    // Of that surface, or none where there is no room for it.
    double paneWidth() const;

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

    void addActions(Actions actions);

    void layoutActions(lightmorph::Rect row);

    void layoutFacts(lightmorph::Rect room, double name, double gap);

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
    std::vector<std::shared_ptr<morphglass::View>> lines_;
    std::shared_ptr<morphglass::Label> factsTitle_;
    std::shared_ptr<morphglass::Label> tagsTitle_;
    std::shared_ptr<morphglass::Label> tags_;
    std::shared_ptr<morphglass::View> pane_;
    // The ground of the actions, with its line.
    std::shared_ptr<morphglass::View> actions_;
    std::shared_ptr<morphglass::Button> markup_;
    std::shared_ptr<morphglass::Button> more_;
    std::shared_ptr<morphglass::Button> info_;
    std::shared_ptr<morphglass::ImageView> icon_;
    std::optional<double> radius_;
    double above_ = 0;
    double foot_ = 0;
};

// The files over the window that they are in, as the space bar has them in a Mac. What has nothing to see is
// its icon, with what there is to know of it.
class QuickLook final : public morphglass::View {
    public:
    struct Handlers {
        std::function<void()> open;
        std::function<void()> close;
        std::function<void()> markup;
        std::function<void()> turn;
        std::function<std::shared_ptr<morphglass::Menu>()> share;
        // Of the program that opens it, or empty without one.
        std::function<std::string(const FileEntry &entry)> program;
        // What is in a folder, which takes its time. The one before is no longer waited for.
        std::function<void(const FileEntry &entry, std::function<void(const std::string &text)> done)>
            measure;
    };

    static std::shared_ptr<QuickLook> create(FilePreview::Handlers handlers, Handlers actions);

    void show(const FileEntry &entry);

    void updateLook();

    // From where the file is in this view, and back.
    void appear(lightmorph::Rect from);

    void disappear(lightmorph::Rect to, std::function<void()> done);

    const std::shared_ptr<FilePreview> &preview() const {
        return preview_;
    }

    // Under the name of what has nothing to see.
    const std::shared_ptr<morphglass::Label> &facts() const {
        return facts_;
    }

    // All of the window, and back.
    void setFull(bool isFull);

    protected:
    void layoutSubviews() override;

    private:
    QuickLook() = default;

    void build(FilePreview::Handlers handlers);

    bool hasContent() const;

    void resize();

    void place(lightmorph::Rect from);

    Handlers actions_;
    std::function<std::shared_ptr<const morphglass::Image>(const FileEntry &entry, bool isSmall)> look_;
    bool isFull_ = false;
    std::shared_ptr<morphglass::VisualEffectView> panel_;
    std::shared_ptr<morphglass::Control> close_;
    std::shared_ptr<morphglass::Control> full_;
    std::shared_ptr<morphglass::Button> markup_;
    std::shared_ptr<morphglass::Button> turn_;
    std::shared_ptr<morphglass::Button> share_;
    std::shared_ptr<morphglass::Control> open_;
    std::shared_ptr<morphglass::Label> openText_;
    std::shared_ptr<morphglass::Label> name_;
    std::shared_ptr<morphglass::ImageView> icon_;
    std::shared_ptr<morphglass::Label> title_;
    std::shared_ptr<morphglass::Label> facts_;
    std::shared_ptr<morphglass::Label> modified_;
    std::shared_ptr<FilePreview> preview_;
};

} // namespace dewmorph
