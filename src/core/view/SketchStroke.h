#pragma once

#include <cstdint>
#include <vector>

#include <cairo.h>

class Point;

namespace xoj::view {
void strokeSketch(cairo_t* cr, const std::vector<Point>& points, double width, double roughness, uint32_t seed,
                  const std::vector<double>& dashes, bool rounded, bool linear);
}
