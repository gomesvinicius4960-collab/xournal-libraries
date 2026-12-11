/*
 * Xournal++
 *
 * Dash definition of a stroke
 *
 * @author Xournal++ Team
 * https://github.com/xournalpp/xournalpp
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <optional>
#include <vector>

#include "util/Color.h"

#include "util/serializing/Serializable.h"  // for Serializable

class ObjectInputStream;
class ObjectOutputStream;

enum class LineStyleProperty { Dashes, Texture, Opacity, Background, Edges };


class LineStyle: public Serializable {
public:
    LineStyle();
    ~LineStyle() override;

    bool operator==(const LineStyle& other) const;

public:
    // Serialize interface
    void serialize(ObjectOutputStream& out) const override;
    void readSerialized(ObjectInputStream& in) override;

    /**
     * Get dash vector
     *
     * @return dashes
     */
    const std::vector<double>& getDashes() const;

    /**
     * @return true if dashed
     */
    bool hasDashes() const;

    double getRoughness() const { return roughness; }
    double getRoughnessSpacing() const { return roughnessSpacing; }
    void setRoughness(double value, double spacing = 15);
    double getOpacity() const { return opacity; }
    void setOpacity(double value);
    auto getBackground() const -> std::optional<Color> { return background; }
    void setBackground(std::optional<Color> color) { background = color; }
    bool hasRoundedEdges() const { return roundedEdges; }
    void setRoundedEdges(bool enabled) { roundedEdges = enabled; }

    /**
     * Set the dash vector and count
     *
     * @param dashes Dash data, will be moved, and continuous use from caller invalid
     */
    void setDashes(std::vector<double>&& dashes);

private:
    std::vector<double> dashes;
    double roughness = 0;
    double roughnessSpacing = 15;
    double opacity = 1;
    std::optional<Color> background;
    bool roundedEdges = false;
};
