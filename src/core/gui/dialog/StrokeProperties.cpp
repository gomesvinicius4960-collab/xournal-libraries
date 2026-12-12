#include "StrokeProperties.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <sstream>

#include "gui/toolbarMenubar/model/CustomPalette.h"
#include "model/StrokeStyle.h"
#include "util/Color.h"
#include "util/i18n.h"
#include "util/serdesstream.h"

namespace {
using xoj::stroke::Properties;

GtkGrid* addSection(GtkBox* box, const char* label) {
    auto* frame = gtk_frame_new(label);
    auto* grid = GTK_GRID(gtk_grid_new());
    gtk_grid_set_column_spacing(grid, 20);
    gtk_grid_set_row_spacing(grid, 7);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 12);
    gtk_container_add(GTK_CONTAINER(frame), GTK_WIDGET(grid));
    gtk_box_pack_start(box, frame, false, false, 0);
    return grid;
}

void attach(GtkGrid* grid, int row, const char* label, GtkWidget* widget) {
    auto* text = gtk_label_new(label);
    gtk_widget_set_halign(text, GTK_ALIGN_START);
    gtk_label_set_mnemonic_widget(GTK_LABEL(text), widget);
    gtk_widget_set_hexpand(widget, true);
    gtk_grid_attach(grid, text, 0, row, 1, 1);
    gtk_grid_attach(grid, widget, 1, row, 1, 1);
}

GtkSpinButton* addNumber(GtkGrid* grid, int row, const char* label, double min, double max, double step,
                         double value) {
    auto* spin = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(min, max, step));
    gtk_spin_button_set_value(spin, value);
    attach(grid, row, label, GTK_WIDGET(spin));
    return spin;
}

GtkComboBox* addChoice(GtkGrid* grid, int row, const char* label, std::initializer_list<const char*> values, int current) {
    auto* combo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    for (auto value: values) {
        gtk_combo_box_text_append_text(combo, value);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), current);
    attach(grid, row, label, GTK_WIDGET(combo));
    return GTK_COMBO_BOX(combo);
}

std::string coordinates(const Point& point) {
    auto stream = serdes_stream<std::ostringstream>();
    stream << point.x << ' ' << point.y;
    return stream.str();
}

std::optional<std::vector<Point>> parsePoints(const char* text) {
    auto stream = serdes_stream<std::istringstream>(std::string(text));
    std::vector<Point> points;
    while (stream >> std::ws && !stream.eof()) {
        double x, y;
        if (!(stream >> x >> y) || !std::isfinite(x) || !std::isfinite(y) || std::abs(x) > 1e7 ||
            std::abs(y) > 1e7 || points.size() >= 100) {
            return std::nullopt;
        }
        points.emplace_back(x, y);
    }
    return points;
}
std::vector<Point> controlPoints(const std::vector<Point>& path, ArrowStyle::Route kind) {
    if (kind == ArrowStyle::Straight || path.size() <= 2) {
        return path;
    }
    // A rounded bend stores its entry, eight quadratic samples and its exit
    // as the last sample. The midpoint recovers the original control point.
    std::vector<Point> controls{path.front()};
    if ((path.size() - 2) % 9 == 0) {
        for (size_t i = 1; i + 8 < path.size(); i += 9) {
            const auto a = path[i];
            const auto m = path[i + 4];
            const auto b = path[i + 8];
            controls.emplace_back(2 * m.x - (a.x + b.x) / 2, 2 * m.y - (a.y + b.y) / 2);
        }
    }
    controls.push_back(path.back());
    return controls;
}

std::vector<Point> reroute(const std::vector<Point>& controls, ArrowStyle::Route kind,
                           const std::vector<Point>& original, ArrowStyle::Route originalRoute) {
    const auto a = controls.front();
    const auto b = controls.back();
    const std::vector<Point> bends(controls.begin() + 1, controls.end() - 1);
    if (kind == ArrowStyle::Orthogonal && originalRoute == kind && original.size() >= 2) {
        const auto horizontal = [](const Point& p, const Point& q) {
            return std::abs(p.x - q.x) >= std::abs(p.y - q.y);
        };
        return xoj::arrow::route(a, b, kind, horizontal(original[0], original[1]), bends,
                                 horizontal(original.back(), original[original.size() - 2]));
    }
    return xoj::arrow::route(a, b, kind, std::abs(b.x - a.x) >= std::abs(b.y - a.y), bends);
}

struct PointEditor {
    GtkEntry* entry;
    GtkComboBox* route;
    GtkWidget* canvas;
    std::vector<Point> original;
    ArrowStyle::Route originalRoute;
    std::string originalText;
    double left, top, scale;
    std::optional<size_t> grabbed;

    Point fromScreen(double x, double y) const {
        return {left + x / scale, top + y / scale};
    }

    void write(const std::vector<Point>& points) const {
        std::string text;
        for (const auto& point: points) {
            if (!text.empty()) {
                text += "  ";
            }
            text += coordinates(point);
        }
        gtk_entry_set_text(entry, text.c_str());
    }
};

void addPointEditor(GtkGrid* grid, PointEditor& editor) {
    auto* canvas = editor.canvas;
    gtk_widget_set_size_request(canvas, 320, 124);
    gtk_grid_attach(grid, canvas, 0, 4, 2, 1);
    gtk_widget_add_events(canvas, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK);
    gtk_widget_set_tooltip_text(canvas, _("Drag a point. Double-click to add a bend or right-click a bend to remove it."));
    g_signal_connect(editor.entry, "changed", G_CALLBACK(+[](GtkEntry*, PointEditor* editor) {
                         gtk_widget_queue_draw(editor->canvas);
                     }), &editor);
    g_signal_connect(editor.route, "changed", G_CALLBACK(+[](GtkComboBox*, PointEditor* editor) {
                         gtk_widget_queue_draw(editor->canvas);
                     }), &editor);
    g_signal_connect(canvas, "draw", G_CALLBACK(+[](GtkWidget* widget, cairo_t* cr, PointEditor* editor) -> gboolean {
                         const int width = gtk_widget_get_allocated_width(widget);
                         const int height = gtk_widget_get_allocated_height(widget);
                         auto* context = gtk_widget_get_style_context(widget);
                         gtk_render_background(context, cr, 0, 0, width, height);
                         gtk_render_frame(context, cr, 0, 0, width, height);
                         auto points = parsePoints(gtk_entry_get_text(editor->entry));
                         if (!points || points->size() < 2) {
                             return false;
                         }
                         const auto kind = static_cast<ArrowStyle::Route>(gtk_combo_box_get_active(editor->route));
                         auto path = editor->originalText == gtk_entry_get_text(editor->entry) &&
                                                     kind == editor->originalRoute &&
                                                     !editor->original.empty()
                                             ? editor->original
                                             : reroute(*points, kind, editor->original, editor->originalRoute);
                         cairo_set_source_rgb(cr, .22, .43, .79);
                         cairo_set_line_width(cr, 2);
                         cairo_move_to(cr, (path.front().x - editor->left) * editor->scale,
                                       (path.front().y - editor->top) * editor->scale);
                         for (const auto& point: path) {
                             cairo_line_to(cr, (point.x - editor->left) * editor->scale,
                                           (point.y - editor->top) * editor->scale);
                         }
                         cairo_stroke(cr);
                         for (const auto& point: *points) {
                             cairo_arc(cr, (point.x - editor->left) * editor->scale,
                                       (point.y - editor->top) * editor->scale, 5, 0, 6.2831853);
                             cairo_fill(cr);
                         }
                         return false;
                     }), &editor);
    g_signal_connect(canvas, "button-press-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventButton* event, PointEditor* editor) -> gboolean {
                         if (event->button != 1 && event->button != 3) {
                             return false;
                         }
                         auto points = parsePoints(gtk_entry_get_text(editor->entry));
                         if (!points || points->size() < 2) {
                             return false;
                         }
                         const auto click = editor->fromScreen(event->x, event->y);
                         for (size_t i = 0; i < points->size(); ++i) {
                             if (click.lineLengthTo((*points)[i]) * editor->scale <= 10) {
                                 if (event->button == 3) {
                                     if (i != 0 && i + 1 != points->size()) {
                                         points->erase(points->begin() + static_cast<std::ptrdiff_t>(i));
                                         editor->write(*points);
                                     }
                                 } else {
                                     editor->grabbed = i;
                                 }
                                 return true;
                             }
                         }
                         if (event->button == 1 && event->type == GDK_2BUTTON_PRESS && points->size() < 100) {
                             size_t insert = 1;
                             double closest = std::numeric_limits<double>::infinity();
                             for (size_t i = 1; i < points->size(); ++i) {
                                 const auto a = (*points)[i - 1];
                                 const auto b = (*points)[i];
                                 const double dx = b.x - a.x;
                                 const double dy = b.y - a.y;
                                 const double squared = dx * dx + dy * dy;
                                 const double t = squared > 0 ? std::clamp(((click.x - a.x) * dx +
                                                                             (click.y - a.y) * dy) / squared,
                                                                            0.0, 1.0) : 0.0;
                                 const double distance = click.lineLengthTo(Point(a.x + t * dx, a.y + t * dy));
                                 if (distance < closest) {
                                     closest = distance;
                                     insert = i;
                                 }
                             }
                             points->insert(points->begin() + static_cast<std::ptrdiff_t>(insert), click);
                             editor->write(*points);
                             return true;
                         }
                         return false;
                     }), &editor);
    g_signal_connect(canvas, "motion-notify-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventMotion* event, PointEditor* editor) -> gboolean {
                         if (!editor->grabbed) {
                             return false;
                         }
                         auto points = parsePoints(gtk_entry_get_text(editor->entry));
                         if (!points || *editor->grabbed >= points->size()) {
                             return false;
                         }
                         (*points)[*editor->grabbed] = editor->fromScreen(event->x, event->y);
                         editor->write(*points);
                         return true;
                     }), &editor);
    g_signal_connect(canvas, "button-release-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventButton*, PointEditor* editor) -> gboolean {
                         editor->grabbed.reset();
                         return false;
                     }), &editor);
}
}  // namespace

auto xoj::stroke::editProperties(GtkWindow* parent, const Palette& palette, Properties initial) -> std::optional<Properties> {
    auto* dialog = GTK_DIALOG(gtk_dialog_new_with_buttons(_("Stroke and arrow properties"), parent, GTK_DIALOG_MODAL,
                                                         _("_Cancel"), GTK_RESPONSE_CANCEL,
                                                         _("_Apply"), GTK_RESPONSE_ACCEPT, nullptr));
    auto* box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 12));
    gtk_container_set_border_width(GTK_CONTAINER(box), 12);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(dialog)), GTK_WIDGET(box), true, true, 0);

    auto* sections = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12));
    gtk_box_pack_start(box, GTK_WIDGET(sections), true, true, 0);
    auto* stroke = addSection(sections, _("Stroke appearance"));
    const auto rgba = Util::argb_to_GdkRGBA(initial.color);
    auto* color = GTK_COLOR_CHOOSER(gtk_color_button_new_with_rgba(&rgba));
    xoj::colors::addPaletteSwatches(color, palette);
    attach(stroke, 0, _("Stroke color"), GTK_WIDGET(color));
    auto* width = addNumber(stroke, 1, _("Width (pt)"), 0, 512, .1, initial.width);
    gtk_widget_set_sensitive(GTK_WIDGET(width), !initial.points.empty());
    auto* pattern = gtk_combo_box_text_new_with_entry();
    const std::pair<const char*, const char*> presets[] = {
            {"plain", _("Solid line")}, {"dash", _("Dashed line")}, {"dot", _("Dotted line")},
            {"dashdot", _("Dash-dot line")}, {"longdash", _("Long dash")}, {"dashdotdot", _("Dash-dot-dot line")}};
    for (const auto& [id, label]: presets) {
        gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(pattern), id, label);
    }
    auto* patternText = GTK_ENTRY(gtk_bin_get_child(GTK_BIN(pattern)));
    auto patternValue = StrokeStyle::formatStyle(initial.style);
    if (patternValue.starts_with("cust: ")) {
        patternValue.erase(0, 6);
    }
    if (!gtk_combo_box_set_active_id(GTK_COMBO_BOX(pattern), patternValue.c_str())) {
        gtk_entry_set_text(patternText, patternValue.c_str());
    }
    gtk_widget_set_tooltip_text(GTK_WIDGET(patternText), _("Example: dash, dot, longdash, or 6 3 1 3"));
    attach(stroke, 2, _("Line pattern"), pattern);
    auto* texture = addNumber(stroke, 3, _("Stroke roughness"), 0, 4, .25, initial.style.getRoughness());
    auto* spacing = addNumber(stroke, 4, _("Texture spacing (pt)"), 4, 50, .5, initial.style.getRoughnessSpacing());
    auto* opacity = addNumber(stroke, 5, _("Opacity (%)"), 0, 100, 1, initial.style.getOpacity() * 100);

    GtkComboBox* route = nullptr;
    GtkComboBox* start = nullptr;
    GtkComboBox* end = nullptr;
    GtkEntry* points = nullptr;
    std::string originalCoordinates;
    std::optional<PointEditor> editor;
    GtkToggleButton* rounded = nullptr;
    const auto arrow = initial.style.getArrowStyle();
    if (arrow) {
        auto* geometry = addSection(sections, _("Arrow geometry"));
        route = addChoice(geometry, 0, _("Route"), {_("Straight"), _("Curved"), _("Orthogonal")}, arrow->route);
        const std::initializer_list<const char*> tips = {
                _("No tip"), _("Open arrow"), _("Filled triangle"), _("Outlined triangle"), _("Bar"),
                _("Filled circle"), _("Outlined circle"), _("Filled diamond"), _("Outlined diamond")};
        start = addChoice(geometry, 1, _("Start tip"), tips, arrow->start);
        end = addChoice(geometry, 2, _("End tip"), tips, arrow->end);
        if (initial.points.size() >= 2) {
            auto controls = controlPoints(initial.points, arrow->route);
            if (controls.size() > 100) {
                controls = {controls.front(), controls.back()};
            }
            for (const auto& point: controls) {
                if (!originalCoordinates.empty()) {
                    originalCoordinates += "  ";
                }
                originalCoordinates += coordinates(point);
            }
            points = GTK_ENTRY(gtk_entry_new());
            gtk_entry_set_text(points, originalCoordinates.c_str());
            gtk_entry_set_placeholder_text(points, _("Start, optional bends, end (x y pairs)"));
            gtk_widget_set_tooltip_text(GTK_WIDGET(points), _("Coordinates in points. Enter x y for each point in order."));
            attach(geometry, 3, _("Points (x y)"), GTK_WIDGET(points));
            const auto [minX, maxX] = std::minmax_element(initial.points.begin(), initial.points.end(),
                                                          [](const Point& a, const Point& b) { return a.x < b.x; });
            const auto [minY, maxY] = std::minmax_element(initial.points.begin(), initial.points.end(),
                                                          [](const Point& a, const Point& b) { return a.y < b.y; });
            const double scale = std::min(290 / std::max(1.0, maxX->x - minX->x),
                                          90 / std::max(1.0, maxY->y - minY->y));
            const double left = (minX->x + maxX->x) / 2 - 160 / scale;
            const double top = (minY->y + maxY->y) / 2 - 62 / scale;
            editor.emplace(PointEditor{points, route, gtk_drawing_area_new(), initial.points, arrow->route,
                                       originalCoordinates, left, top, scale, {}});
            addPointEditor(geometry, *editor);
        }
    } else {
        rounded = GTK_TOGGLE_BUTTON(gtk_check_button_new());
        gtk_toggle_button_set_active(rounded, initial.style.hasRoundedEdges());
        attach(stroke, 6, _("Rounded corners"), GTK_WIDGET(rounded));
    }

    auto* error = gtk_label_new("");
    gtk_widget_set_halign(error, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(error), "error");
    gtk_box_pack_start(box, error, false, false, 0);
    gtk_widget_show_all(GTK_WIDGET(box));
    gtk_widget_hide(error);
    gtk_dialog_set_default_response(dialog, GTK_RESPONSE_ACCEPT);

    std::optional<Properties> result;
    while (gtk_dialog_run(dialog) == GTK_RESPONSE_ACCEPT) {
        auto updated = initial;
        const auto* selectedPattern = gtk_combo_box_get_active_id(GTK_COMBO_BOX(pattern));
        const std::string input = selectedPattern ? selectedPattern : gtk_entry_get_text(patternText);
        auto dashes = StrokeStyle::parseStyle(input);
        if (!dashes.hasDashes() && input != "plain") {
            dashes = StrokeStyle::parseStyle("cust: " + input);
            if (!dashes.hasDashes()) {
                gtk_label_set_text(GTK_LABEL(error), _("Invalid line pattern."));
                gtk_widget_show(error);
                continue;
            }
        }
        updated.style.setDashes(std::vector<double>(dashes.getDashes()));
        updated.style.setRoughness(gtk_spin_button_get_value(texture), gtk_spin_button_get_value(spacing));
        updated.style.setOpacity(gtk_spin_button_get_value(opacity) / 100);
        updated.width = gtk_spin_button_get_value(width);
        if (rounded) {
            updated.style.setRoundedEdges(gtk_toggle_button_get_active(rounded));
        }
        GdkRGBA selected;
        gtk_color_chooser_get_rgba(color, &selected);
        updated.color = Util::GdkRGBA_to_rgb(selected);
        if (arrow) {
            const auto kind = static_cast<ArrowStyle::Route>(gtk_combo_box_get_active(route));
            updated.style.setArrowStyle(ArrowStyle{kind, static_cast<ArrowStyle::Tip>(gtk_combo_box_get_active(start)),
                                                   static_cast<ArrowStyle::Tip>(gtk_combo_box_get_active(end))});
            if (points && (kind != arrow->route || gtk_entry_get_text(points) != originalCoordinates)) {
                auto coordinates = parsePoints(gtk_entry_get_text(points));
                if (!coordinates || coordinates->size() < 2 ||
                    coordinates->front().equalsPos(coordinates->back())) {
                    gtk_label_set_text(GTK_LABEL(error), _("Enter at least two distinct points as x y pairs."));
                    gtk_widget_show(error);
                    continue;
                }
                updated.points = reroute(*coordinates, kind, initial.points, arrow->route);
            }
        }
        result = std::move(updated);
        break;
    }
    gtk_widget_destroy(GTK_WIDGET(dialog));
    return result;
}
