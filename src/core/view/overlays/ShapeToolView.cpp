#include "ShapeToolView.h"

#include <vector>

#include "control/tools/BaseShapeHandler.h"
#include "util/raii/CairoWrappers.h"
#include "view/Repaintable.h"
#include "view/StrokeViewHelper.h"
#include "view/StrokeView.h"
#include "view/View.h"
#include "model/Stroke.h"

using namespace xoj::view;

ShapeToolView::ShapeToolView(const BaseShapeHandler* toolHandler, Repaintable* parent):
        BaseShapeOrSplineToolView(toolHandler, parent), toolHandler(toolHandler) {
    this->registerToPool(toolHandler->getViewPool());
}

ShapeToolView::~ShapeToolView() noexcept { this->unregisterFromPool(); }

void ShapeToolView::draw(cairo_t* cr) const {
    const auto& pts = this->toolHandler->getShape();

    if (pts.empty()) {
        // The input sequence has been cancelled. This view should soon be deleted
        return;
    }

    const auto* stroke = toolHandler->getStroke();
    const auto& style = stroke->getLineStyle();
    if (style.getArrowStyle() || style.getRoughness() > 0 || style.hasRoundedEdges()) {
        auto preview = stroke->cloneStroke();
        preview->setPointVector(pts);
        StrokeView(preview.get()).draw(Context::createDefault(cr));
        return;
    }

    xoj::util::CairoSaveGuard saveGuard(cr);  // cairo_save

    cairo_t* effCr = this->prepareContext(cr);

    StrokeViewHelper::pathToCairo(effCr, pts);

    this->commitDrawing(cr);
}

bool ShapeToolView::isViewOf(const OverlayBase* overlay) const { return overlay == this->toolHandler; }

void ShapeToolView::on(ShapeToolView::FlagDirtyRegionRequest, const Range& rg) {
    maskWipeExtent = maskWipeExtent.unite(rg);
    this->parent->flagDirtyRegion(rg);
}

void ShapeToolView::deleteOn(ShapeToolView::FinalizationRequest, const Range& rg) {
    this->parent->drawAndDeleteToolView(this, rg);
}
