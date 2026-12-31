//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Viewer/Document.h"
#include "Files/Folder.h"
#include "Files/FilesParts.h"
#include "Files/GioFile.h"
#include "Images/Pixels.h"
#include "Language/Language.h"
#include "Scene/ImageContent.h"
#include <algorithm>
#include <cairo.h>
#include <cmath>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <glycin.h>
#include <numbers>
#include <poppler.h>

namespace dewmorph {
namespace {
using lightmorph::Point;
using lightmorph::Rect;
using lightmorph::Size;
using morphglass::Image;

template <typename Object> using Owned = std::unique_ptr<Object, Release>;

// shortcut: a page is drawn whole, so it is only sharp up to this side; draw the part that is seen when
// people look at plans.
constexpr double mostSide = 5000;

// A drawing has no pixels of its own: these are enough to make it larger.
constexpr uint32_t drawingSide = 2400;

// MARK: PDF

class PagesDocument final : public Document {
    public:
    PagesDocument(PopplerDocument *document, const std::string &file) : document_(document) {
        const int count = poppler_document_get_n_pages(document);
        for (int index = 0; index < count; ++index) {
            const Owned<PopplerPage> page(poppler_document_get_page(document, index));
            Size size{612, 792};
            if (page) {
                poppler_page_get_size(page.get(), &size.width, &size.height);
            }
            pages_.push_back({std::max(1.0, size.width), std::max(1.0, size.height)});
        }
        const auto add = [this](const char *title, const std::string &value) {
            if (!value.empty()) {
                facts_.emplace_back(title, value);
            }
        };
        add(tr("Title"), taken(poppler_document_get_title(document)));
        add(tr("Author"), taken(poppler_document_get_author(document)));
        add(tr("Pages"), std::to_string(count));
        if (count > 0) {
            // In millimeters, of which there are 25.4 in 72 points.
            const auto millimeters = [](double points) {
                return std::to_string(std::lround(points * 25.4 / 72));
            };
            add(tr("Page Size"),
                millimeters(pages_[0].width) + " × " + millimeters(pages_[0].height) + " mm");
        }
        add(tr("Version"), taken(poppler_document_get_pdf_version_string(document)));
        add(tr("Made With"), taken(poppler_document_get_creator(document)));
        if (const time_t created = poppler_document_get_creation_date(document); created > 0) {
            add(tr("Created"), dateText(created, std::time(nullptr)));
        }
        add(tr("Size"), fileSizeText(std::filesystem::file_size(file)));
    }

    std::shared_ptr<const Image> draw(size_t index, double scale, int turns) override {
        const auto page = pageAt(index);
        if (!page) {
            return nullptr;
        }
        const Size size = pages_[index];
        const Size shown = turned(size, turns);
        scale = std::min(scale, mostSide / std::max(shown.width, shown.height));
        const auto width = static_cast<size_t>(std::max(1.0, std::round(shown.width * scale)));
        const auto height = static_cast<size_t>(std::max(1.0, std::round(shown.height * scale)));
        std::vector<uint32_t> pixels(width * height, 0xffffffff);
        cairo_surface_t *surface = cairo_image_surface_create_for_data(
            reinterpret_cast<unsigned char *>(pixels.data()),
            CAIRO_FORMAT_ARGB32,
            static_cast<int>(width),
            static_cast<int>(height),
            static_cast<int>(width * 4)
        );
        cairo_t *context = cairo_create(surface);
        cairo_scale(
            context, static_cast<double>(width) / shown.width, static_cast<double>(height) / shown.height
        );
        const Point corner = turned(Point{}, size, turns);
        cairo_translate(context, corner.x, corner.y);
        cairo_rotate(context, turns * std::numbers::pi / 2);
        poppler_page_render(page.get(), context);
        cairo_destroy(context);
        cairo_surface_destroy(surface);
        return Image::fromSource(std::make_shared<Pixels>(width, height, std::move(pixels), true));
    }

    SelectedText select(Spot from, Spot to, Unit unit) override {
        if (to.page < from.page || (to.page == from.page && to.point.y < from.point.y)) {
            std::swap(from, to);
        }
        SelectedText all;
        for (size_t index = from.page; index <= to.page && index < pages_.size(); ++index) {
            const auto page = pageAt(index);
            if (!page) {
                continue;
            }
            const Size size = pages_[index];
            const bool isWhole = unit == Unit::Everything;
            const Point start = !isWhole && index == from.page ? from.point : Point{};
            const Point end = !isWhole && index == to.page ? to.point : Point{size.width, size.height};
            PopplerRectangle area{.x1 = start.x, .y1 = start.y, .x2 = end.x, .y2 = end.y};
            const auto style = unit == Unit::Word ? POPPLER_SELECTION_WORD : POPPLER_SELECTION_GLYPH;
            const std::string text = taken(poppler_page_get_selected_text(page.get(), style, &area));
            if (text.empty()) {
                continue;
            }
            all.text += (all.text.empty() ? "" : "\n") + text;
            Mark mark{.page = index};
            // Its regions are of whole numbers.
            constexpr double precision = 4;
            cairo_region_t *region = poppler_page_get_selected_region(page.get(), precision, style, &area);
            for (int one = 0; one < cairo_region_num_rectangles(region); ++one) {
                cairo_rectangle_int_t place;
                cairo_region_get_rectangle(region, one, &place);
                mark.places.push_back(
                    {place.x / precision,
                     place.y / precision,
                     place.width / precision,
                     place.height / precision}
                );
            }
            cairo_region_destroy(region);
            all.marks.push_back(std::move(mark));
        }
        return all;
    }

    std::vector<Rect> find(size_t index, const std::string &text) override {
        std::vector<Rect> places;
        const auto page = pageAt(index);
        GList *found = page ? poppler_page_find_text_with_options(
                                  page.get(), text.c_str(), POPPLER_FIND_IGNORE_DIACRITICS
                              )
                            : nullptr;
        for (const GList *each = found; each; each = each->next) {
            places.push_back(upright(*static_cast<PopplerRectangle *>(each->data), index));
        }
        g_list_free_full(found, [](void *place) {
            poppler_rectangle_free(static_cast<PopplerRectangle *>(place));
        });
        return places;
    }

    std::optional<DocumentLink> linkAt(Spot spot) override {
        const auto page = pageAt(spot.page);
        GList *links = page ? poppler_page_get_link_mapping(page.get()) : nullptr;
        std::optional<DocumentLink> result;
        for (const GList *each = links; each && !result; each = each->next) {
            const auto *link = static_cast<const PopplerLinkMapping *>(each->data);
            const Rect area = upright(link->area, spot.page);
            const Point inside{spot.point.x - area.origin.x, spot.point.y - area.origin.y};
            if (inside.x < 0 || inside.y < 0 || inside.x >= area.size.width || inside.y >= area.size.height) {
                continue;
            }
            if (link->action->type == POPPLER_ACTION_URI && link->action->uri.uri) {
                result = DocumentLink{.address = link->action->uri.uri};
            } else if (link->action->type == POPPLER_ACTION_GOTO_DEST) {
                if (const auto place = spotOf(link->action->goto_dest.dest)) {
                    result = DocumentLink{.spot = place};
                }
            }
        }
        poppler_page_free_link_mapping(links);
        return result;
    }

    private:
    Owned<PopplerPage> pageAt(size_t index) const {
        return Owned<PopplerPage>(
            index < pages_.size() ? poppler_document_get_page(document_.get(), static_cast<int>(index))
                                  : nullptr
        );
    }

    // Some of its places are from the corner below.
    Rect upright(const PopplerRectangle &place, size_t page) const {
        return {
            std::min(place.x1, place.x2),
            pages_[page].height - std::max(place.y1, place.y2),
            std::abs(place.x2 - place.x1),
            std::abs(place.y2 - place.y1)
        };
    }

    std::optional<Spot> spotOf(const PopplerDest *dest) const {
        g_autoptr(PopplerDest) named = dest && dest->type == POPPLER_DEST_NAMED
                                           ? poppler_document_find_dest(document_.get(), dest->named_dest)
                                           : nullptr;
        const PopplerDest *place = dest && dest->type == POPPLER_DEST_NAMED ? named : dest;
        if (!place || place->page_num < 1 || static_cast<size_t>(place->page_num) > pages_.size()) {
            return std::nullopt;
        }
        const auto page = static_cast<size_t>(place->page_num - 1);
        const double top = place->change_top ? pages_[page].height - place->top : 0;
        return Spot{page, {0, std::clamp(top, 0.0, pages_[page].height)}};
    }

    const Owned<PopplerDocument> document_;
};

// MARK: Pictures

// What the reader of pictures gives, without another copy: a photograph takes much memory.
class Photograph final : public lightmorph::ImageSource {
    public:
    Photograph(GBytes *bytes, size_t width, size_t height, size_t stride)
        : bytes_(g_bytes_ref(bytes)), width_(width), height_(height), stride_(stride) {}

    ~Photograph() override {
        g_bytes_unref(bytes_);
    }

    Size pixelSize() const override {
        return {static_cast<double>(width_), static_cast<double>(height_)};
    }

    bool rasterize(size_t width, size_t height, Size, std::vector<uint8_t> &output) const override {
        if (width != width_ || height != height_) {
            return false;
        }
        return rasterizeRegion({0, 0, static_cast<double>(width), static_cast<double>(height)}, output);
    }

    bool rasterizeRegion(Rect region, std::vector<uint8_t> &output) const override {
        const auto x = static_cast<size_t>(region.origin.x);
        const auto y = static_cast<size_t>(region.origin.y);
        const auto width = static_cast<size_t>(region.size.width);
        const auto height = static_cast<size_t>(region.size.height);
        if (x + width > width_ || y + height > height_) {
            return false;
        }
        output.resize(width * height * 4);
        for (size_t row = 0; row < height; ++row) {
            std::memcpy(output.data() + row * width * 4, at(x, y + row), width * 4);
        }
        return true;
    }

    bool drawsHalved() const override {
        return true;
    }

    const uint8_t *at(size_t x, size_t y) const {
        return static_cast<const uint8_t *>(g_bytes_get_data(bytes_, nullptr)) + y * stride_ + x * 4;
    }

    // Turned to the right.
    std::shared_ptr<const Photograph> turned(int turns) const {
        const bool isAcross = turns % 2;
        const size_t width = isAcross ? height_ : width_;
        const size_t height = isAcross ? width_ : height_;
        auto *pixels = static_cast<uint32_t *>(g_malloc(width * height * 4));
        for (size_t y = 0; y < height; ++y) {
            for (size_t x = 0; x < width; ++x) {
                const uint8_t *from = turns == 1   ? at(y, height_ - 1 - x)
                                      : turns == 2 ? at(width_ - 1 - x, height_ - 1 - y)
                                                   : at(width_ - 1 - y, x);
                std::memcpy(pixels + y * width + x, from, 4);
            }
        }
        GBytes *bytes = g_bytes_new_take(pixels, width * height * 4);
        auto result = std::make_shared<Photograph>(bytes, width, height, width * 4);
        g_bytes_unref(bytes);
        return result;
    }

    private:
    GBytes *const bytes_;
    const size_t width_;
    const size_t height_;
    const size_t stride_;
};

class PictureDocument final : public Document {
    public:
    // Null when it cannot be read, and then why.
    static std::shared_ptr<PictureDocument> open(const std::string &file, std::string &problem) {
        g_autoptr(GFile) place = g_file_new_for_path(file.c_str());
        g_autoptr(GError) error = nullptr;
        const Owned<GlyLoader> loader(gly_loader_new(place));
        gly_loader_set_accepted_memory_formats(loader.get(), GLY_MEMORY_SELECTION_B8G8R8A8_PREMULTIPLIED);
        std::shared_ptr<PictureDocument> picture(new PictureDocument);
        picture->image_.reset(gly_loader_load(loader.get(), &error));
        if (!picture->image_) {
            problem = error->message;
            return nullptr;
        }
        const std::string type = gly_image_get_mime_type(picture->image_.get());
        const Size size{
            static_cast<double>(gly_image_get_width(picture->image_.get())),
            static_cast<double>(gly_image_get_height(picture->image_.get()))
        };
        if (type.starts_with("image/svg")) {
            Owned<GlyFrameRequest> request(gly_frame_request_new());
            const double scale = std::max(1.0, drawingSide / std::max({1.0, size.width, size.height}));
            gly_frame_request_set_scale(
                request.get(),
                static_cast<uint32_t>(std::lround(size.width * scale)),
                static_cast<uint32_t>(std::lround(size.height * scale))
            );
            picture->take(gly_image_get_specific_frame(picture->image_.get(), request.get(), &error));
        } else {
            picture->take(gly_image_next_frame(picture->image_.get(), &error));
        }
        if (!picture->frame_) {
            problem = error ? error->message : tr("There is nothing in it.");
            return nullptr;
        }
        // An upright photograph is so in its frame, and not always in what is told of it.
        const Size shown = picture->frame_->pixelSize();
        const bool isDrawing = type.starts_with("image/svg") && size.width > 0 && size.height > 0;
        picture->pages_ = {isDrawing ? size : shown};
        picture->isPicture_ = true;
        const auto number = [](double side) { return std::to_string(std::lround(side)); };
        g_autofree char *description = g_content_type_get_description(type.c_str());
        picture->facts_ = {
            {tr("Kind"), description},
            {tr("Dimensions"), number(picture->pages_[0].width) + " × " + number(picture->pages_[0].height)},
            {tr("Size"), fileSizeText(std::filesystem::file_size(file))}
        };
        return picture;
    }

    std::shared_ptr<const Image> draw(size_t, double, int turns) override {
        return Image::fromSource(turns ? frame_->turned(turns) : frame_);
    }

    double delay() const override {
        return delay_;
    }

    void advance() override {
        g_autoptr(GError) error = nullptr;
        take(gly_image_next_frame(image_.get(), &error));
    }

    private:
    PictureDocument() = default;

    void take(GlyFrame *next) {
        const Owned<GlyFrame> frame(next);
        GBytes *bytes = frame ? gly_frame_get_buf_bytes(frame.get()) : nullptr;
        if (!bytes || g_bytes_get_size(bytes) < static_cast<size_t>(gly_frame_get_stride(frame.get())) *
                                                    gly_frame_get_height(frame.get())) {
            // The last one stays.
            delay_ = 0;
            return;
        }
        // In millionths.
        delay_ = static_cast<double>(gly_frame_get_delay(frame.get())) / G_USEC_PER_SEC;
        frame_ = std::make_shared<Photograph>(
            bytes,
            gly_frame_get_width(frame.get()),
            gly_frame_get_height(frame.get()),
            gly_frame_get_stride(frame.get())
        );
    }

    Owned<GlyImage> image_;
    std::shared_ptr<const Photograph> frame_;
    double delay_ = 0;
};

std::string typeOf(const std::string &file) {
    g_autofree char *type = g_content_type_guess(file.c_str(), nullptr, 0, nullptr);
    return type;
}

} // namespace

Point turned(Point point, Size page, int turns) {
    for (int turn = 0; turn < turns; ++turn) {
        point = {page.height - point.y, point.x};
        page = {page.height, page.width};
    }
    return point;
}

Rect turned(Rect rect, Size page, int turns) {
    const Point one = turned(rect.origin, page, turns);
    const Point other =
        turned(Point{rect.origin.x + rect.size.width, rect.origin.y + rect.size.height}, page, turns);
    return {
        std::min(one.x, other.x),
        std::min(one.y, other.y),
        std::abs(one.x - other.x),
        std::abs(one.y - other.y)
    };
}

Size turned(Size page, int turns) {
    return turns % 2 ? Size{page.height, page.width} : page;
}

OpenedDocument openDocument(const std::string &file, const std::string &password) {
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error)) {
        return {.problem = error ? error.message() : tr("It is not a file.")};
    }
    if (!typeOf(file).starts_with("application/pdf")) {
        OpenedDocument opened;
        opened.document = PictureDocument::open(file, opened.problem);
        return opened;
    }
    g_autoptr(GFile) place = g_file_new_for_path(file.c_str());
    g_autoptr(GError) problem = nullptr;
    PopplerDocument *document = poppler_document_new_from_gfile(
        place, password.empty() ? nullptr : password.c_str(), nullptr, &problem
    );
    if (!document) {
        return {
            .problem = problem->message,
            .needsPassword = g_error_matches(problem, POPPLER_ERROR, POPPLER_ERROR_ENCRYPTED) != 0
        };
    }
    return {.document = std::make_shared<PagesDocument>(document, file)};
}

bool isPictureFile(const std::string &file) {
    return typeOf(file).starts_with("image/");
}

std::vector<std::string> picturesBeside(const std::string &file) {
    std::vector<std::pair<std::string, std::string>> all;
    std::error_code error;
    const std::filesystem::path own(file);
    for (const auto &each :
         std::filesystem::directory_iterator(own.parent_path().empty() ? "." : own.parent_path(), error)) {
        const std::string name = each.path().filename();
        const bool isOwn = name == own.filename();
        if (isOwn || (name[0] != '.' && isPictureFile(name) && each.is_regular_file(error))) {
            g_autofree char *order = g_utf8_collate_key_for_filename(foldedText(name).c_str(), -1);
            all.emplace_back(order, isOwn ? file : each.path().string());
        }
    }
    std::ranges::sort(all);
    std::vector<std::string> files;
    for (auto &[order, path] : all) {
        files.push_back(std::move(path));
    }
    return files.empty() ? std::vector{file} : files;
}

} // namespace dewmorph
