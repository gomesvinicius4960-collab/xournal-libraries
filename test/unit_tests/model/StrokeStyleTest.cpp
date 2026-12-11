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
