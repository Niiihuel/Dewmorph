//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Morphglass/Views/View/View.h"
#include "Updates/ReleaseNotes.h"
#include <memory>
#include <vector>

namespace dewmorph {

// What is new in a version, to be read, with its pictures and its videos among the text.
class NotesView final : public morphglass::View {
    public:
    static std::shared_ptr<NotesView> create() {
        return std::shared_ptr<NotesView>(new NotesView());
    }

    void setNotes(const UpdateNotes &notes);

    // Another one each time that it may have another height.
    int revision() const {
        return revision_;
    }

    lightmorph::Size sizeThatFits(lightmorph::Size available) const override;

    protected:
    void layoutSubviews() override;

    private:
    NotesView() = default;

    struct Part {
        NoteBlock block;
        std::shared_ptr<morphglass::View> view;
        // Of what there is to see, in points: its height follows the width.
        lightmorph::Size natural{};
        bool isLoaded = false;
    };

    // Places them in this width when `moves`, and tells how tall they are.
    double stack(double width, bool moves) const;

    std::vector<ReleaseNotes> releases_;
    std::vector<Part> parts_;
    int revision_ = 0;
};

} // namespace dewmorph
