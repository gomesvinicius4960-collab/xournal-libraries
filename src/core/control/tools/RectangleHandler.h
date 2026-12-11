/*
 * Xournal++
 *
 * Handles input to draw a rectangle
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <vector>  // for vector

#include "model/PageRef.h"  // for PageRef

#include "BaseShapeHandler.h"  // for BaseShapeHandler

class Point;
class Control;

class RectangleHandler: public BaseShapeHandler {
public:
    enum class Shape { Rectangle, Diamond };

    RectangleHandler(Control* control, const PageRef& page, Shape shape = Shape::Rectangle);
    ~RectangleHandler() override;

private:
    Shape shapeType;

    auto createShape(bool isAltDown, bool isShiftDown, bool isControlDown)
            -> std::pair<std::vector<Point>, Range> override;
};
