#pragma once

#include <optional>
#include <vector>

#include "model/Point.h"

struct ArrowStyle {
    enum Route { Straight, Curved, Orthogonal };
    enum Tip { None, Open, Triangle, TriangleOutline, Bar, Dot, Circle, Diamond, DiamondOutline };

    Route route = Straight;
    Tip start = None;
    Tip end = Triangle;

    bool operator==(const ArrowStyle&) const = default;
};

namespace xoj::arrow {
auto route(Point start, Point end, ArrowStyle::Route kind, bool horizontalFirst,
           const std::vector<Point>& waypoints = {}, std::optional<bool> horizontalLast = std::nullopt) -> std::vector<Point>;
auto roundCorners(const std::vector<Point>& corners, double radius) -> std::vector<Point>;
std::vector<Point> controlPoints(const std::vector<Point>& path, ArrowStyle::Route kind);
double tipSize(double width, double distance);
}
