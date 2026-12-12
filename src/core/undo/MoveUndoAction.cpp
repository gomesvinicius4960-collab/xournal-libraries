#include "MoveUndoAction.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <string_view>
#include <unordered_set>

#include "model/Stroke.h"

#include <memory>  // for allocator, operator!=, __shared_ptr_access
#include <utility>

#include "control/Control.h"
#include "model/Document.h"
#include "model/Element.h"    // for Element
#include "model/Layer.h"      // for Layer
#include "model/PageRef.h"    // for PageRef
#include "model/XojPage.h"    // for XojPage
#include "undo/UndoAction.h"  // for UndoAction
#include "util/i18n.h"        // for _

MoveUndoAction::MoveUndoAction(Layer* sourceLayer, const PageRef& sourcePage, std::vector<Element*> selected, double mx,
                               double my, Layer* targetLayer, PageRef targetPage):
        UndoAction("MoveUndoAction"),
        elements(std::move(selected)),
        sourceLayer(sourceLayer),
        text(_("Move")),
        dx(mx),
        dy(my) {
    this->page = sourcePage;

    if (this->page != targetPage) {
        this->targetPage = std::move(targetPage);
        this->targetLayer = targetLayer;
    }
}

MoveUndoAction::~MoveUndoAction() = default;

void MoveUndoAction::updateBoundArrows(Document* document) {
    if (this->targetPage || !sourceLayer) {
        return;
    }
    std::unordered_set<std::string_view> movedIds;
    for (const auto* element: elements) {
        if (!element->getObjectLinks().id.empty()) {
            movedIds.insert(element->getObjectLinks().id);
        }
    }
    if (movedIds.empty()) {
        return;
    }

    {
        std::lock_guard lock(*document);
        for (const auto& element: sourceLayer->getElements()) {
            auto* arrow = dynamic_cast<Stroke*>(element.get());
            if (!arrow) {
                continue;
            }
            const auto& links = arrow->getObjectLinks();
            const bool moveStart = movedIds.contains(links.start);
            const bool moveEnd = movedIds.contains(links.end);
            const auto& before = arrow->getPointVector();
            if ((!moveStart && !moveEnd) || before.size() < links.startPoints + links.endPoints) {
                continue;
            }

            auto after = before;
            const size_t start = 0;
            const size_t end = before.size() - 1;
            const size_t startNeighbor = links.startPoints;
            const size_t endNeighbor = before.size() - 1 - links.endPoints;
            after[start].x += moveStart ? dx : 0;
            after[start].y += moveStart ? dy : 0;
            after[end].x += moveEnd ? dx : 0;
            after[end].y += moveEnd ? dy : 0;

            if (const auto& style = arrow->getLineStyle().getArrowStyle()) {
                if (style->route == ArrowStyle::Orthogonal) {
                    const bool horizontal = std::abs(before[1].x - before[0].x) >=
                                            std::abs(before[1].y - before[0].y);
                    const auto& beforeEnd = before[before.size() - 2];
                    const bool horizontalLast = std::abs(before.back().x - beforeEnd.x) >=
                                                std::abs(before.back().y - beforeEnd.y);
                    after = xoj::arrow::route(after.front(), after.back(), style->route, horizontal, {},
                                              horizontalLast);
                } else {
                    for (size_t i = 1; i + 1 < after.size(); ++i) {
                        const double fraction = double(i) / (after.size() - 1);
                        const double ratio = (moveStart ? 1 - fraction : 0) + (moveEnd ? fraction : 0);
                        after[i].x += dx * ratio;
                        after[i].y += dy * ratio;
                    }
                }
                arrowChanges.push_back({arrow, before, std::move(after)});
                arrow->setPointVector(arrowChanges.back().after);
                continue;
            }

            auto updateHead = [&](size_t tip, size_t neighbor, size_t count, bool isStart) {
                const double oldAngle = std::atan2(before[tip].y - before[neighbor].y,
                                                   before[tip].x - before[neighbor].x);
                const double newAngle = std::atan2(after[tip].y - after[neighbor].y,
                                                   after[tip].x - after[neighbor].x);
                const double angle = newAngle - oldAngle;
                const auto center = after[tip];
                for (size_t i = 1; i < count; ++i) {
                    const size_t index = isStart ? tip + i : tip - i;
                    const double x = before[index].x - before[tip].x;
                    const double y = before[index].y - before[tip].y;
                    after[index].x = center.x + x * std::cos(angle) - y * std::sin(angle);
                    after[index].y = center.y + x * std::sin(angle) + y * std::cos(angle);
                }
            };

            if (startNeighbor > endNeighbor) {
                // A two-point shaft uses its opposite tip as each head's neighbor.
                updateHead(start, end, links.startPoints, true);
                updateHead(end, start, links.endPoints, false);
            } else {
                updateHead(start, startNeighbor, links.startPoints, true);
                updateHead(end, endNeighbor, links.endPoints, false);
            }
            arrowChanges.push_back({arrow, before, std::move(after)});
            arrow->setPointVector(arrowChanges.back().after);
        }
    }
    if (!arrowChanges.empty()) {
        repaint();
    }
}

void MoveUndoAction::move() {
    for (const auto& change: arrowChanges) {
        change.arrow->setPointVector(this->undone ? change.after : change.before);
    }
    if (this->undone) {
        for (Element* e: this->elements) { e->move(dx, dy); }
    } else {
        for (Element* e: this->elements) { e->move(-dx, -dy); }
    }
}

auto MoveUndoAction::undo(Control* control) -> bool {
    Document* doc = control->getDocument();
    doc->lock();
    if (this->sourceLayer != this->targetLayer && this->targetLayer != nullptr) {
        switchLayer(&this->elements, this->targetLayer, this->sourceLayer);
    }

    move();
    doc->unlock();
    repaint();
    this->undone = true;

    return true;
}

auto MoveUndoAction::redo(Control* control) -> bool {
    Document* doc = control->getDocument();
    doc->lock();
    if (this->sourceLayer != this->targetLayer && this->targetLayer != nullptr) {
        switchLayer(&this->elements, this->sourceLayer, this->targetLayer);
    }

    move();
    doc->unlock();
    repaint();
    this->undone = false;

    return true;
}

void MoveUndoAction::switchLayer(std::vector<Element*>* entries, Layer* oldLayer, Layer* newLayer) {
    for (Element* e: this->elements) {
        newLayer->addElement(oldLayer->removeElement(e).e);
    }
}

void MoveUndoAction::repaint() {
    if (this->elements.empty()) {
        return;
    }

    this->page->firePageChanged();

    if (this->targetPage) {
        this->targetPage->firePageChanged();
    }
}

auto MoveUndoAction::getPages() -> std::vector<PageRef> {
    std::vector<PageRef> pages;
    pages.push_back(this->page);
    pages.push_back(this->targetPage);
    return pages;
}

auto MoveUndoAction::getText() -> std::string { return text; }
