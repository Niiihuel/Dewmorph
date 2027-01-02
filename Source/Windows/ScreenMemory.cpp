//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Windows/ScreenMemory.h"
#include <algorithm>
#include <cstring>
#include <fcntl.h>
#include <gbm.h>
#include <sys/mman.h>
#include <unistd.h>

namespace dewmorph {

std::shared_ptr<ScreenMemory> ScreenMemory::make(const ScreenLayout &layout) {
    std::shared_ptr<ScreenMemory> memory(new ScreenMemory());
    memory->layout_ = layout;
    memory->size_ = size_t(layout.stride) * layout.height;
    memory->file_ = memfd_create("dewmorph", MFD_CLOEXEC);
    if (memory->file_ < 0 || ftruncate(memory->file_, static_cast<off_t>(memory->size_)) != 0) {
        return nullptr;
    }
    void *bytes = mmap(nullptr, memory->size_, PROT_READ, MAP_SHARED, memory->file_, 0);
    if (bytes == MAP_FAILED) {
        return nullptr;
    }
    memory->bytes_ = bytes;
    return memory;
}

std::shared_ptr<ScreenMemory> ScreenMemory::makeOnCard(
    const std::shared_ptr<gbm_device> &card, const ScreenLayout &layout, std::vector<uint64_t> ways
) {
    // What draws takes the whole picture in a single plane, without a second one that says how it is packed.
    const auto drawn = lightmorph::screenPictureModifiers();
    std::erase_if(ways, [&](uint64_t way) {
        return std::ranges::find(drawn, way) == drawn.end() ||
               gbm_device_get_format_modifier_plane_count(card.get(), GBM_FORMAT_XRGB8888, way) != 1;
    });
    if (ways.empty()) {
        return nullptr;
    }
    std::shared_ptr<ScreenMemory> memory(new ScreenMemory());
    memory->card_ = card;
    memory->object_ = gbm_bo_create_with_modifiers2(
        card.get(),
        layout.width,
        layout.height,
        GBM_FORMAT_XRGB8888,
        ways.data(),
        static_cast<unsigned>(ways.size()),
        GBM_BO_USE_RENDERING
    );
    if (!memory->object_) {
        return nullptr;
    }
    memory->layout_ = layout;
    memory->file_ = gbm_bo_get_fd(memory->object_);
    return memory->file_ < 0 ? nullptr : memory;
}

ScreenMemory::~ScreenMemory() {
    if (bytes_) {
        munmap(bytes_, size_);
    }
    if (file_ >= 0) {
        close(file_);
    }
    if (object_) {
        gbm_bo_destroy(object_);
    }
}

lightmorph::VideoPlane ScreenMemory::plane() const {
    lightmorph::VideoPlane plane{.width = layout_.width, .height = layout_.height, .components = 4};
    if (object_) {
        plane.bytesPerRow = gbm_bo_get_stride_for_plane(object_, 0);
        plane.buffer = file_;
        plane.offset = gbm_bo_get_offset(object_, 0);
        plane.modifier = gbm_bo_get_modifier(object_);
    } else {
        plane.bytesPerRow = layout_.stride;
        plane.pixels = static_cast<const uint8_t *>(bytes_);
        plane.buffer = -1;
    }
    return plane;
}

std::vector<uint32_t> ScreenMemory::values() const {
    const auto *rows = static_cast<const uint8_t *>(bytes_);
    uint32_t stride = layout_.stride;
    void *map = nullptr;
    if (object_) {
        rows = static_cast<const uint8_t *>(gbm_bo_map(
            object_, 0, 0, layout_.width, layout_.height, GBM_BO_TRANSFER_READ, &stride, &map
        ));
        if (!rows) {
            return {};
        }
    }
    std::vector<uint32_t> values(size_t(layout_.width) * layout_.height);
    for (size_t row = 0; row < layout_.height; ++row) {
        std::memcpy(&values[row * layout_.width], rows + row * stride, size_t(layout_.width) * 4);
    }
    if (object_) {
        gbm_bo_unmap(object_, map);
    }
    return values;
}

std::shared_ptr<gbm_device> openCard() {
    const auto path = lightmorph::videoDecodingDevice();
    const int file = path.empty() ? -1 : open(path.c_str(), O_RDWR | O_CLOEXEC);
    if (file < 0) {
        return nullptr;
    }
    if (gbm_device *const card = gbm_create_device(file)) {
        return {card, [file](gbm_device *device) {
                    gbm_device_destroy(device);
                    close(file);
                }};
    }
    close(file);
    return nullptr;
}

} // namespace dewmorph
