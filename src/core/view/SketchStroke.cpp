#include "SketchStroke.h"

#include <algorithm>
#include <cmath>

#include "model/Point.h"
#include "util/Util.h"

// Adapted from Excalidraw's @excalidraw/sloppy, renderer.ts (_line and _doubleLine),
// and its Rough.js randomizer. See licenses/sloppy-MIT.txt.
void xoj::view::strokeSketch(cairo_t* cr, const std::vector<Point>& points, double width, double roughness,
                            uint32_t seed, const std::vector<double>& dashes, bool rounded, bool linear) {
    const auto x = std::minmax_element(points.begin(), points.end(), [](const auto& a, const auto& b) {
        return a.x < b.x;
    });
    const auto y = std::minmax_element(points.begin(), points.end(), [](const auto& a, const auto& b) {
        return a.y < b.y;
    });
    const double w = x.second->x - x.first->x;
    const double h = y.second->y - y.first->y;
    const double maximum = std::max(w, h);
    const double minimum = std::min(w, h);
    const bool roundedOutline = rounded && points.size() >= 4 && points.size() <= 12 &&
                                points.front().equalsPos(points.back());
    const bool preserve = roundedOutline || linear || roughness < 2;
    if (!((minimum >= 20 && maximum >= 50) || (rounded && minimum >= 15) || (linear && maximum >= 50))) {
        roughness = std::min(roughness / (maximum < 10 ? 3 : 2), 2.5);
    }

    const auto random = [&seed] {
        seed *= 48271u;
        return (seed & 0x7fffffffu) / 2147483648.0;
    };
    cairo_new_path(cr);
    cairo_set_line_width(cr, width + (dashes.empty() ? 0 : .5));
    Util::cairo_set_dash_from_vector(cr, dashes, 0);
    const auto line = [&](const Point& a, const Point& b) {
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double length = std::hypot(dx, dy);
        if (length <= 0) {
            return;
        }
        const double gain = length < 200 ? 1 : length > 500 ? .4 : 1.233334 - .0016668 * length;
        const auto offset = [&](double amount) { return roughness * gain * (random() * 2 * amount - amount); };
        for (int pass = 0; pass < (dashes.empty() ? 2 : 1); ++pass) {
            const double variation = std::min(2.0, length / 10) / (pass == 0 ? 1 : 2);
            const double divergence = .2 + random() * .2;
            const double bowX = offset(dy / 100);
            const double bowY = offset(-dx / 100);
            const double x0 = a.x + (preserve ? 0 : offset(variation));
            const double y0 = a.y + (preserve ? 0 : offset(variation));
            const double x1 = bowX + a.x + dx * divergence + offset(variation);
            const double y1 = bowY + a.y + dy * divergence + offset(variation);
            const double x2 = bowX + a.x + 2 * dx * divergence + offset(variation);
            const double y2 = bowY + a.y + 2 * dy * divergence + offset(variation);
            const double x3 = b.x + (preserve ? 0 : offset(variation));
            const double y3 = b.y + (preserve ? 0 : offset(variation));
            cairo_move_to(cr, x0, y0);
            cairo_curve_to(cr, x1, y1, x2, y2, x3, y3);
        }
    };
    if (roundedOutline) {
        const size_t count = points.size() - 1;
        const double radius = std::min(32.0, minimum / 4);
        for (size_t i = 0; i < count; ++i) {
            const auto& a = points[i];
            const auto& corner = points[(i + 1) % count];
            const auto& b = points[(i + 2) % count];
            const double length = a.lineLengthTo(corner);
            const double nextLength = corner.lineLengthTo(b);
            if (length <= 0 || nextLength <= 0) {
                continue;
            }
            const auto start = a.lineTo(corner, std::min(radius, length / 2));
            const auto enter = corner.lineTo(a, std::min(radius, length / 2));
            const auto leave = corner.lineTo(b, std::min(radius, nextLength / 2));
            line(start, enter);

            // The quadratic corner is normalized to a cubic as in Sloppy's SVG renderer.
            const auto c1 = enter.relativeLineTo(corner, 2. / 3);
            const auto c2 = leave.relativeLineTo(corner, 2. / 3);
            for (int pass = 0; pass < (dashes.empty() ? 2 : 1); ++pass) {
                const auto shift = [&] { return roughness * (random() * 2 - 1) * (2 + pass * .3); };
                const double x1 = c1.x + shift();
                const double y1 = c1.y + shift();
                const double x2 = c2.x + shift();
                const double y2 = c2.y + shift();
                cairo_move_to(cr, enter.x, enter.y);
                cairo_curve_to(cr, x1, y1, x2, y2, leave.x, leave.y);
            }
        }
    } else {
        for (size_t i = 1; i < points.size(); ++i) {
            line(points[i - 1], points[i]);
        }
    }
    cairo_stroke(cr);
}
