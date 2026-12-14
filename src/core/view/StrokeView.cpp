#include "StrokeView.h"

#include <algorithm>  // for max
#include <cmath>      // for ceil
#include <numbers>

#include <glib.h>  // for g_warning

#include "model/Stroke.h"    // for Stroke, StrokeTool::HIGHLIGHTER
#include "util/Assert.h"     // for xoj_assert
#include "util/Color.h"      // for cairo_set_source_rgbi
#include "util/Rectangle.h"  // for Rectangle
#include "view/Mask.h"       // for Mask
#include "view/View.h"       // for Context, OPACITY_NO_AUDIO, view

#include "ErasableStrokeView.h"  // for ErasableStrokeView
#include "StrokeViewHelper.h"
#include "SketchStroke.h"
#include "filesystem.h"  // for path

class ErasableStroke;

using xoj::util::Rectangle;
using namespace xoj::view;

StrokeView::StrokeView(const Stroke* s): s(s) {}

static void drawArrowTip(cairo_t* cr, ArrowStyle::Tip kind, const Point& tip,
                         const Point& neighbor, double width, double length) {
    if (kind == ArrowStyle::None || length <= 0 || tip.equalsPos(neighbor)) {
        return;
    }
    xoj::util::CairoSaveGuard guard(cr);
    cairo_translate(cr, tip.x, tip.y);
    cairo_rotate(cr, std::atan2(tip.y - neighbor.y, tip.x - neighbor.x));
    cairo_set_dash(cr, nullptr, 0, 0);
    cairo_set_line_width(cr, width);
    const double half = length * .44;
    cairo_new_path(cr);
    switch (kind) {
        case ArrowStyle::None:
            return;
        case ArrowStyle::Bar:
            cairo_move_to(cr, 0, -half);
            cairo_line_to(cr, 0, half);
            break;
        case ArrowStyle::Dot:
        case ArrowStyle::Circle:
            cairo_arc(cr, -half, 0, half, 0, 2 * std::numbers::pi);
            break;
        case ArrowStyle::Open:
            cairo_move_to(cr, -length, -half);
            cairo_line_to(cr, 0, 0);
            cairo_line_to(cr, -length, half);
            break;
        case ArrowStyle::Triangle:
        case ArrowStyle::TriangleOutline:
        case ArrowStyle::Diamond:
        case ArrowStyle::DiamondOutline:
            cairo_move_to(cr, 0, 0);
            if (kind == ArrowStyle::Diamond || kind == ArrowStyle::DiamondOutline) {
                cairo_line_to(cr, -length / 2, -half);
                cairo_line_to(cr, -length, 0);
                cairo_line_to(cr, -length / 2, half);
            } else {
                cairo_line_to(cr, -length, -half);
                cairo_line_to(cr, -length, half);
            }
            cairo_close_path(cr);
            break;
    }
    if (kind == ArrowStyle::Triangle || kind == ArrowStyle::Dot || kind == ArrowStyle::Diamond) {
        cairo_fill(cr);
    } else {
        cairo_stroke(cr);
    }
}

static std::vector<Point> roundedPolygon(const std::vector<Point>& points) {
    if (points.size() < 4 || points.size() > 12 || !points.front().equalsPos(points.back()) ||
        points.front().z != Point::NO_PRESSURE) {
        return {};
    }
    const size_t count = points.size() - 1;
    std::vector<Point> path;
    for (size_t i = 0; i < count; ++i) {
        const auto& corner = points[i];
        const auto& before = points[(i + count - 1) % count];
        const auto& after = points[(i + 1) % count];
        const double length = std::min(corner.lineLengthTo(before), corner.lineLengthTo(after));
        if (length <= 0) {
            return {};
        }
        const double inset = std::min(32.0, length / 4);
        const Point enter = corner.lineTo(before, inset);
        const Point leave = corner.lineTo(after, inset);
        for (int j = 0; j <= 8; ++j) {
            const double t = j / 8.0;
            const double rest = 1 - t;
            path.emplace_back(rest * rest * enter.x + 2 * rest * t * corner.x + t * t * leave.x,
                              rest * rest * enter.y + 2 * rest * t * corner.y + t * t * leave.y);
        }
    }
    path.push_back(path.front());
    return path;
}

// Derive the texture from the stroke geometry, leaving its editable points intact.
static std::vector<Point> roughenedPath(const std::vector<Point>& points, double amplitude, double spacing) {
    std::vector<Point> result;
    result.reserve(points.size());
    result.push_back(points.front());
    double phase = 0;
    constexpr size_t maximumGeneratedPoints = 200000;
    size_t generatedPoints = 0;
    for (size_t i = 1; i < points.size(); ++i) {
        const auto& start = points[i - 1];
        const auto& end = points[i];
        const double dx = end.x - start.x;
        const double dy = end.y - start.y;
        const double length = std::hypot(dx, dy);
        if (length > 2) {
            const int steps = static_cast<int>(std::clamp(std::ceil(length / (spacing / 6)), 2.0, 256.0));
            for (int j = 1; j < steps && generatedPoints < maximumGeneratedPoints; ++j, ++generatedPoints) {
                const double t = static_cast<double>(j) / steps;
                const double position = (phase + t * length) * 2 * std::numbers::pi / spacing;
                const double wave = .65 * std::sin(position) + .35 * std::sin(position * 1.83);
                const double shift = std::min(amplitude, length / 4) * wave * std::sin(t * std::numbers::pi);
                result.emplace_back(start.x + dx * t - dy / length * shift,
                                    start.y + dy * t + dx / length * shift, start.z);
            }
        }
        phase += length;
        result.push_back(end);
    }
    return result;
}

// Bucket contours are stored as a winding path with retraced connectors between rings.
static void appendBucketContours(cairo_t* cr, const std::vector<Point>& points) {
    size_t start = 0;
    while (start < points.size()) {
        const auto& first = points[start];
        cairo_move_to(cr, first.x, first.y);
        size_t end = start + 1;
        while (end < points.size() && !points[end].equalsPos(first)) {
            cairo_line_to(cr, points[end].x, points[end].y);
            ++end;
        }
        if (end == points.size()) {
            break;
        }
        cairo_close_path(cr);
        start = end + (start == 0 ? 1 : 2);
    }
}

static void drawHatch(cairo_t* cr, const BucketStyle& paint, const LineStyle& style, double angle) {
    xoj::util::CairoSaveGuard guard(cr);
    cairo_rotate(cr, angle * std::numbers::pi / 180);
    double left, top, right, bottom;
    cairo_clip_extents(cr, &left, &top, &right, &bottom);
    const double spacing = std::max(paint.spacing, (bottom - top) / 8192);
    if (!std::isfinite(spacing) || !(bottom > top && right > left)) {
        return;
    }
    const double start = std::floor(top / spacing) * spacing;
    const double x = std::floor(left / spacing) * spacing - spacing;
    cairo_set_line_width(cr, paint.weight);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    if (paint.pattern == BucketStyle::Dots) {
        const double dots[] = {0, spacing};
        cairo_set_dash(cr, dots, 2, 0);
    } else {
        const auto& dash = style.getDashes();
        cairo_set_dash(cr, dash.data(), static_cast<int>(dash.size()), 0);
    }
    for (int i = 0; i < 8194; ++i) {
        const double y = start + i * spacing;
        if (y > bottom + paint.weight / 2) {
            break;
        }
        cairo_move_to(cr, x, y);
        cairo_line_to(cr, right + paint.weight, y);
    }
    cairo_stroke(cr);
}

static void drawBucket(const Stroke& stroke, const Context& ctx, const BucketStyle& paint) {
    auto* cr = ctx.cr;
    xoj::util::CairoSaveGuard guard(cr);
    const auto& style = stroke.getLineStyle();
    const auto& points = stroke.getPointVector();
    const double visibility = style.getOpacity() * (ctx.fadeOutNonAudio ? OPACITY_NO_AUDIO : 1);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_WINDING);
    const auto color = style.getBackground().value_or(stroke.getColor());
    const double fillAlpha = visibility * (style.getBackground() ? color.alpha : std::max(0, stroke.getFill())) / 255;
    if (fillAlpha > 0) {
        Util::cairo_set_source_rgbi(cr, ctx.noColor ? Colors::white : color, fillAlpha);
        appendBucketContours(cr, points);
        if (paint.pattern == BucketStyle::Solid) {
            cairo_fill(cr);
        } else {
            xoj::util::CairoSaveGuard clipGuard(cr);
            cairo_clip(cr);
            cairo_translate(cr, points.front().x, points.front().y);
            drawHatch(cr, paint, style, paint.angle);
            if (paint.pattern == BucketStyle::Cross) {
                drawHatch(cr, paint, style, paint.angle + 90);
            }
        }
    }
    if (paint.borderWidth > 0 && paint.borderColor.alpha > 0) {
        Util::cairo_set_source_rgbi(cr, ctx.noColor ? Colors::white : paint.borderColor,
                                   visibility * paint.borderColor.alpha / 255);
        cairo_set_line_width(cr, paint.borderWidth);
        cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        const auto& dash = style.getDashes();
        cairo_set_dash(cr, dash.data(), static_cast<int>(dash.size()), 0);
        appendBucketContours(cr, points);
        cairo_stroke(cr);
    }
}

void StrokeView::draw(const Context& ctx) const {

    if (s->getPointCount() < 2) {
        // Should not happen
        g_warning("View::StrokeView::draw empty stroke...");
        return;
    }

    const auto& style = s->getLineStyle();
    if (const auto& bucket = style.getBucketStyle()) {
        drawBucket(*s, ctx, *bucket);
        return;
    }
    auto decorated = style.hasRoundedEdges() ? roundedPolygon(s->getPointVector()) : std::vector<Point>{};
    if (style.getRoughness() > 0 && s->getWidth() > 0 && s->hasPressure()) {
        const auto& original = decorated.empty() ? s->getPointVector() : decorated;
        decorated = roughenedPath(original, style.getRoughness(), style.getRoughnessSpacing());
    }
    const auto& points = decorated.empty() ? s->getPointVector() : decorated;
    const auto background = style.getBackground();
    const double opacity = style.getOpacity();
    const bool highlighter = s->getToolType() == StrokeTool::HIGHLIGHTER;
    const bool filledHighlighter = highlighter && s->getFill() != -1;
    const bool drawTranslucent = ctx.fadeOutNonAudio && s->getAudioFilename().empty();
    const bool useMask = (!ctx.noColor && filledHighlighter) || drawTranslucent;

    if (ctx.showCurrentEdition && filledHighlighter && s->getErasable() != nullptr) {
        // Currently being erased filled highlighter strokes need a special treatment
        ErasableStrokeView erasableStrokeView(*s->getErasable());
        erasableStrokeView.paintFilledHighlighter(ctx.cr, ctx.highlighterOperator);
        return;
    }

    // The mask will be colorblind
    const bool noColor = ctx.noColor || useMask;

    xoj::util::CairoSaveGuard saveGuard(ctx.cr);

    Mask mask;

    // If not using a mask, draw directly onto the given cairo context
    cairo_t* cr = ctx.cr;

    if (useMask) {
        /**
         * To avoid visual glitches when different translucent cairo_stroke are painted,
         * they are painted without colors to a mask which will in turn be blitted (see below)
         */

        /**
         * Infer the zoom level from context.
         */
        cairo_matrix_t matrix;
        cairo_get_matrix(ctx.cr, &matrix);
        // We assume the matrix is diagonal (i.e. only scaling, no rotation)
        xoj_assert(matrix.xy == 0 && matrix.yx == 0);

        const double zoom = std::max(matrix.xx, matrix.yy);

        /**
         * Create a mask tailored to the stroke's bounding box
         */
        mask = Mask(cairo_get_target(ctx.cr), Range(s->getBoundingBox()), zoom);
        cr = mask.get();
    }

    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP[s->getStrokeCapStyle()]);

    const int fill = background ? background->alpha : s->getFill();
    if (fill > 0) {
        /**
         * Paint the filling
         */
        if (noColor) {
            // Painting on an Alpha-only mask. No need for colors.
            if (filledHighlighter) {
                cairo_set_source_rgba(cr, 1, 1, 1, 1);
            } else {
                cairo_set_source_rgba(cr, 1, 1, 1, static_cast<double>(fill) / 255.0 * opacity);
            }
        } else {
            Util::cairo_set_source_rgbi(cr, background.value_or(s->getColor()), static_cast<double>(fill) / 255.0 * opacity);
        }
        cairo_set_operator(cr, useMask ? CAIRO_OPERATOR_SOURCE : CAIRO_OPERATOR_OVER);

        if (ErasableStroke* erasable = s->getErasable(); erasable != nullptr && ctx.showCurrentEdition) {
            // don't render erasable for previews
            ErasableStrokeView erasableStrokeView(*erasable);
            erasableStrokeView.drawFilling(cr);
        } else {
            StrokeViewHelper::pathToCairo(cr, points);
            cairo_fill(cr);
        }
    }

    /**
     * Picking the colors and alpha values, and the operator
     */
    if (noColor) {
        /**
         * No color: painting onto an alpha mask. Colors will be applied upon blitting.
         */
        cairo_set_source_rgba(cr, 1, 1, 1, 1);
        cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    } else if (highlighter) {
        /**
         * Highlighter without filling.
         */
        Util::cairo_set_source_rgbi(cr, s->getColor(), OPACITY_HIGHLIGHTER);
        cairo_set_operator(cr, ctx.highlighterOperator);
    } else {
        /**
         * Normal pen
         */
        Util::cairo_set_source_rgbi(cr, s->getColor(), opacity);
        cairo_set_operator(cr, opacity == 1 ? CAIRO_OPERATOR_SOURCE : CAIRO_OPERATOR_OVER);
    }

    if (ErasableStroke* erasable = s->getErasable(); erasable != nullptr && ctx.showCurrentEdition) {
        // don't render erasable for previews
        ErasableStrokeView erasableStrokeView(*erasable);
        erasableStrokeView.draw(cr);
    } else if (s->hasPressure() && !highlighter) {
        StrokeViewHelper::drawWithPressure(cr, points, s->getLineStyle());
    } else if (style.getRoughness() > 0 && s->getWidth() > 0 && points.size() >= 2 && !highlighter) {
        strokeSketch(cr, s->getPointVector(), s->getWidth(), style.getRoughness(), std::max(1u, style.getSketchSeed()),
                     style.getDashes(), style.hasRoundedEdges(), style.getArrowStyle().has_value() || points.size() == 2);
    } else {
        StrokeViewHelper::drawNoPressure(cr, points, s->getWidth(), s->getLineStyle());
    }

    const auto& axis = s->getPointVector();
    if (const auto& arrow = style.getArrowStyle(); arrow && axis.size() >= 2 && s->getWidth() > 0 &&
        !(s->getErasable() && ctx.showCurrentEdition)) {
        const double length = xoj::arrow::tipSize(s->getWidth(), axis.front().lineLengthTo(axis.back()));
        auto start = std::find_if(std::next(axis.begin()), axis.end(),
                                  [&](const Point& p) { return !p.equalsPos(axis.front()); });
        auto end = std::find_if(std::next(axis.rbegin()), axis.rend(),
                                [&](const Point& p) { return !p.equalsPos(axis.back()); });
        if (start != axis.end() && end != axis.rend()) {
            drawArrowTip(cr, arrow->start, axis.front(), *start, s->getWidth(), length);
            drawArrowTip(cr, arrow->end, axis.back(), *end, s->getWidth(), length);
        }
    }

    if (useMask) {
        /**
         * Blit the mask onto the target cairo context.
         */

        /**
         * Opacity for the mask's content: the base value depends on the tool:
         * Pen                     : 1
         * Highlighter (no filling): OPACITY_HIGHLIGHTER
         * Highlighter (filled)    : s->getFill() / 255
         */
        double groupAlpha =
                highlighter ? (filledHighlighter ? static_cast<double>(s->getFill()) / 255.0 : OPACITY_HIGHLIGHTER) :
                              1.0;

        // If the stroke has no audio attached, we draw it (even more) translucent
        if (drawTranslucent) {
            groupAlpha *= OPACITY_NO_AUDIO;
            groupAlpha = std::max(MINIMAL_ALPHA, groupAlpha);
        }

        // Blit the mask onto the given cairo context
        cairo_set_operator(ctx.cr, highlighter ? ctx.highlighterOperator : CAIRO_OPERATOR_OVER);

        Util::cairo_set_source_rgbi(ctx.cr, s->getColor(), groupAlpha);

        mask.blitTo(ctx.cr);
    }
}
