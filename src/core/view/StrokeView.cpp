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
#include "filesystem.h"  // for path

class ErasableStroke;

using xoj::util::Rectangle;
using namespace xoj::view;

StrokeView::StrokeView(const Stroke* s): s(s) {}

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
        const double inset = std::min(12.0, length / 5);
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

void StrokeView::draw(const Context& ctx) const {

    if (s->getPointCount() < 2) {
        // Should not happen
        g_warning("View::StrokeView::draw empty stroke...");
        return;
    }

    const auto& style = s->getLineStyle();
    auto decorated = style.hasRoundedEdges() ? roundedPolygon(s->getPointVector()) : std::vector<Point>{};
    if (style.getRoughness() > 0 && s->getWidth() > 0) {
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
    } else {
        StrokeViewHelper::drawNoPressure(cr, points, s->getWidth(), s->getLineStyle());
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
