#pragma once

#include <optional>
#include <vector>

#include <gtk/gtk.h>

#include "model/LineStyle.h"

struct Palette;

namespace xoj::stroke {
struct Properties {
    LineStyle style;
    Color color;
    double width;
    std::vector<Point> points;
};

auto editProperties(GtkWindow* parent, const Palette& palette, Properties initial) -> std::optional<Properties>;
}
