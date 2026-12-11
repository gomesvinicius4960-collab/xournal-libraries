#include "TextConversion.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>

#include "model/Image.h"
#include "model/Stroke.h"
#include "model/TexImage.h"
#include "util/Matrix.h"
#include "util/raii/CairoWrappers.h"
#include "view/View.h"

namespace {
constexpr double SAMPLES_PER_POINT = 4;
constexpr int MAX_PIXELS = 8'000'000;
constexpr size_t MAX_STROKES = 100'000;

auto appendPng(void* output, const unsigned char* bytes, unsigned int length) -> cairo_status_t {
    try {
        static_cast<std::string*>(output)->append(reinterpret_cast<const char*>(bytes), length);
        return CAIRO_STATUS_SUCCESS;
    } catch (...) {
        return CAIRO_STATUS_WRITE_ERROR;
    }
}

auto pixelColor(const unsigned char* row, int column) -> Color {
    uint32_t pixel;
    std::memcpy(&pixel, row + sizeof(pixel) * column, sizeof(pixel));
    const auto alpha = pixel >> 24;
    if (alpha < 96) {
        return Color(0);
    }
    const auto channel = [&](unsigned shift) {
        return std::min(255u, (((pixel >> shift) & 255u) * 255u + alpha / 2) / alpha);
    };
    return Color(0xff000000 | (channel(16) << 16) | (channel(8) << 8) | channel(0));
}

bool sameInk(Color a, Color b) {
    return b.alpha && std::abs(int(a.red) - int(b.red)) <= 18 && std::abs(int(a.green) - int(b.green)) <= 18 &&
           std::abs(int(a.blue) - int(b.blue)) <= 18;
}
}  // namespace

auto xoj::text::convert(const Element& source, bool toImage) -> std::vector<ElementPtr> {
    if (source.getType() != ELEMENT_TEXT && source.getType() != ELEMENT_TEXIMAGE) {
        return {};
    }
    const auto bounds = source.getBoundingBox();
    const double x = std::floor(bounds.x) - 1;
    const double y = std::floor(bounds.y) - 1;
    const double w = std::ceil((bounds.x + bounds.width + 1 - x) * SAMPLES_PER_POINT);
    const double h = std::ceil((bounds.y + bounds.height + 1 - y) * SAMPLES_PER_POINT);
    if (!std::isfinite(w) || !std::isfinite(h) || w < 1 || h < 1 || w * h > MAX_PIXELS) {
        return {};
    }
    const int width = static_cast<int>(w);
    const int height = static_cast<int>(h);
    xoj::util::raii::CairoSurfaceSPtr surface(cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height),
                                               xoj::util::adopt);
    xoj::util::raii::CairoSPtr cr(cairo_create(surface.get()), xoj::util::adopt);
    cairo_scale(cr.get(), SAMPLES_PER_POINT, SAMPLES_PER_POINT);
    cairo_translate(cr.get(), -x, -y);
    // A LaTeX PDF may already be rendering on the page worker. Poppler needs
    // a separate document instance when it is rendered here.
    auto formula = source.getType() == ELEMENT_TEXIMAGE ? source.clone() : nullptr;
    xoj::view::ElementView::createFromElement(formula ? formula.get() : &source)
            ->draw(xoj::view::Context::createDefault(cr.get()));
    if (cairo_status(cr.get()) != CAIRO_STATUS_SUCCESS) {
        return {};
    }

    std::vector<ElementPtr> result;
    if (toImage) {
        std::string png;
        if (cairo_surface_write_to_png_stream(surface.get(), appendPng, &png) != CAIRO_STATUS_SUCCESS) {
            return {};
        }
        auto image = std::make_unique<Image>();
        image->setImage(std::move(png));
        const auto scale = 1.0 / SAMPLES_PER_POINT;
        image->setTransformation(xoj::util::Matrix::TRANSLATION(x, y) * xoj::util::Matrix::SCALING(scale, scale));
        image->setObjectGroup(source.getObjectGroup());
        image->setObjectLinks(source.getObjectLinks());
        result.emplace_back(std::move(image));
        return result;
    }

    // Represent each scanline as editable pen segments. Transparent gaps, including
    // counters inside letters, split the runs so the eraser operates on real ink only.
    cairo_surface_flush(surface.get());
    const auto* pixels = cairo_image_surface_get_data(surface.get());
    const int stride = cairo_image_surface_get_stride(surface.get());
    for (int i = 0; i < height; ++i) {
        const auto* row = pixels + static_cast<size_t>(i) * stride;
        for (int j = 0; j < width;) {
            const Color ink = pixelColor(row, j);
            if (!ink.alpha) {
                ++j;
                continue;
            }
            const int start = j++;
            while (j < width && sameInk(ink, pixelColor(row, j))) {
                ++j;
            }
            if (result.size() == MAX_STROKES) {
                return {};
            }
            auto stroke = std::make_unique<Stroke>();
            stroke->setColor(ink);
            stroke->setWidth(1.15 / SAMPLES_PER_POINT);
            stroke->setStrokeCapStyle(StrokeCapStyle::BUTT);
            const double baseline = y + (i + .5) / SAMPLES_PER_POINT;
            stroke->addPoint({x + start / SAMPLES_PER_POINT, baseline});
            stroke->addPoint({x + j / SAMPLES_PER_POINT, baseline});
            result.emplace_back(std::move(stroke));
        }
    }
    return result;
}
