#pragma once

#include <optional>

#include <gtk/gtk.h>

#include "util/Color.h"

struct Palette;

namespace xoj::colors {

void recordCustomColor(Color color, bool registerColor = false);
void rememberEditedColor(Color color, const Palette& palette);
void addPaletteSwatches(GtkColorChooser* chooser, const Palette& palette);
std::optional<Color> chooseColor(GtkWindow* parent, const Palette& palette, Color current);

}  // namespace xoj::colors
