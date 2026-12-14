#include "LineStyle.h"

#include <algorithm>
#include <cmath>
#include <cstring>  // for memcpy
#include <vector>   // for vector

#include <glib.h>  // for g_free, g_malloc

#include "util/serializing/ObjectInputStream.h"   // for ObjectInputStream
#include "util/serializing/ObjectOutputStream.h"  // for ObjectOutputStream


LineStyle::LineStyle() = default;

LineStyle::~LineStyle() = default;

auto LineStyle::operator==(const LineStyle& rhs) const -> bool { return dashes == rhs.dashes && roughness == rhs.roughness && roughnessSpacing == rhs.roughnessSpacing &&
           opacity == rhs.opacity && background == rhs.background && roundedEdges == rhs.roundedEdges && bucket == rhs.bucket && arrow == rhs.arrow && sketchSeed == rhs.sketchSeed; }

void LineStyle::serialize(ObjectOutputStream& out) const {
    out.writeObject("LineStyle");

    out.writeData(this->dashes);
    if (roughness > 0 || opacity != 1 || background || roundedEdges || bucket || arrow || sketchSeed) {
        out.writeDouble(roughness);
        out.writeDouble(roughnessSpacing);
        out.writeDouble(opacity);
        out.writeInt((background ? 1 : 0) | (roundedEdges ? 2 : 0) | (bucket ? 4 : 0) | (arrow ? 8 : 0) | (sketchSeed ? 16 : 0));
        if (background) {
            out.writeUInt(static_cast<uint32_t>(*background));
        }
        if (bucket) {
            out.writeInt(bucket->pattern);
            out.writeDouble(bucket->angle);
            out.writeDouble(bucket->spacing);
            out.writeDouble(bucket->weight);
            out.writeDouble(bucket->borderWidth);
            out.writeUInt(uint32_t(bucket->borderColor));
            out.writeInt(bucket->activeLayerOnly);
        }
        if (arrow) {
            out.writeInt(arrow->route);
            out.writeInt(arrow->start);
            out.writeInt(arrow->end);
        }
        if (sketchSeed) {
            out.writeUInt(sketchSeed);
        }
    }

    out.endObject();
}

void LineStyle::readSerialized(ObjectInputStream& in) {
    in.readObject("LineStyle");

    std::vector<double> values;
    in.readData(values);
    setDashes(std::move(values));
    const double intensity = in.atEndOfObject() ? 0 : in.readDouble();
    const double spacing = in.atEndOfObject() ? 15 : in.readDouble();
    setRoughness(intensity, spacing);
    setOpacity(in.atEndOfObject() ? 1 : in.readDouble());
    const int flags = in.atEndOfObject() ? 0 : in.readInt();
    background = flags & 1 ? std::optional<Color>{Color(in.readUInt())} : std::nullopt;
    roundedEdges = (flags & 2) != 0;
    bucket.reset();
    if (flags & 4) {
        const auto pattern = std::clamp(in.readInt(), int(BucketStyle::Solid), int(BucketStyle::Dots));
        setBucketStyle({static_cast<BucketStyle::Pattern>(pattern), in.readDouble(), in.readDouble(), in.readDouble(),
                        in.readDouble(), Color(in.readUInt()), in.readInt() != 0});
    }

    arrow.reset();
    if (flags & 8) {
        const auto route = std::clamp(in.readInt(), int(ArrowStyle::Straight), int(ArrowStyle::Orthogonal));
        const auto start = std::clamp(in.readInt(), int(ArrowStyle::None), int(ArrowStyle::DiamondOutline));
        const auto end = std::clamp(in.readInt(), int(ArrowStyle::None), int(ArrowStyle::DiamondOutline));
        arrow = ArrowStyle{static_cast<ArrowStyle::Route>(route), static_cast<ArrowStyle::Tip>(start),
                           static_cast<ArrowStyle::Tip>(end)};
    }

    sketchSeed = (flags & 16) ? in.readUInt() : 0;
    in.endObject();
}

auto LineStyle::getDashes() const -> const std::vector<double>& { return dashes; }

void LineStyle::setDashes(std::vector<double>&& values) {
    const auto invalid = [](double value) { return !std::isfinite(value) || value < 0; };
    if (values.empty() || std::any_of(values.begin(), values.end(), invalid) ||
        std::none_of(values.begin(), values.end(), [](double value) { return value > 0; })) {
        dashes.clear();
        return;
    }
    dashes = std::move(values);
}

void LineStyle::setBucketStyle(BucketStyle value) {
    const auto clamp = [](double value, double min, double max, double fallback) {
        return std::isfinite(value) ? std::clamp(value, min, max) : fallback;
    };
    value.angle = clamp(value.angle, -180, 180, 45);
    value.spacing = clamp(value.spacing, 2, 100, 7);
    value.weight = clamp(value.weight, .1, 20, 1);
    value.borderWidth = clamp(value.borderWidth, 0, 30, 0);
    bucket = value;
}

auto LineStyle::hasDashes() const -> bool { return !dashes.empty(); }

void LineStyle::setRoughness(double value, double spacing) {
    roughness = std::isfinite(value) ? std::clamp(value, 0.0, 4.0) : 0.0;
    roughnessSpacing = roughness > 0 && std::isfinite(spacing) ? std::clamp(spacing, 4.0, 50.0) : 15;
}

void LineStyle::setOpacity(double value) { opacity = std::isfinite(value) ? std::clamp(value, 0.0, 1.0) : 1.0; }
