#pragma once

#include <gtk/gtk.h>

#include "model/EmbeddedWebPage.h"

namespace xoj::web {

auto chooseFiles(GtkWindow* parent) -> EmbeddedWebPagePtr;
auto createPanel(EmbeddedWebPagePtr content) -> GtkWidget*;

}
