#include "Element.h"

#include <iomanip>
#include <sstream>

#include <algorithm>  // for max, min
#include <cmath>      // for ceil, floor, NAN
#include <cstdint>    // for uint32_t

#include <glib.h>  // for gint

#include "util/Point.h"
#include "util/safe_casts.h"                      // for as_unsigned
#include "util/serializing/ObjectInputStream.h"   // for ObjectInputStream
#include "util/serializing/ObjectOutputStream.h"  // for ObjectOutputStream

using xoj::util::Rectangle;

Element::Element(ElementType type): type(type) {}

auto Element::getType() const -> ElementType { return this->type; }

auto Element::getBoundingBox() const -> const Rectangle<double>& {
    if (!this->sizeCalculated) {
        this->sizeCalculated = true;
        calcSize();
    }
    return this->boundingBox;
}

auto Element::getSnappedBounds() const -> const Rectangle<double>& {
    if (!this->sizeCalculated) {
        this->sizeCalculated = true;
        calcSize();
    }
    return this->snappedBounds;
}

void Element::setColor(Color color) { this->color = color; }

auto Element::getColor() const -> Color { return this->color; }

auto Element::intersectsArea(double x, double y, double width, double height) const -> bool {
    return this->getBoundingBox().intersects(xoj::util::Rectangle<double>(x, y, width, height)).has_value();
}

auto Element::hasBoundingBoxContaining(double x, double y) const -> bool {
    return Range(this->getBoundingBox()).contains(x, y);
}

std::string Element::serializeObjectLinks() const {
    if (links.id.empty() && links.start.empty() && links.end.empty()) {
        return {};
    }
    std::ostringstream stream;
    stream << std::quoted(links.id) << ' ' << std::quoted(links.start) << ' ' << std::quoted(links.end)
           << ' ' << links.startPoints << ' ' << links.endPoints;
    return stream.str();
}

void Element::readObjectLinks(const std::string& data) {
    std::istringstream stream(data);
    ObjectLinks value;
    if (stream >> std::quoted(value.id) >> std::quoted(value.start) >> std::quoted(value.end) >>
        value.startPoints >> value.endPoints) {
        value.startPoints = std::clamp<size_t>(value.startPoints, 1, 5);
        value.endPoints = std::clamp<size_t>(value.endPoints, 1, 5);
        links = std::move(value);
    } else {
        links = {};
    }
}

void Element::serialize(ObjectOutputStream& out) const {
    out.writeObject("Element");

    out.writeUInt(uint32_t(this->color));
    const auto objectLinks = serializeObjectLinks();
    if (!objectGroup.empty() || !objectLinks.empty()) {
        out.writeString(objectGroup);
        if (!objectLinks.empty()) {
            out.writeString(objectLinks);
        }
    }

    out.endObject();
}

void Element::readSerialized(ObjectInputStream& in) {
    in.readObject("Element");

    this->color = Color(in.readUInt());
    objectGroup = in.atEndOfObject() ? std::string{} : in.readString();
    readObjectLinks(in.atEndOfObject() ? std::string{} : in.readString());

    in.endObject();
}

namespace xoj {

auto refElementContainer(const std::vector<ElementPtr>& elements) -> std::vector<Element*> {
    std::vector<Element*> result(elements.size());
    std::transform(elements.begin(), elements.end(), result.begin(), [](auto const& e) { return e.get(); });
    return result;
}

}  // namespace xoj
