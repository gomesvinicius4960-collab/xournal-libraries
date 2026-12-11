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
           opacity == rhs.opacity && background == rhs.background && roundedEdges == rhs.roundedEdges; }

void LineStyle::serialize(ObjectOutputStream& out) const {
    out.writeObject("LineStyle");

    out.writeData(this->dashes);
    if (roughness > 0 || opacity != 1 || background || roundedEdges) {
        out.writeDouble(roughness);
        out.writeDouble(roughnessSpacing);
        out.writeDouble(opacity);
        out.writeInt((background ? 1 : 0) | (roundedEdges ? 2 : 0));
        if (background) {
            out.writeUInt(static_cast<uint32_t>(*background));
        }
    }

    out.endObject();
}

void LineStyle::readSerialized(ObjectInputStream& in) {
    in.readObject("LineStyle");

    in.readData(dashes);
    const double intensity = in.atEndOfObject() ? 0 : in.readDouble();
    const double spacing = in.atEndOfObject() ? 15 : in.readDouble();
    setRoughness(intensity, spacing);
    setOpacity(in.atEndOfObject() ? 1 : in.readDouble());
    const int flags = in.atEndOfObject() ? 0 : in.readInt();
    background = flags & 1 ? std::optional<Color>{Color(in.readUInt())} : std::nullopt;
    roundedEdges = (flags & 2) != 0;

    in.endObject();
}

auto LineStyle::getDashes() const -> const std::vector<double>& { return dashes; }

void LineStyle::setDashes(std::vector<double>&& dashes) { this->dashes = std::move(dashes); }

auto LineStyle::hasDashes() const -> bool { return !dashes.empty(); }

void LineStyle::setRoughness(double value, double spacing) {
    roughness = std::isfinite(value) ? std::clamp(value, 0.0, 4.0) : 0.0;
    roughnessSpacing = roughness > 0 && std::isfinite(spacing) ? std::clamp(spacing, 4.0, 50.0) : 15;
}

void LineStyle::setOpacity(double value) { opacity = std::isfinite(value) ? std::clamp(value, 0.0, 1.0) : 1.0; }
