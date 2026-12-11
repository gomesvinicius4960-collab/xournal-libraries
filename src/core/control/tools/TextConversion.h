#pragma once

#include <vector>

#include "model/Element.h"

namespace xoj::text {

// Converts a text or LaTeX element at its current position on the page.
auto convert(const Element& source, bool toImage) -> std::vector<ElementPtr>;

}
