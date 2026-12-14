/*
 * Xournal++
 *
 * This file is part of the Xournal UnitTests
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#include <config-test.h>
#include <gtest/gtest.h>

#include "model/StrokeStyle.h"
#include "util/raii/CairoWrappers.h"
#include "view/SketchStroke.h"

namespace {
constexpr double dashLinePattern[] = {6, 3};
constexpr double dashDotLinePattern[] = {6, 3, 0.5, 3};
constexpr double dotLinePattern[] = {0.5, 3};
constexpr double custPattern[] = {0.01, 1.0, 0.005};
}  // namespace

TEST(StrokeStyle, testParseStyle) {
    EXPECT_EQ(StrokeStyle::parseStyle("random"), LineStyle());
    EXPECT_EQ(StrokeStyle::parseStyle("cust: "), LineStyle());
    EXPECT_EQ(StrokeStyle::parseStyle("cust: 1 -2"), LineStyle());
    EXPECT_EQ(StrokeStyle::parseStyle("cust: 1 invalid"), LineStyle());
    EXPECT_EQ(StrokeStyle::parseStyle("cust: 0 0"), LineStyle());

    LineStyle l1;
    double testData[] = {100, 200, 300};
    l1.setDashes(std::vector<double>(testData, testData + 3));
    EXPECT_EQ(StrokeStyle::parseStyle("cust: 100 200 300"), l1);
}

TEST(StrokeStyle, testFormatStyle) {
    LineStyle dashLine;
    dashLine.setDashes(std::vector<double>(dashLinePattern, dashLinePattern + 2));
    EXPECT_EQ(StrokeStyle::formatStyle(dashLine), "dash");

    LineStyle dashDot;
    dashDot.setDashes(std::vector<double>(dashDotLinePattern, dashDotLinePattern + 4));
    EXPECT_EQ(StrokeStyle::formatStyle(dashDot), "dashdot");

    LineStyle dotLine;
    dotLine.setDashes(std::vector<double>(dotLinePattern, dotLinePattern + 2));
    EXPECT_EQ(StrokeStyle::formatStyle(dotLine), "dot");

    LineStyle custLine;
    custLine.setDashes(std::vector<double>(custPattern, custPattern + 3));
    EXPECT_EQ(StrokeStyle::formatStyle(custLine), "cust: 0.01 1.00 0.01");
}

TEST(StrokeStyle, bucketSettingsRoundTripWithCustomDashes) {
    auto style = StrokeStyle::parseStyle("cust: 6 3 1 3");
    style.setOpacity(.6);
    style.setBucketStyle({BucketStyle::Cross, 25, 11, 1.5, 3, Color{255, 70, 32, 128}, true});
    const auto restored = StrokeStyle::parseStyle(StrokeStyle::formatStyle(style, true));
    EXPECT_EQ(restored, style);
}

TEST(StrokeStyle, connectorAppearanceRoundTrips) {
    auto style = StrokeStyle::parseStyle("dash");
    style.setRoughness(1.25);
    style.setOpacity(.7);
    style.setArrowStyle(ArrowStyle{ArrowStyle::Orthogonal, ArrowStyle::Circle, ArrowStyle::Triangle});
    EXPECT_EQ(StrokeStyle::parseStyle(StrokeStyle::formatStyle(style, true)), style);
    EXPECT_EQ(StrokeStyle::formatStyle(style), "dash");
    EXPECT_FALSE(StrokeStyle::parseStyle("arrow:9 0 2 plain").getArrowStyle());
}

TEST(StrokeStyle, orthogonalConnectorKeepsEndpointsAndStraightApproaches) {
    const Point start(10, 20);
    const Point end(130, 90);
    const auto path = xoj::arrow::route(start, end, ArrowStyle::Orthogonal, true);
    ASSERT_GT(path.size(), 4u);
    EXPECT_EQ(path.front(), start);
    EXPECT_EQ(path.back(), end);
    EXPECT_EQ(path[1].y, start.y);
    EXPECT_EQ(path[path.size() - 2].y, end.y);
    const auto mixed = xoj::arrow::route(start, end, ArrowStyle::Orthogonal, false, {}, true);
    ASSERT_GT(mixed.size(), 4u);
    EXPECT_EQ(mixed[1].x, start.x);
    EXPECT_EQ(mixed[mixed.size() - 2].y, end.y);
    const auto curve = xoj::arrow::route(start, end, ArrowStyle::Curved, true);
    ASSERT_GT(curve.size(), 2u);
    EXPECT_EQ(curve.front(), start);
    EXPECT_EQ(curve.back(), end);
}

TEST(StrokeStyle, sketchSeedSurvivesStylePersistence) {
    LineStyle style;
    style.setRoughness(2);
    style.setSketchSeed(12345);
    const auto restored = StrokeStyle::parseStyle(StrokeStyle::formatStyle(style, true));
    EXPECT_EQ(restored, style);
    style.setRoughness(0);
    EXPECT_EQ(StrokeStyle::parseStyle(StrokeStyle::formatStyle(style, true)), style);
}

TEST(StrokeStyle, sameRoughnessVariesByObjectAndIsStableBySeed) {
    const auto render = [](uint32_t seed) {
        constexpr int width = 160, height = 100;
        std::vector<unsigned char> bytes(width * height * 4);
        xoj::util::CairoSurfaceSPtr surface(
                cairo_image_surface_create_for_data(bytes.data(), CAIRO_FORMAT_ARGB32, width, height, width * 4),
                xoj::util::adopt);
        xoj::util::CairoSPtr cr(cairo_create(surface.get()), xoj::util::adopt);
        cairo_set_source_rgb(cr.get(), 0, 0, 0);
        xoj::view::strokeSketch(cr.get(), {{20, 20}, {120, 20}, {120, 75}, {20, 75}, {20, 20}}, 2, 2, seed, {},
                                true, false);
        cairo_surface_flush(surface.get());
        return bytes;
    };
    EXPECT_EQ(render(38), render(38));
    EXPECT_NE(render(38), render(39));
}
