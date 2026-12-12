#include "BucketFill.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <vector>

#include "control/Control.h"
#include "control/ToolHandler.h"
#include "model/Document.h"
#include "model/Layer.h"
#include "model/Stroke.h"
#include "model/XojPage.h"
#include "undo/InsertUndoAction.h"
#include "undo/UndoRedoHandler.h"
#include "util/raii/CairoWrappers.h"
#include "view/StrokeViewHelper.h"

namespace {
constexpr int MAX_SIDE = 2048;
constexpr std::array<int, 4> DX{1, 0, -1, 0};
constexpr std::array<int, 4> DY{0, 1, 0, -1};
constexpr uint8_t OPEN = 0;
constexpr uint8_t INK = 1;
constexpr uint8_t FILLED = 2;

struct FloodGrid {
    int width;
    int height;
    double scale;
    std::vector<uint8_t> cells;

    int index(int x, int y) const { return y * width + x; }

    std::vector<int> enclosedComponent(int x, int y);
    std::vector<Point> traceOutline(const std::vector<int>& filled) const;
};

auto FloodGrid::enclosedComponent(int x, int y) -> std::vector<int> {
    const int origin = index(x, y);
    if (cells[origin] != OPEN) {
        return {};
    }

    std::vector<int> component{origin};
    cells[origin] = FILLED;
    for (size_t i = 0; i < component.size(); ++i) {
        const int cx = component[i] % width;
        const int cy = component[i] / width;
        if (cx == 0 || cy == 0 || cx == width - 1 || cy == height - 1) {
            // This component reaches the page edge. The strokes don't enclose it.
            return {};
        }
        for (size_t d = 0; d < DX.size(); ++d) {
            const int neighbor = index(cx + DX[d], cy + DY[d]);
            if (cells[neighbor] == OPEN) {
                cells[neighbor] = FILLED;
                component.push_back(neighbor);
            }
        }
    }
    return component;
}

auto FloodGrid::traceOutline(const std::vector<int>& filled) const -> std::vector<Point> {
    const int pitch = width + 1;
    const std::array<int, 4> cellStep{1, width, -1, -width};
    const std::array<int, 4> vertexStep{1, pitch, -1, -pitch};
    std::vector<uint8_t> edges(static_cast<size_t>(pitch) * (height + 1));
    std::vector<int> starts;

    for (const int cell: filled) {
        const int corner = (cell / width) * pitch + cell % width;
        const std::array<int, 4> corners{corner, corner + 1, corner + pitch + 1, corner + pitch};
        for (size_t d = 0; d < corners.size(); ++d) {
            if (cells[cell + cellStep[(d + 3) % 4]] != FILLED) {
                if (edges[corners[d]] == 0) {
                    starts.push_back(corners[d]);
                }
                edges[corners[d]] |= static_cast<uint8_t>(1 << d);
            }
        }
    }

    auto addPoint = [&](std::vector<Point>& path, int vertex) {
        const Point point((vertex % pitch) / scale, (vertex / pitch) / scale);
        if (path.empty() || !path.back().equalsPos(point)) {
            path.push_back(point);
        }
    };

    std::vector<Point> path;
    for (const int start: starts) {
        while (edges[start] != 0) {
            int vertex = start;
            // Follow the filled area on the right. Prefer right turns when the boundary touches itself at a corner.
            int direction = 0;
            while ((edges[start] & (1 << direction)) == 0) {
                ++direction;
            }
            addPoint(path, start);
            do {
                edges[vertex] &= static_cast<uint8_t>(~(1 << direction));
                vertex += vertexStep[direction];
                if (vertex == start) {
                    break;
                }
                const std::array<int, 4> turns{(direction + 1) % 4, direction, (direction + 3) % 4,
                                                (direction + 2) % 4};
                const auto next = std::find_if(turns.begin(), turns.end(),
                                               [&](int turn) { return (edges[vertex] & (1 << turn)) != 0; });
                if (next == turns.end()) {
                    return {};
                }
                if (*next != direction) {
                    addPoint(path, vertex);
                }
                direction = *next;
            } while (true);
            addPoint(path, start);
            // Connect contours with a retraced segment. With a zero-width stroke, the connector is invisible
            // and doesn't change the winding number of the fill. Inner contours therefore leave holes.
            if (!path.back().equalsPos(path.front())) {
                path.push_back(path.front());
            }
        }
    }
    return path;
}
}  // namespace

void xoj::tool::fillBoundedRegion(Control* control, const PageRef& page, xoj::util::Point<double> origin) {
    const double pageWidth = page->getWidth();
    const double pageHeight = page->getHeight();
    if (!(origin.x >= 0 && origin.x < pageWidth && origin.y >= 0 && origin.y < pageHeight) ||
        !std::isfinite(pageWidth) || !std::isfinite(pageHeight)) {
        return;
    }

    const double scale = std::min(2.0, MAX_SIDE / std::max(pageWidth, pageHeight));
    const int width = static_cast<int>(std::ceil(pageWidth * scale));
    const int height = static_cast<int>(std::ceil(pageHeight * scale));

    xoj::util::CairoSurfaceSPtr mask(cairo_image_surface_create(CAIRO_FORMAT_A8, width, height), xoj::util::adopt);
    if (cairo_surface_status(mask.get()) != CAIRO_STATUS_SUCCESS) {
        return;
    }
    xoj::util::CairoSPtr cr(cairo_create(mask.get()), xoj::util::adopt);
    cairo_scale(cr.get(), scale, scale);
    cairo_set_line_cap(cr.get(), CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr.get(), CAIRO_LINE_JOIN_ROUND);
    cairo_set_source_rgba(cr.get(), 1, 1, 1, 1);

    auto* document = control->getDocument();
    auto* layer = page->getSelectedLayer();
    auto style = control->getToolHandler()->getTool(TOOL_BUCKET_FILL).getLineStyle();
    const auto paint = style.getBucketStyle().value_or(BucketStyle{});
    style.setBucketStyle(paint);
    {
        std::shared_lock lock(*document);
        for (const auto* visibleLayer: page->getLayersView()) {
            if (!visibleLayer->isVisible() || (paint.activeLayerOnly && visibleLayer != layer)) {
                continue;
            }
            for (const auto* element: visibleLayer->getElementsView()) {
                const auto* stroke = dynamic_cast<const Stroke*>(element);
                if (!stroke || stroke->getWidth() <= 0 || stroke->getToolType() == StrokeTool::ERASER) {
                    continue;
                }
                // Treat dashed and pressure-sensitive ink as continuous boundaries, with at least one cell of ink.
                cairo_set_line_width(cr.get(), std::max(1.0 / scale, stroke->getWidth()));
                xoj::view::StrokeViewHelper::pathToCairo(cr.get(), stroke->getPointVector());
                cairo_stroke(cr.get());
            }
        }
    }

    cairo_surface_flush(mask.get());
    const auto* pixels = cairo_image_surface_get_data(mask.get());
    const int stride = cairo_image_surface_get_stride(mask.get());
    FloodGrid grid{width, height, scale, std::vector<uint8_t>(static_cast<size_t>(width) * height)};
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            grid.cells[grid.index(x, y)] = pixels[y * stride + x] > 0 ? INK : OPEN;
        }
    }

    const auto component = grid.enclosedComponent(std::min(width - 1, static_cast<int>(origin.x * scale)),
                                                   std::min(height - 1, static_cast<int>(origin.y * scale)));
    if (component.empty()) {
        return;
    }
    auto outline = grid.traceOutline(component);
    if (outline.empty()) {
        return;
    }

    auto stroke = std::make_unique<Stroke>();
    stroke->setWidth(0);
    stroke->setFill(255);
    stroke->setLineStyle(style);
    stroke->setColor(control->getToolHandler()->getColor());
    stroke->setPointVector(std::move(outline));
    const auto* inserted = stroke.get();
    {
        std::unique_lock lock(*document);
        layer->addElement(std::move(stroke));
    }

    control->getUndoRedoHandler()->addUndoAction(std::make_unique<InsertUndoAction>(page, layer, inserted));
    page->fireElementChanged(inserted);
    control->selectCompletedDrawing(page, inserted);
}
