#pragma once

#include <optional>
#include <string>

#include <gtk/gtk.h>

namespace xoj::text {

struct MathInput {
    std::string source;
    bool latex;
};

auto chooseMathInput(GtkWindow* parent) -> std::optional<MathInput>;

}
