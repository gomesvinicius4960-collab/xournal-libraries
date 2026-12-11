#include "TextView.h"

#include <algorithm>  // for max
#include <cstddef>    // for size_t

#include "model/Text.h"           // for Text
#include "util/Color.h"           // for cairo_set_source_rgbi
#include "util/Matrix.h"          // for Matrix
#include "util/StringUtils.h"     // for StringUtils
#include "util/raii/CairoWrappers.h"
#include "util/raii/GObjectSPtr.h"
#include "view/View.h"            // for Context, OPACITY_NO_AUDIO, view

#include "filesystem.h"  // for path

using namespace xoj::view;

TextView::TextView(const Text* text): text(text) {}

TextView::~TextView() = default;

auto TextView::initPango(cairo_t* cr, const Text* t) -> xoj::util::GObjectSPtr<PangoLayout> {
    auto layout = t->createPangoLayout();
    pango_cairo_update_layout(cr, layout.get());
    pango_context_set_matrix(pango_layout_get_context(layout.get()), nullptr);

    return layout;
}

void TextView::drawStickyNoteBackground(cairo_t* cr, const xoj::util::Rectangle<double>& bounds, double opacity) {
    xoj::util::CairoSaveGuard guard(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
    cairo_set_source_rgba(cr, 1.0, 0.94, 0.69, opacity);
    cairo_rectangle(cr, bounds.x, bounds.y, bounds.width, bounds.height);
    cairo_fill(cr);
}

void TextView::draw(const Context& ctx) const {
    if (text->isInEditing()) {
        // The drawing is handled by gui/TextEditor
        return;
    }

    xoj::util::CairoSaveGuard saveGuard(ctx.cr);

    // make elements without audio translucent when highlighting elements with audio
    if (ctx.fadeOutNonAudio && text->getAudioFilename().empty()) {
        cairo_set_operator(ctx.cr, CAIRO_OPERATOR_OVER);
        Util::cairo_set_source_rgbi(ctx.cr, text->getColor(), OPACITY_NO_AUDIO);
    } else {
        cairo_set_operator(ctx.cr, CAIRO_OPERATOR_SOURCE);
        Util::cairo_set_source_rgbi(ctx.cr, text->getColor());
    }

    text->getTransformation().transformCairo(ctx.cr);

    auto layout = initPango(ctx.cr, text);
    const std::string& content = text->getText();
    pango_layout_set_text(layout.get(), content.c_str(), static_cast<int>(content.length()));

    if (text->isStickyNote()) {
        const auto boxes = Text::computeBoxesForLayout(layout.get(), text->getWrap());
        const double opacity = ctx.fadeOutNonAudio && text->getAudioFilename().empty() ? OPACITY_NO_AUDIO : 1.0;
        drawStickyNoteBackground(ctx.cr, Text::stickyNoteBounds(boxes), opacity);
    }

    pango_cairo_show_layout(ctx.cr, layout.get());
}
