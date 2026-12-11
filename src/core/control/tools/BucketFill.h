#pragma once

#include "model/PageRef.h"
#include "util/Point.h"

class Control;

namespace xoj::tool {
void fillBoundedRegion(Control* control, const PageRef& page, xoj::util::Point<double> origin);
}
