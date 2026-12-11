#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "model/Element.h"

namespace xoj::excalidraw {

struct Drawing {
    std::vector<ElementPtr> objects;
    size_t skipped = 0;
};

struct LibraryItem {
    std::string name;
    Drawing drawing;
};

std::optional<Drawing> parseDrawing(std::string_view data);
std::optional<std::vector<LibraryItem>> parseLibrary(std::string_view data);

}
