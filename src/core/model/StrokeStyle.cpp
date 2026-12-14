#include "StrokeStyle.h"

#include <cstring>   // for memcmp, strcmp, strncmp
#include <iomanip>   // for setprecision
#include <iterator>  // for ostream_iterator
#include <map>       // for map
#include <sstream>   // for istringstream
#include <vector>    // for vector

#include "model/LineStyle.h"  // for LineStyle
#include "util/serdesstream.h"

namespace {

constexpr auto CUSTOM_KEY = "cust: ";

const std::map<std::string, std::vector<double>> predefinedPatterns = {
        {"dash", {6, 3}}, {"dashdot", {6, 3, 0.5, 3}}, {"dot", {0.5, 3}},
        {"longdash", {12, 5}}, {"dashdotdot", {8, 3, 0.5, 3, 0.5, 3}}};

auto formatStyle(const std::vector<double>& dashes) -> std::string {

    // Check if dashes match named predefined dashes.
    for (auto& pair: predefinedPatterns) {
        if (pair.second == dashes) {
            return pair.first;
        }
    }

    // Else generate custom dashes string
    auto custom = serdes_stream<std::ostringstream>();
    custom << std::setprecision(2) << std::fixed;
    custom << CUSTOM_KEY;
    std::copy(dashes.begin(), dashes.end(), std::ostream_iterator<double>(custom, " "));

    // Return dashes string with traling space removed.
    return custom.str().substr(0, custom.str().length() - 1);
}

}  // namespace

auto StrokeStyle::parseStyle(const std::string& style) -> LineStyle {
    if (style.starts_with("arrow:")) {
        auto input = serdes_stream<std::istringstream>(style.substr(6));
        int route, start, end;
        if (!(input >> route >> start >> end) || route < ArrowStyle::Straight || route > ArrowStyle::Orthogonal ||
            start < ArrowStyle::None || start > ArrowStyle::DiamondOutline ||
            end < ArrowStyle::None || end > ArrowStyle::DiamondOutline) {
            return {};
        }
        std::string appearance;
        std::getline(input >> std::ws, appearance);
        if (appearance.find("arrow:") != std::string::npos) {
            return {};
        }
        auto result = parseStyle(appearance);
        result.setArrowStyle(ArrowStyle{static_cast<ArrowStyle::Route>(route),
                                        static_cast<ArrowStyle::Tip>(start), static_cast<ArrowStyle::Tip>(end)});
        return result;
    }
    if (style.starts_with("bucket:")) {
        auto stream = serdes_stream<std::istringstream>(style.substr(7));
        int pattern;
        uint32_t color;
        BucketStyle bucket;
        if (!(stream >> pattern >> bucket.angle >> bucket.spacing >> bucket.weight >> bucket.borderWidth >>
              color >> bucket.activeLayerOnly) || pattern < BucketStyle::Solid || pattern > BucketStyle::Dots) {
            return {};
        }
        std::string appearance;
        std::getline(stream >> std::ws, appearance);
        if (appearance.starts_with("bucket:")) {
            return {};
        }
        auto result = parseStyle(appearance);
        bucket.pattern = static_cast<BucketStyle::Pattern>(pattern);
        bucket.borderColor = Color(color);
        result.setBucketStyle(bucket);
        return result;
    }
    if (style.starts_with("paint:")) {
        auto stream = serdes_stream<std::istringstream>(style.substr(6));
        double opacity = 1;
        int64_t color = -1;
        bool roundedEdges = false;
        if (!(stream >> opacity >> color >> roundedEdges)) {
            return {};
        }
        std::string lineStyle;
        std::getline(stream >> std::ws, lineStyle);
        if (lineStyle.starts_with("paint:") || lineStyle.starts_with("bucket:")) {
            return {};
        }
        auto result = parseStyle(lineStyle);
        result.setOpacity(opacity);
        result.setRoundedEdges(roundedEdges);
        if (color >= 0 && color <= UINT32_MAX) {
            result.setBackground(Color(static_cast<uint32_t>(color)));
        }
        return result;
    }
    if (style.starts_with("rough:")) {
        auto stream = serdes_stream<std::istringstream>(style.substr(6));
        double amplitude = 0;
        double spacing = 15;
        if (!(stream >> amplitude >> spacing)) {
            return {};
        }
        std::string dashStyle;
        std::getline(stream >> std::ws, dashStyle);
        if (dashStyle.starts_with("rough:") || dashStyle.starts_with("paint:") || dashStyle.starts_with("bucket:")) {
            return {};
        }
        uint32_t seed = 0;
        if (dashStyle.starts_with("seed=")) {
            auto options = serdes_stream<std::istringstream>(dashStyle.substr(5));
            if (!(options >> seed)) {
                return {};
            }
            std::getline(options >> std::ws, dashStyle);
            if (dashStyle.find(':') != std::string::npos && !dashStyle.starts_with("cust: ")) {
                return {};
            }
        }
        auto result = parseStyle(dashStyle);
        result.setSketchSeed(seed);
        result.setRoughness(amplitude, spacing);
        return result;
    }

    auto it = predefinedPatterns.find(style);
    if (it != predefinedPatterns.end()) {
        LineStyle ls;
        std::vector<double> dashes = it->second;
        ls.setDashes(std::move(dashes));
        return ls;
    }

    if (style.substr(0, strlen(CUSTOM_KEY)) != CUSTOM_KEY) {
        return LineStyle();
    }

    auto dashStream = serdes_stream<std::stringstream>(style);
    std::vector<double> dashes;

    dashStream.seekg(strlen(CUSTOM_KEY));
    while (dashStream >> std::ws && !dashStream.eof()) {
        double value;
        if (!(dashStream >> value) || value < 0 || value > 1000 || dashes.size() >= 64) {
            return {};
        }
        dashes.push_back(value);
    }

    LineStyle ls;
    ls.setDashes(std::move(dashes));
    return ls;
}

auto StrokeStyle::formatStyle(const LineStyle& style, bool includeAppearance) -> std::string {
    if (includeAppearance && style.getArrowStyle()) {
        auto plain = style;
        plain.setArrowStyle(std::nullopt);
        const auto& arrow = *style.getArrowStyle();
        return "arrow:" + std::to_string(arrow.route) + ' ' + std::to_string(arrow.start) + ' ' +
               std::to_string(arrow.end) + ' ' + formatStyle(plain, true);
    }
    if (includeAppearance && style.getBucketStyle()) {
        const auto& paint = *style.getBucketStyle();
        auto stream = serdes_stream<std::ostringstream>();
        auto appearance = style;
        appearance.clearBucketStyle();
        stream << "bucket:" << paint.pattern << ' ' << paint.angle << ' ' << paint.spacing << ' ' << paint.weight << ' '
               << paint.borderWidth << ' ' << uint32_t(paint.borderColor) << ' ' << paint.activeLayerOnly << ' '
               << formatStyle(appearance, true);
        return stream.str();
    }
    if (includeAppearance && (style.getOpacity() != 1 || style.getBackground() || style.hasRoundedEdges())) {
        auto plain = style;
        plain.setOpacity(1);
        plain.setBackground(std::nullopt);
        plain.setRoundedEdges(false);
        auto stream = serdes_stream<std::ostringstream>();
        const auto background = style.getBackground();
        const int64_t color = background ? static_cast<uint32_t>(*background) : int64_t{-1};
        stream << "paint:" << style.getOpacity() << ' ' << color << ' ' << style.hasRoundedEdges() << ' '
               << formatStyle(plain, true);
        return stream.str();
    }
    if (includeAppearance && (style.getRoughness() > 0 || style.getSketchSeed())) {
        auto stream = serdes_stream<std::ostringstream>();
        stream << "rough:" << style.getRoughness() << ' ' << style.getRoughnessSpacing() << ' ';
        if (style.getSketchSeed()) {
            stream << "seed=" << style.getSketchSeed() << ' ';
        }
        stream << formatStyle(style);
        return stream.str();
    }
    const auto& dashes = style.getDashes();
    if (!dashes.empty()) {
        return ::formatStyle(dashes);
    }

    // Should not be returned, in this case the attribute is not written
    return "plain";
}
