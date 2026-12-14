#include "ArrowStyle.h"

#include <algorithm>

auto xoj::arrow::roundCorners(const std::vector<Point>& corners, double radius) -> std::vector<Point> {
    if (corners.size() < 3) {
        return corners;
    }
    std::vector<Point> points{corners.front()};
    for (size_t i = 1; i + 1 < corners.size(); ++i) {
        const auto& corner = corners[i];
        const double trim = std::min({radius, corner.lineLengthTo(corners[i - 1]) / 2,
                                     corner.lineLengthTo(corners[i + 1]) / 2});
        if (trim <= 0) {
            continue;
        }
        const auto before = corner.lineTo(corners[i - 1], trim);
        const auto after = corner.lineTo(corners[i + 1], trim);
        points.push_back(before);
        for (int step = 1; step <= 8; ++step) {
            const double t = step / 8.0;
            const double u = 1 - t;
            points.emplace_back(u * u * before.x + 2 * u * t * corner.x + t * t * after.x,
                                u * u * before.y + 2 * u * t * corner.y + t * t * after.y);
        }
    }
    points.push_back(corners.back());
    return points;
}

auto xoj::arrow::route(Point start, Point end, ArrowStyle::Route kind, bool horizontalFirst,
                       const std::vector<Point>& waypoints, std::optional<bool> horizontalLast) -> std::vector<Point> {
    std::vector<Point> corners{start};
    if (kind == ArrowStyle::Orthogonal) {
        for (const auto& next: waypoints) {
            const auto last = corners.back();
            corners.emplace_back(horizontalFirst ? next.x : last.x, horizontalFirst ? last.y : next.y);
            corners.push_back(next);
        }
        const auto last = corners.back();
        const double x = (last.x + end.x) / 2;
        const double y = (last.y + end.y) / 2;
        if (horizontalLast && *horizontalLast != horizontalFirst) {
            corners.emplace_back(horizontalFirst ? end.x : last.x, horizontalFirst ? last.y : end.y);
        } else if (horizontalFirst) {
            corners.emplace_back(x, last.y);
            corners.emplace_back(x, end.y);
        } else {
            corners.emplace_back(last.x, y);
            corners.emplace_back(end.x, y);
        }
    } else if (!waypoints.empty()) {
        corners.insert(corners.end(), waypoints.begin(), waypoints.end());
    } else if (kind == ArrowStyle::Curved) {
        corners.emplace_back((start.x + end.x) / 2 - (end.y - start.y) * .28,
                             (start.y + end.y) / 2 + (end.x - start.x) * .28);
    }
    corners.push_back(end);
    corners.erase(std::unique(corners.begin(), corners.end(), [](const Point& a, const Point& b) {
                      return a.equalsPos(b);
                  }), corners.end());
    if (corners.size() < 2) {
        return {start, end};
    }
    switch (kind) {
        case ArrowStyle::Straight:
            return corners;
        case ArrowStyle::Curved:
            return roundCorners(corners, start.lineLengthTo(end));
        case ArrowStyle::Orthogonal:
            return roundCorners(corners, 14);
    }
    return corners;
}

double xoj::arrow::tipSize(double width, double distance) {
    return std::min(std::max(6.0, width * 5.5), distance * .45);
}

std::vector<Point> xoj::arrow::controlPoints(const std::vector<Point>& path, ArrowStyle::Route kind) {
    if (path.size() <= 2 || kind == ArrowStyle::Straight) {
        return path;
    }
    // A rounded bend stores its entry, eight quadratic samples and its exit
    // as the last sample. The midpoint recovers the original control point.
    std::vector<Point> controls{path.front()};
    if ((path.size() - 2) % 9 == 0) {
        for (size_t i = 1; i + 8 < path.size(); i += 9) {
            const auto a = path[i];
            const auto m = path[i + 4];
            const auto b = path[i + 8];
            controls.emplace_back(2 * m.x - (a.x + b.x) / 2, 2 * m.y - (a.y + b.y) / 2);
        }
    }
    controls.push_back(path.back());
    return controls;
}
