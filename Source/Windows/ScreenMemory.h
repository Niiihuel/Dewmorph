//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#pragma once

#include "Scene/VideoFrame.h"
#include <memory>
#include <vector>

struct gbm_bo;
struct gbm_device;

namespace dewmorph {

// How a picture of the screen lies in memory, as the compositor writes it.
struct ScreenLayout {
    // Of wl_shm.
    uint32_t format = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t stride = 0;

    bool operator==(const ScreenLayout &) const = default;
};

// Where the compositor writes one. Nothing of it is of Wayland, so that what draws it can keep it for as long
// as it needs to.
class ScreenMemory final {
    public:
    // Of the processor. Null when there is none.
    static std::shared_ptr<ScreenMemory> make(const ScreenLayout &layout);

    // Of the graphics card that draws, so that no pixel goes through the processor, in one of these ways to
    // lay it out. It has four bytes a pixel: blue, green, red and one that says nothing. Null when it cannot.
    static std::shared_ptr<ScreenMemory>
    makeOnCard(const std::shared_ptr<gbm_device> &card, const ScreenLayout &layout, std::vector<uint64_t> ways);

    ~ScreenMemory();

    ScreenMemory(const ScreenMemory &) = delete;

    ScreenMemory &operator=(const ScreenMemory &) = delete;

    const ScreenLayout &layout() const {
        return layout_;
    }

    bool isOnCard() const {
        return object_ != nullptr;
    }

    // For the compositor to write in.
    int file() const {
        return file_;
    }

    // For what draws it. The processor's has `pixels`, and the card's has the file as its `buffer`.
    lightmorph::VideoPlane plane() const;

    // All of its rows, without what is between them. Empty when they cannot be read.
    std::vector<uint32_t> values() const;

    private:
    ScreenMemory() = default;

    ScreenLayout layout_;
    int file_ = -1;
    size_t size_ = 0;
    void *bytes_ = nullptr;
    std::shared_ptr<gbm_device> card_;
    gbm_bo *object_ = nullptr;
};

// The card that draws, or null when it does not take memory from others.
std::shared_ptr<gbm_device> openCard();

} // namespace dewmorph
