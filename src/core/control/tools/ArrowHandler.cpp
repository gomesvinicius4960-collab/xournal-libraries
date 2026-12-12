#include "ArrowHandler.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <mutex>

#include "control/Control.h"
#include "control/ToolHandler.h"
#include "gui/inputdevices/PositionInputData.h"
#include "model/Document.h"
#include "model/Layer.h"
#include "model/Stroke.h"
#include "model/XojPage.h"

namespace {
struct Anchor {
    Point point;
    Element* target = nullptr;
    bool horizontal = false;
};

Anchor snapToObject(Layer* layer, Point point) {
    Anchor anchor{point};
    double closest = 12;
    for (auto& object: layer->getElements()) {
        const auto bounds = object->getSnappedBounds();
        if (bounds.width <= 0 || bounds.height <= 0) {
            continue;
        }
        const std::array<Point, 5> rectangle{{{bounds.x, bounds.y}, {bounds.x + bounds.width, bounds.y},
                                               {bounds.x + bounds.width, bounds.y + bounds.height},
                                               {bounds.x, bounds.y + bounds.height}, {bounds.x, bounds.y}}};
        std::span<const Point> outline(rectangle);
        if (const auto* s = dynamic_cast<const Stroke*>(object.get())) {
            const auto& points = s->getPointVector();
            if (points.size() < 4 || !points.front().equalsPos(points.back())) {
                continue;
            }
            outline = points;
        }
        const double centerX = bounds.x + bounds.width / 2;
        const double centerY = bounds.y + bounds.height / 2;
        for (size_t i = 1; i < outline.size(); ++i) {
            const auto& a = outline[i - 1];
            const auto& b = outline[i];
            const double dx = b.x - a.x;
            const double dy = b.y - a.y;
            const double length = std::hypot(dx, dy);
            if (length <= 0) {
                continue;
            }
            const double t = std::clamp(((point.x - a.x) * dx + (point.y - a.y) * dy) / (length * length),
                                        0.0, 1.0);
            const Point projected(a.x + t * dx, a.y + t * dy);
            const double distance = point.lineLengthTo(projected);
            if (distance >= closest) {
                continue;
            }
            const double direction = (projected.x - centerX) * dy - (projected.y - centerY) * dx < 0 ? -1 : 1;
            closest = distance;
            anchor = {{projected.x + direction * 3 * dy / length, projected.y - direction * 3 * dx / length},
                      object.get(), std::abs(dy) >= std::abs(dx)};
        }
    }
    return anchor;
}

std::string ensureId(Element* target) {
    if (!target) {
        return {};
    }
    auto links = target->getObjectLinks();
    if (links.id.empty()) {
        const std::unique_ptr<gchar, decltype(&g_free)> id(g_uuid_string_random(), &g_free);
        links.id = id.get();
        target->setObjectLinks(links);
    }
    return links.id;
}
}  // namespace

ArrowHandler::ArrowHandler(Control* control, const PageRef& page, bool doubleEnded):
        BaseShapeHandler(control, page), doubleEnded(doubleEnded) {}

ArrowHandler::~ArrowHandler() = default;

auto ArrowHandler::createShape(bool isAltDown, bool isShiftDown, bool isControlDown)
        -> std::pair<std::vector<Point>, Range> {
    auto style = stroke->getLineStyle();
    auto arrow = control->getToolHandler()->getLineStyle().getArrowStyle().value_or(ArrowStyle{});
    if (doubleEnded && arrow.start == ArrowStyle::None) {
        arrow.start = arrow.end == ArrowStyle::None ? ArrowStyle::Triangle : arrow.end;
    }
    if (isShiftDown || isControlDown) {
        arrow.route = isShiftDown ? ArrowStyle::Orthogonal : ArrowStyle::Curved;
    }
    style.setArrowStyle(arrow);
    style.setBackground(std::nullopt);
    stroke->setLineStyle(style);
    stroke->setFill(-1);

    const auto finish = snappingHandler.snap(currPoint, startPoint, isAltDown);
    auto* layer = page->getSelectedLayer();
    const auto start = isAltDown ? Anchor{startPoint} : snapToObject(layer, startPoint);
    const auto end = isAltDown ? Anchor{finish} : snapToObject(layer, finish);
    startTarget = start.target;
    endTarget = end.target;
    const bool horizontal = start.target ? start.horizontal :
                            std::abs(end.point.x - start.point.x) >= std::abs(end.point.y - start.point.y);
    const auto horizontalLast = end.target ? std::optional<bool>(end.horizontal) : std::nullopt;
    auto points = xoj::arrow::route(start.point, end.point, arrow.route, horizontal, {}, horizontalLast);

    Range bounds;
    for (const auto& point: points) {
        bounds.addPoint(point.x, point.y);
    }
    return {std::move(points), bounds};
}

void ArrowHandler::onButtonReleaseEvent(const PositionInputData& pos, double zoom) {
    if (shape.size() >= 2 && !shape.front().equalsPos(shape.back())) {
        const std::lock_guard lock(*control->getDocument());
        auto links = stroke->getObjectLinks();
        links.start = ensureId(startTarget);
        links.end = ensureId(endTarget);
        stroke->setObjectLinks(std::move(links));
    }
    BaseShapeHandler::onButtonReleaseEvent(pos, zoom);
}
