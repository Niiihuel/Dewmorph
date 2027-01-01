//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Images/Orientation.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <png.h>
#include <vector>

namespace dewmorph {
namespace {

using std::string_literals::operator""s;
using std::string_view_literals::operator""sv;

constexpr auto jpegStart = "\xFF\xD8"sv;
constexpr auto exifName = "Exif\0\0"sv;
constexpr size_t mostSegment = 0xFFFF;
constexpr uint16_t orientationTag = 0x0112;
constexpr size_t entrySize = 12;
constexpr size_t mostSide = 1 << 16;
constexpr size_t mostPixels = 1 << 28;

uint8_t byteAt(std::string_view bytes, size_t at) {
    return static_cast<uint8_t>(bytes[at]);
}

// Where a part of the head of a JPEG is, with its mark and its length.
struct Segment {
    size_t start = 0;
    size_t size = 0;
};

// That with the Exif. If there is none, an empty one where it would go.
std::optional<Segment> exifOf(std::string_view picture) {
    if (!picture.starts_with(jpegStart)) {
        return std::nullopt;
    }
    size_t place = jpegStart.size();
    for (size_t at = place; at + 4 <= picture.size() && byteAt(picture, at) == 0xFF;) {
        const uint8_t mark = byteAt(picture, at + 1);
        const size_t size = 2 + (byteAt(picture, at + 2) << 8 | byteAt(picture, at + 3));
        // From here on there are pixels.
        if (mark == 0xDA || size < 4 || at + size > picture.size()) {
            break;
        }
        if (mark == 0xE1 && picture.substr(at + 4, size - 4).starts_with(exifName)) {
            return Segment{at, size};
        }
        // JFIF wants to be the first one.
        if (mark == 0xE0 && at == place) {
            place = at + size;
        }
        at += size;
    }
    return Segment{place, 0};
}

// The block of a TIFF that the Exif is, in which each number goes by the order that it says.
class Tiff {
    public:
    explicit Tiff(std::string bytes) : bytes_(std::move(bytes)) {
        isLittle_ = bytes_.starts_with("II");
        isGood_ = bytes_.size() >= 8 && (isLittle_ || bytes_.starts_with("MM")) && read(2, 2) == 42;
        first_ = isGood_ ? read(4, 4) : 0;
        isGood_ = isGood_ && first_ + 2 <= bytes_.size() &&
                  first_ + 2 + read(first_, 2) * entrySize + 4 <= bytes_.size();
    }

    bool isGood() const {
        return isGood_;
    }

    int orientation() const {
        const size_t entry = find();
        const uint32_t value = entry ? read(entry + 8, 2) : 1;
        return value >= 1 && value <= 8 ? static_cast<int>(value) : 1;
    }

    void setOrientation(int orientation) {
        size_t entry = find();
        if (!entry) {
            // What is in it is told by its place, so nothing moves: a longer list goes at the end.
            const uint32_t count = read(first_, 2);
            std::string list = bytes_.substr(first_ + 2, count * entrySize + 4);
            size_t at = 0;
            while (at < count && read(first_ + 2 + at * entrySize, 2) < orientationTag) {
                ++at;
            }
            list.insert(at * entrySize, entrySize, '\0');
            bytes_.resize(bytes_.size() + bytes_.size() % 2);
            const size_t start = bytes_.size();
            bytes_ += std::string(2, '\0') + list;
            write(start, 2, count + 1);
            write(4, 4, static_cast<uint32_t>(start));
            first_ = start;
            entry = start + 2 + at * entrySize;
        }
        write(entry, 2, orientationTag);
        // One short number.
        write(entry + 2, 2, 3);
        write(entry + 4, 4, 1);
        write(entry + 8, 4, 0);
        write(entry + 8, 2, static_cast<uint32_t>(orientation));
    }

    const std::string &bytes() const {
        return bytes_;
    }

    private:
    uint32_t read(size_t at, size_t size) const {
        uint32_t value = 0;
        for (size_t index = 0; index < size; ++index) {
            value = value << 8 | byteAt(bytes_, at + (isLittle_ ? size - 1 - index : index));
        }
        return value;
    }

    void write(size_t at, size_t size, uint32_t value) {
        for (size_t index = 0; index < size; ++index, value >>= 8) {
            bytes_[at + (isLittle_ ? index : size - 1 - index)] = static_cast<char>(value & 0xFF);
        }
    }

    size_t find() const {
        for (size_t index = 0; isGood_ && index < read(first_, 2); ++index) {
            const size_t entry = first_ + 2 + index * entrySize;
            if (read(entry, 2) == orientationTag) {
                return entry;
            }
        }
        return 0;
    }

    std::string bytes_;
    size_t first_ = 0;
    bool isLittle_ = false;
    bool isGood_ = false;
};

Tiff tiffOf(std::string_view picture, const Segment &segment) {
    const size_t head = 4 + exifName.size();
    return Tiff(
        segment.size > head ? std::string(picture.substr(segment.start + head, segment.size - head)) : ""
    );
}

struct PngReading {
    std::string_view bytes;
    size_t at = 0;
};

[[noreturn]] void failPng(png_structp png, png_const_charp) {
    png_longjmp(png, 1);
}

void ignorePng(png_structp, png_const_charp) {}

void readPng(png_structp png, png_bytep into, size_t size) {
    auto &reading = *static_cast<PngReading *>(png_get_io_ptr(png));
    if (size > reading.bytes.size() - reading.at) {
        png_error(png, "");
    }
    std::memcpy(into, reading.bytes.data() + reading.at, size);
    reading.at += size;
}

void writePng(png_structp png, png_bytep bytes, size_t size) {
    static_cast<std::string *>(png_get_io_ptr(png))->append(reinterpret_cast<const char *>(bytes), size);
}

// What a jump out of libpng would leave behind, so it is held by who calls.
struct PngTurn {
    png_structp reader = nullptr;
    png_structp writer = nullptr;
    png_infop info = nullptr;
    std::vector<uint8_t> pixels;
    std::vector<uint8_t> turned;
    std::vector<png_bytep> rows;
    std::string result;

    ~PngTurn() {
        png_destroy_write_struct(&writer, nullptr);
        png_destroy_read_struct(&reader, &info, nullptr);
    }
};

bool turnPng(PngTurn &turn, PngReading &reading, bool isLeft) {
    turn.reader = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, failPng, ignorePng);
    turn.info = turn.reader ? png_create_info_struct(turn.reader) : nullptr;
    turn.writer = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, failPng, ignorePng);
    if (!turn.info || !turn.writer || setjmp(png_jmpbuf(turn.reader)) || setjmp(png_jmpbuf(turn.writer))) {
        return false;
    }
    png_set_read_fn(turn.reader, &reading, readPng);
    png_set_user_limits(turn.reader, mostSide, mostSide);
    png_set_keep_unknown_chunks(turn.reader, PNG_HANDLE_CHUNK_IF_SAFE, nullptr, 0);
    png_read_info(turn.reader, turn.info);
    const size_t width = png_get_image_width(turn.reader, turn.info);
    const size_t height = png_get_image_height(turn.reader, turn.info);
    if (width * height > mostPixels) {
        return false;
    }
    const int depth = png_get_bit_depth(turn.reader, turn.info);
    const int kind = png_get_color_type(turn.reader, turn.info);
    // Those of less than a byte are read with one each, and written back as they were.
    png_set_packing(turn.reader);
    png_set_interlace_handling(turn.reader);
    const size_t size = std::max<size_t>(1, png_get_channels(turn.reader, turn.info) * depth / 8);
    turn.pixels.resize(width * height * size);
    turn.turned.resize(turn.pixels.size());
    for (size_t y = 0; y < height; ++y) {
        turn.rows.push_back(turn.pixels.data() + y * width * size);
    }
    png_read_image(turn.reader, turn.rows.data());
    png_read_end(turn.reader, turn.info);
    for (size_t y = 0; y < height; ++y) {
        for (size_t x = 0; x < width; ++x) {
            const size_t row = isLeft ? width - 1 - x : x;
            const size_t column = isLeft ? y : height - 1 - y;
            std::memcpy(
                turn.turned.data() + (row * height + column) * size,
                turn.pixels.data() + (y * width + x) * size,
                size
            );
        }
    }
    turn.rows.clear();
    for (size_t y = 0; y < width; ++y) {
        turn.rows.push_back(turn.turned.data() + y * height * size);
    }
    png_set_IHDR(
        turn.writer,
        turn.info,
        static_cast<png_uint_32>(height),
        static_cast<png_uint_32>(width),
        depth,
        kind,
        PNG_INTERLACE_NONE,
        PNG_COMPRESSION_TYPE_DEFAULT,
        PNG_FILTER_TYPE_DEFAULT
    );
    png_set_write_fn(turn.writer, &turn.result, writePng, nullptr);
    png_write_info(turn.writer, turn.info);
    png_set_packing(turn.writer);
    png_write_image(turn.writer, turn.rows.data());
    png_write_end(turn.writer, turn.info);
    return true;
}

} // namespace

int orientationOf(std::string_view picture) {
    const auto segment = exifOf(picture);
    return segment ? tiffOf(picture, *segment).orientation() : 1;
}

std::optional<std::string> withOrientation(const std::string &picture, int orientation) {
    const auto segment = exifOf(picture);
    if (!segment) {
        return std::nullopt;
    }
    Tiff tiff = tiffOf(picture, *segment);
    if (!tiff.isGood()) {
        tiff = Tiff("MM\0\x2A\0\0\0\x08\0\0\0\0\0\0"s);
    }
    tiff.setOrientation(orientation);
    const size_t size = 2 + exifName.size() + tiff.bytes().size();
    if (size > mostSegment) {
        return std::nullopt;
    }
    std::string part = "\xFF\xE1";
    part += static_cast<char>(size >> 8);
    part += static_cast<char>(size & 0xFF);
    part += exifName;
    part += tiff.bytes();
    return std::string(picture).replace(segment->start, segment->size, part);
}

int turnedOrientation(int orientation, bool isLeft) {
    // The place of each is the one that it comes from.
    constexpr std::array left{8, 5, 6, 7, 4, 1, 2, 3};
    int turned = orientation;
    for (int time = 0; time < (isLeft ? 1 : 3); ++time) {
        turned = left[static_cast<size_t>(turned - 1)];
    }
    return turned;
}

std::optional<std::string> turnedPng(const std::string &picture, bool isLeft) {
    // One that moves would be left with its first picture alone.
    if (picture.find("acTL") < picture.find("IDAT")) {
        return std::nullopt;
    }
    PngReading reading{picture};
    PngTurn turn;
    if (!turnPng(turn, reading, isLeft)) {
        return std::nullopt;
    }
    return std::move(turn.result);
}

} // namespace dewmorph
