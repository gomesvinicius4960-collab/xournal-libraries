#include "SelectionProperties.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>

#include "control/Control.h"
#include "control/tools/EditSelection.h"
#include "gui/MainWindow.h"
#include "gui/XournalView.h"
#include "gui/dialog/StrokeProperties.h"
#include "gui/toolbarMenubar/model/CustomPalette.h"
#include "gui/toolbarMenubar/icon/ColorIcon.h"
#include "model/Stroke.h"
#include "model/StrokeStyle.h"
#include "util/Color.h"
#include "util/i18n.h"

namespace {
GtkWidget* addControl(GtkBox* box, const char* name, GtkWidget* widget) {
    auto* row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    auto* label = GTK_LABEL(gtk_label_new(name));
    gtk_widget_set_halign(GTK_WIDGET(label), GTK_ALIGN_START);
    gtk_label_set_xalign(label, 0);
    gtk_label_set_width_chars(label, 11);
    gtk_label_set_max_width_chars(label, 11);
    gtk_label_set_line_wrap(label, true);
    gtk_label_set_mnemonic_widget(label, widget);
    gtk_box_pack_start(row, GTK_WIDGET(label), false, true, 0);
    gtk_box_pack_start(row, widget, true, true, 0);
    gtk_box_pack_start(box, GTK_WIDGET(row), false, true, 0);
    return GTK_WIDGET(row);
}

auto makeCombo(GtkBox* box, const char* name, std::initializer_list<const char*> options) -> GtkComboBox* {
    auto* combo = GTK_COMBO_BOX_TEXT(gtk_combo_box_text_new());
    for (const auto* option: options) {
        gtk_combo_box_text_append_text(combo, option);
    }
    addControl(box, name, GTK_WIDGET(combo));
    return GTK_COMBO_BOX(combo);
}

const char* const PATTERNS[] = {"plain", "dash", "dot", "dashdot"};
constexpr double TEXTURES[] = {0, 1, 2};
}  // namespace

SelectionProperties::SelectionProperties(Control& control): control(control), panel(gtk_scrolled_window_new(nullptr, nullptr)) {
    gtk_widget_set_no_show_all(panel, true);
    gtk_widget_set_size_request(panel, 248, -1);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(panel), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    auto* box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 6));
    gtk_container_set_border_width(GTK_CONTAINER(box), 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(GTK_WIDGET(box)), "selection-properties");
    gtk_container_add(GTK_CONTAINER(panel), GTK_WIDGET(box));

    auto* title = gtk_label_new(_("Selection properties"));
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "heading");
    gtk_widget_set_halign(title, GTK_ALIGN_START);
    gtk_box_pack_start(box, title, false, false, 3);

    ink = GTK_COLOR_CHOOSER(gtk_color_button_new());
    addControl(box, _("Stroke color"), GTK_WIDGET(ink));
    quick = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
    gtk_box_pack_start(box, quick, false, false, 0);
    constexpr uint32_t colors[] = {0xff1e1e1e, 0xffe03131, 0xff2f9e44, 0xff1971c2, 0xfff08c00, 0xffa8a3ff};
    for (auto color: colors) {
        auto* swatch = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(swatch), "diagram-swatch");
        gtk_container_add(GTK_CONTAINER(swatch), ColorIcon::newGtkImage(Color(color), 18, false));
        g_object_set_data(G_OBJECT(swatch), "swatch-color", GUINT_TO_POINTER(color));
        g_signal_connect(swatch, "clicked", G_CALLBACK(+[](GtkButton* button, SelectionProperties* self) {
                             const Color color(GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(button), "swatch-color")));
                             const auto rgba = Util::argb_to_GdkRGBA(color);
                             gtk_color_chooser_set_rgba(self->ink, &rgba);
                             self->apply(GTK_WIDGET(self->ink));
                         }), this);
        gtk_box_pack_start(GTK_BOX(quick), swatch, true, true, 0);
    }
    fill = GTK_COLOR_CHOOSER(gtk_color_button_new());
    gtk_color_chooser_set_use_alpha(fill, true);
    fillRow = addControl(box, _("Stroke Background"), GTK_WIDGET(fill));
    auto presets = [box](GtkWidget* control, const char* name,
                         std::initializer_list<const char*> labels, GCallback clicked) {
        auto* row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5));
        gtk_box_pack_start(box, GTK_WIDGET(row), false, false, 0);
        int index = 0;
        for (const char* label: labels) {
            auto* button = gtk_button_new_with_label(label);
            gtk_widget_set_tooltip_text(button, name);
            g_object_set_data(G_OBJECT(button), "preset-index", GINT_TO_POINTER(index++));
            g_signal_connect_object(button, "clicked", clicked, G_OBJECT(control), G_CONNECT_DEFAULT);
            gtk_box_pack_start(row, button, true, true, 0);
        }
        return GTK_WIDGET(row);
    };
    width = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(.1, 512, .1));
    addControl(box, _("Width (pt)"), GTK_WIDGET(width));
    widths = presets(GTK_WIDGET(width), _("Width (pt)"), {"1", "2", "4"},
                     G_CALLBACK(+[](GtkButton* button, GtkSpinButton* spin) {
                         const int index = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "preset-index"));
                         gtk_spin_button_set_value(spin, 1 << index);
                     }));
    auto selectPreset = G_CALLBACK(+[](GtkButton* button, GtkComboBox* combo) {
        const int index = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "preset-index"));
        gtk_combo_box_set_active(combo, index);
    });
    pattern = makeCombo(box, _("Line pattern"),
                        {_("Solid line"), _("Dashed line"), _("Dotted line"), _("Dash-dot line"), _("Custom")});
    patterns = presets(GTK_WIDGET(pattern), _("Line pattern"), {"━━", "╍╍", "···", "━·━"}, selectPreset);
    texture = makeCombo(box, _("Stroke roughness"),
                        {_("Clean"), _("Hand-drawn"), _("Rough"), _("Custom")});
    textures = presets(GTK_WIDGET(texture), _("Stroke roughness"), {"0", "1", "2"}, selectPreset);
    corners = GTK_TOGGLE_BUTTON(gtk_check_button_new());
    cornersRow = addControl(box, _("Rounded corners"), GTK_WIDGET(corners));
    opacity = GTK_RANGE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1));
    gtk_scale_set_value_pos(GTK_SCALE(opacity), GTK_POS_RIGHT);
    gtk_widget_set_size_request(GTK_WIDGET(opacity), 105, -1);
    addControl(box, _("Opacity (%)"), GTK_WIDGET(opacity));

    arrows = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_box_pack_start(box, arrows, false, true, 0);
    auto* arrowBox = GTK_BOX(arrows);
    route = makeCombo(arrowBox, _("Route"), {_("Straight"), _("Curved"), _("Orthogonal")});
    const std::initializer_list<const char*> tips = {
            _("No tip"), _("Open arrow"), _("Filled triangle"), _("Outlined triangle"), _("Bar"),
            _("Filled circle"), _("Outlined circle"), _("Filled diamond"), _("Outlined diamond")};
    startTip = makeCombo(arrowBox, _("Start tip"), tips);
    endTip = makeCombo(arrowBox, _("End tip"), tips);

    advanced = gtk_button_new_with_label(_("Advanced properties…"));
    gtk_actionable_set_action_name(GTK_ACTIONABLE(advanced), "win.edit-stroke-properties");
    gtk_box_pack_start(box, advanced, false, true, 4);
    gtk_widget_show_all(GTK_WIDGET(box));
    setDiagramMode(false);

    g_signal_connect(panel, "key-press-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventKey* event, SelectionProperties* self) -> gboolean {
                         if (event->keyval != GDK_KEY_Escape) {
                             return false;
                         }
                         self->control.clearSelection();
                         gtk_widget_grab_focus(self->control.getWindow()->getXournal()->getWidget());
                         return true;
                     }), this);
    auto changed = +[](GtkWidget* widget, SelectionProperties* self) { self->apply(widget); };
    g_signal_connect(ink, "color-set", G_CALLBACK(changed), this);
    g_signal_connect(fill, "color-set", G_CALLBACK(changed), this);
    g_signal_connect(corners, "toggled", G_CALLBACK(changed), this);
    g_signal_connect(width, "value-changed", G_CALLBACK(changed), this);
    for (auto* combo: {pattern, texture, route, startTip, endTip}) {
        g_signal_connect(combo, "changed", G_CALLBACK(changed), this);
    }
    g_signal_connect(opacity, "value-changed", G_CALLBACK(changed), this);
    g_signal_connect(opacity, "button-press-event",
                     G_CALLBACK(+[](GtkWidget*, GdkEventButton* event, SelectionProperties* self) -> gboolean {
                         self->draggingOpacity = event->button == 1;
                         return false;
                     }), this);
    g_signal_connect(opacity, "button-release-event",
                           G_CALLBACK(+[](GtkWidget*, GdkEventButton*, SelectionProperties* self) -> gboolean {
                               if (self->draggingOpacity) {
                                   self->draggingOpacity = false;
                                   self->apply(GTK_WIDGET(self->opacity));
                               }
                               return false;
                           }), this);
}

void SelectionProperties::setDiagramMode(bool enabled) {
    for (auto* row: {quick, widths, patterns, textures}) {
        gtk_widget_set_visible(row, enabled);
    }
}

void SelectionProperties::update(const EditSelection* selection) {
    const Stroke* stroke = nullptr;
    if (selection) {
        const auto elements = selection->getElementsView();
        if (elements.size() == 1) {
            stroke = dynamic_cast<const Stroke*>(*elements.begin());
        }
    }
    if (!stroke) {
        if (!applying) {
            gtk_widget_hide(panel);
        }
        return;
    }

    refreshing = true;
    if (!paletteReady) {
        xoj::colors::addPaletteSwatches(ink, control.getPalette());
        paletteReady = true;
    }
    const auto& style = stroke->getLineStyle();
    const auto color = Util::argb_to_GdkRGBA(stroke->getColor());
    gtk_color_chooser_set_rgba(ink, &color);
    const auto background = Util::argb_to_GdkRGBA(style.getBackground().value_or(Color(0)));
    gtk_color_chooser_set_rgba(fill, &background);
    gtk_toggle_button_set_active(corners, style.hasRoundedEdges());
    const auto& vertices = stroke->getPointVector();
    const bool closed = vertices.size() >= 4 && vertices.front().equalsPos(vertices.back()) && !style.getBucketStyle();
    gtk_widget_set_visible(fillRow, closed);
    gtk_widget_set_visible(cornersRow, closed);
    gtk_spin_button_set_value(width, stroke->getWidth());
    const bool editableWidth = !style.getBucketStyle() && stroke->getWidth() > 0;
    gtk_widget_set_sensitive(GTK_WIDGET(width), editableWidth);
    gtk_widget_set_sensitive(widths, editableWidth);
    const auto matched = std::find_if(std::begin(PATTERNS), std::end(PATTERNS), [&style](const char* preset) {
        const auto patternStyle = StrokeStyle::parseStyle(preset);
        return std::ranges::equal(patternStyle.getDashes(), style.getDashes());
    });
    gtk_combo_box_set_active(pattern, static_cast<int>(matched - std::begin(PATTERNS)));
    const auto matchedTexture = std::find(std::begin(TEXTURES), std::end(TEXTURES), style.getRoughness());
    gtk_combo_box_set_active(texture, static_cast<int>(matchedTexture - std::begin(TEXTURES)));
    gtk_range_set_value(opacity, style.getOpacity() * 100);
    const auto& arrow = style.getArrowStyle();
    gtk_widget_set_visible(arrows, arrow.has_value());
    if (arrow) {
        gtk_combo_box_set_active(route, arrow->route);
        gtk_combo_box_set_active(startTip, arrow->start);
        gtk_combo_box_set_active(endTip, arrow->end);
    }
    gtk_widget_show(panel);
    refreshing = false;
}

void SelectionProperties::apply(GtkWidget* changed) {
    if (refreshing || draggingOpacity) {
        return;
    }
    GdkRGBA selected;
    GdkRGBA background;
    gtk_color_chooser_get_rgba(fill, &background);
    gtk_color_chooser_get_rgba(ink, &selected);
    const auto color = Util::GdkRGBA_to_rgb(selected);
    const double thickness = gtk_spin_button_get_value(width);
    const int dash = gtk_combo_box_get_active(pattern);
    const int rough = gtk_combo_box_get_active(texture);
    const double alpha = gtk_range_get_value(opacity) / 100;
    const auto kind = static_cast<ArrowStyle::Route>(gtk_combo_box_get_active(route));
    const auto start = static_cast<ArrowStyle::Tip>(gtk_combo_box_get_active(startTip));
    const auto end = static_cast<ArrowStyle::Tip>(gtk_combo_box_get_active(endTip));
    applying = true;
    control.updateSelectedStroke([&](xoj::stroke::Properties& properties) {
        if (changed == GTK_WIDGET(ink)) {
            xoj::colors::rememberEditedColor(color, control.getPalette());
            properties.color = color;
            if (properties.style.getBucketStyle() && properties.style.getBackground()) {
                properties.style.setBackground(color);
            }
        }
        if (changed == GTK_WIDGET(fill)) {
            auto value = Util::GdkRGBA_to_argb(background);
            properties.style.setBackground(value);
        }
        if (changed == GTK_WIDGET(corners)) {
            properties.style.setRoundedEdges(gtk_toggle_button_get_active(corners));
        }
        if (changed == GTK_WIDGET(width) && !properties.style.getBucketStyle() && properties.width > 0) {
            properties.width = thickness;
        }
        if (changed == GTK_WIDGET(pattern) && dash >= 0 && dash < static_cast<int>(std::size(PATTERNS))) {
            auto pattern = StrokeStyle::parseStyle(PATTERNS[dash]);
            properties.style.setDashes(std::vector<double>(pattern.getDashes()));
        }
        if (changed == GTK_WIDGET(texture) && rough >= 0 && rough < static_cast<int>(std::size(TEXTURES))) {
            properties.style.setRoughness(TEXTURES[rough], properties.style.getRoughnessSpacing());
        }
        if (changed == GTK_WIDGET(opacity)) {
            properties.style.setOpacity(alpha);
        }
        if (const auto& arrow = properties.style.getArrowStyle();
            arrow && (changed == GTK_WIDGET(route) || changed == GTK_WIDGET(startTip) || changed == GTK_WIDGET(endTip))) {
            if (kind != arrow->route && properties.points.size() >= 2) {
                const auto a = properties.points.front();
                const auto b = properties.points.back();
                properties.points = xoj::arrow::route(a, b, kind, std::abs(b.x - a.x) >= std::abs(b.y - a.y));
            }
            properties.style.setArrowStyle(ArrowStyle{kind, start, end});
        }
    });
    applying = false;
    if (!control.getWindow()->getXournal()->getSelection()) {
        gtk_widget_hide(panel);
    }
}
