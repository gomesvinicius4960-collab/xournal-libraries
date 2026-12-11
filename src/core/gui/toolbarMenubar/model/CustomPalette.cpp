#include "CustomPalette.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gui/toolbarMenubar/icon/ColorIcon.h"
#include "util/PathUtil.h"
#include "util/i18n.h"
#include "util/raii/GObjectSPtr.h"

#include "ColorPalette.h"

namespace {
constexpr auto COUNTS = "uses";
constexpr auto LAST_USED = "last-used";
constexpr int FEATURED_SIZE = 10;
constexpr int SWATCH_COLUMNS = 7;

using KeyFile = std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)>;

std::string hexColor(Color color) {
    std::array<char, 8> buffer{};
    std::snprintf(buffer.data(), buffer.size(), "#%06X", unsigned(uint32_t(color) & 0xffffff));
    return buffer.data();
}

std::optional<Color> readHex(std::string_view input) {
    if (input.starts_with('#')) {
        input.remove_prefix(1);
    }
    if (input.size() != 6) {
        return std::nullopt;
    }
    uint32_t value{};
    const auto [end, error] = std::from_chars(input.data(), input.data() + input.size(), value, 16);
    if (error != std::errc{} || end != input.data() + input.size()) {
        return std::nullopt;
    }
    return Color(0xff000000 | value);
}

KeyFile loadHistory(const char* path) {
    KeyFile file(g_key_file_new(), &g_key_file_unref);
    g_key_file_load_from_file(file.get(), path, G_KEY_FILE_NONE, nullptr);
    return file;
}

std::vector<Color> featuredColors() {
    const auto path = Util::toGFilename(Util::getConfigFolder() / "custom-colors.ini");
    const auto history = loadHistory(path.c_str());
    std::unique_ptr<gchar*, decltype(&g_strfreev)> keys(g_key_file_get_keys(history.get(), COUNTS, nullptr, nullptr),
                                                       &g_strfreev);
    struct Entry {
        Color color;
        guint64 count;
        gint64 lastUsed;
    };
    std::vector<Entry> entries;
    for (auto key = keys.get(); key && *key; ++key) {
        if (auto color = readHex(*key)) {
            const auto count = g_key_file_get_uint64(history.get(), COUNTS, *key, nullptr);
            if (count) {
                entries.push_back({*color, count, g_key_file_get_int64(history.get(), LAST_USED, *key, nullptr)});
            }
        }
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        if (a.count != b.count) {
            return a.count > b.count;
        }
        if (a.lastUsed != b.lastUsed) {
            return a.lastUsed > b.lastUsed;
        }
        return a.color < b.color;
    });
    std::vector<Color> colors;
    for (const auto& entry: entries) {
        if (colors.size() == FEATURED_SIZE) {
            break;
        }
        colors.push_back(entry.color);
    }
    return colors;
}

struct Selection {
    GtkDialog* dialog;
    std::optional<Color> color;
};

GtkWidget* makeSwatch(Color color, const std::string& name, Selection& choice, GtkCssProvider* css) {
    auto* button = gtk_button_new();
    gtk_container_add(GTK_CONTAINER(button), ColorIcon::newGtkImage(color, 27, false));
    auto* context = gtk_widget_get_style_context(button);
    gtk_style_context_add_class(context, "xopp-swatch");
    gtk_style_context_add_provider(context, GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    const auto label = name.empty() ? hexColor(color) : name + " · " + hexColor(color);
    gtk_widget_set_tooltip_text(button, label.c_str());
    atk_object_set_name(gtk_widget_get_accessible(button), label.c_str());
    g_object_set_data(G_OBJECT(button), "xopp-rgb", GUINT_TO_POINTER(uint32_t(color)));
    g_signal_connect(button, "clicked", G_CALLBACK(+[](GtkWidget* widget, gpointer data) {
                         auto& selection = *static_cast<Selection*>(data);
                         selection.color = Color(GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(widget), "xopp-rgb")));
                         gtk_dialog_response(selection.dialog, GTK_RESPONSE_OK);
                     }),
                     &choice);
    return button;
}

GtkBox* panel(GtkBox* parent, const char* title, GtkCssProvider* css) {
    auto* box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 8));
    auto* context = gtk_widget_get_style_context(GTK_WIDGET(box));
    gtk_style_context_add_class(context, "xopp-color-panel");
    gtk_style_context_add_provider(context, GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    auto* label = gtk_label_new(title);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "heading");
    gtk_box_pack_start(box, label, false, false, 0);
    gtk_box_pack_start(parent, GTK_WIDGET(box), false, false, 0);
    return box;
}
}  // namespace

void xoj::colors::recordCustomColor(Color color, bool registerColor) {
    const auto path = Util::toGFilename(Util::getConfigFolder() / "custom-colors.ini");
    auto history = loadHistory(path.c_str());
    const auto key = hexColor(color).substr(1);
    const bool known = g_key_file_has_key(history.get(), COUNTS, key.c_str(), nullptr);
    if (registerColor == known) {
        return;
    }
    if (registerColor) {
        g_key_file_set_uint64(history.get(), COUNTS, key.c_str(), 0);
    } else {
        const auto count = g_key_file_get_uint64(history.get(), COUNTS, key.c_str(), nullptr);
        g_key_file_set_uint64(history.get(), COUNTS, key.c_str(), count == G_MAXUINT64 ? count : count + 1);
        g_key_file_set_int64(history.get(), LAST_USED, key.c_str(), g_get_real_time());
    }
    (void)Util::getConfigSubfolder("");
    if (!g_key_file_save_to_file(history.get(), path.c_str(), nullptr)) {
        g_warning("Could not save the custom color history");
    }
}

void xoj::colors::rememberEditedColor(Color color, const Palette& palette) {
    const auto rgb = uint32_t(color) & 0xffffff;
    for (size_t i = 0; i < palette.size(); ++i) {
        if ((uint32_t(palette.getColorAt(i).getColor()) & 0xffffff) == rgb) {
            recordCustomColor(color);
            return;
        }
    }
    recordCustomColor(color, true);
    recordCustomColor(color);
}

void xoj::colors::addPaletteSwatches(GtkColorChooser* chooser, const Palette& palette) {
    std::vector<GdkRGBA> favorites;
    for (const auto& color: featuredColors()) {
        favorites.push_back(Util::argb_to_GdkRGBA(color));
    }
    if (!favorites.empty()) {
        gtk_color_chooser_add_palette(chooser, GTK_ORIENTATION_HORIZONTAL, FEATURED_SIZE,
                                      static_cast<int>(favorites.size()), favorites.data());
    }

    std::vector<GdkRGBA> colors;
    for (size_t i = 0; i < palette.size(); ++i) {
        colors.push_back(Util::argb_to_GdkRGBA(palette.getColorAt(i).getColor()));
    }
    if (!colors.empty()) {
        gtk_color_chooser_add_palette(chooser, GTK_ORIENTATION_HORIZONTAL, SWATCH_COLUMNS,
                                      static_cast<int>(colors.size()), colors.data());
    }
}

std::optional<Color> xoj::colors::chooseColor(GtkWindow* parent, const Palette& palette, Color current) {
    xoj::util::GObjectSPtr<GtkCssProvider> css(gtk_css_provider_new(), xoj::util::adopt);
    gtk_css_provider_load_from_data(css.get(), R"(
        .xopp-color-panel {
            background-color: alpha(@theme_fg_color, 0.035);
            border: 1px solid alpha(@theme_fg_color, 0.15);
            border-radius: 12px;
            padding: 10px;
        }
        .xopp-swatch {
            padding: 4px;
            border-radius: 8px;
            border: 1px solid alpha(@theme_fg_color, 0.14);
            background-image: none;
        }
        .xopp-swatch:hover, .xopp-swatch:focus {
            border-color: #1f6feb;
            background-color: alpha(#5b9cff, 0.18);
        }
    )", -1, nullptr);
    auto* widget = gtk_dialog_new_with_buttons(_("Color palette"), parent, GTK_DIALOG_MODAL,
                                               _("_Cancel"), GTK_RESPONSE_CANCEL, _("_Apply"), GTK_RESPONSE_OK,
                                               nullptr);
    auto* dialog = GTK_DIALOG(widget);
    Selection selection{dialog, std::nullopt};
    auto* content = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 10));
    gtk_container_set_border_width(GTK_CONTAINER(content), 12);
    gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(dialog)), GTK_WIDGET(content), true, true, 0);

    auto* favorites = panel(content, _("Most-used custom colors"), css.get());
    const auto recent = featuredColors();
    if (recent.empty()) {
        auto* empty = gtk_label_new(_("Custom colors appear here after you use them."));
        gtk_widget_set_halign(empty, GTK_ALIGN_START);
        gtk_box_pack_start(favorites, empty, false, false, 0);
    } else {
        auto* row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4));
        for (const auto& color: recent) {
            gtk_box_pack_start(row, makeSwatch(color, "", selection, css.get()), false, false, 0);
        }
        gtk_box_pack_start(favorites, GTK_WIDGET(row), false, false, 0);
    }

    auto* basic = panel(content, _("Basic colors"), css.get());
    auto* grid = GTK_GRID(gtk_grid_new());
    gtk_grid_set_row_spacing(grid, 4);
    gtk_grid_set_column_spacing(grid, 6);
    for (size_t i = 0; i < palette.size(); ++i) {
        const auto& color = palette.getColorAt(i);
        gtk_grid_attach(grid, makeSwatch(color.getColor(), color.getName(), selection, css.get()),
                        static_cast<int>(i % SWATCH_COLUMNS), static_cast<int>(i / SWATCH_COLUMNS), 1, 1);
    }
    auto* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll),
                                               static_cast<int>(std::min<size_t>((palette.size() + 6) / 7, 5)) * 41);
    gtk_container_add(GTK_CONTAINER(scroll), GTK_WIDGET(grid));
    gtk_box_pack_start(basic, scroll, false, false, 0);

    auto* custom = panel(content, _("Custom color"), css.get());
    auto* row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    auto* entry = GTK_ENTRY(gtk_entry_new());
    gtk_entry_set_text(entry, hexColor(current).c_str());
    gtk_entry_set_max_length(entry, 7);
    gtk_entry_set_width_chars(entry, 9);
    gtk_entry_set_activates_default(entry, true);
    atk_object_set_name(gtk_widget_get_accessible(GTK_WIDGET(entry)), _("Hex color code"));
    const auto rgba = Util::argb_to_GdkRGBA(current);
    auto* picker = GTK_COLOR_BUTTON(gtk_color_button_new_with_rgba(&rgba));
    gtk_color_chooser_set_use_alpha(GTK_COLOR_CHOOSER(picker), false);
    addPaletteSwatches(GTK_COLOR_CHOOSER(picker), palette);
    gtk_widget_set_tooltip_text(GTK_WIDGET(picker), _("Open color chooser"));
    g_signal_connect(picker, "color-set", G_CALLBACK(+[](GtkColorButton* button, GtkEntry* target) {
                         GdkRGBA value;
                         gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(button), &value);
                         gtk_entry_set_text(target, hexColor(Util::GdkRGBA_to_rgb(value)).c_str());
                     }),
                     entry);
    g_signal_connect(entry, "changed", G_CALLBACK(+[](GtkEditable* input, GtkColorChooser* preview) {
                         if (auto color = readHex(gtk_entry_get_text(GTK_ENTRY(input)))) {
                             const auto rgba = Util::argb_to_GdkRGBA(*color);
                             gtk_color_chooser_set_rgba(preview, &rgba);
                         }
                     }),
                     picker);
    gtk_box_pack_start(row, GTK_WIDGET(picker), false, false, 0);
    gtk_box_pack_start(row, GTK_WIDGET(entry), false, false, 0);
    gtk_box_pack_start(custom, GTK_WIDGET(row), false, false, 0);

    auto* error = gtk_label_new("");
    gtk_widget_set_halign(error, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(error), "error");
    gtk_box_pack_start(custom, error, false, false, 0);
    gtk_dialog_set_default_response(dialog, GTK_RESPONSE_OK);
    gtk_widget_show_all(GTK_WIDGET(content));
    gtk_widget_hide(error);
    gtk_widget_grab_focus(GTK_WIDGET(entry));
    gtk_editable_select_region(GTK_EDITABLE(entry), 0, -1);

    while (gtk_dialog_run(dialog) == GTK_RESPONSE_OK) {
        if (selection.color) {
            break;
        }
        if (auto color = readHex(gtk_entry_get_text(entry))) {
            selection.color = color;
            recordCustomColor(*color, true);
            break;
        }
        gtk_label_set_text(GTK_LABEL(error), _("Enter six hexadecimal digits, for example #1F6FEB."));
        gtk_widget_show(error);
        gtk_widget_grab_focus(GTK_WIDGET(entry));
    }
    gtk_widget_destroy(widget);
    return selection.color;
}
