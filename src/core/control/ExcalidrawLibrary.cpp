#include "control/Control.h"

#include "gui/MainWindow.h"

#ifdef ENABLE_EXCALIDRAW_IMPORT

#include <algorithm>
#include <fstream>
#include <memory>

#include "control/ExcalidrawImport.h"
#include "util/PathUtil.h"
#include "util/XojMsgBox.h"
#include "util/i18n.h"
#include "view/View.h"
#include "model/Element.h"
#include "util/Range.h"

namespace {
constexpr std::streamoff MAX_LIBRARY_SIZE = 32 * 1024 * 1024;

std::string readLibrary(const fs::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto size = input.tellg();
    if (size <= 0 || size > MAX_LIBRARY_SIZE) {
        return {};
    }
    std::string contents(static_cast<size_t>(size), '\0');
    input.seekg(0);
    return input.read(contents.data(), static_cast<std::streamsize>(size)) ? contents : std::string{};
}

fs::path chooseLibrary(GtkWindow* parent, const fs::path& libraryDirectory) {
    auto* dialog = gtk_file_chooser_dialog_new(_("Open Excalidraw Library"), parent, GTK_FILE_CHOOSER_ACTION_OPEN,
                                               _("_Cancel"), GTK_RESPONSE_CANCEL, _("_Open"), GTK_RESPONSE_ACCEPT,
                                               nullptr);
    auto* chooser = GTK_FILE_CHOOSER(dialog);
    const auto directory = Util::toGFilename(libraryDirectory);
    gtk_file_chooser_add_shortcut_folder(chooser, directory.c_str(), nullptr);
    auto* filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, _("Excalidraw libraries"));
    gtk_file_filter_add_pattern(filter, "*.excalidrawlib");
    gtk_file_chooser_add_filter(chooser, filter);
    fs::path path;
    if (gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT) {
        std::unique_ptr<gchar, decltype(&g_free)> name(gtk_file_chooser_get_filename(chooser), &g_free);
        if (name) {
            path = Util::fromGFilename(name.get());
        }
    }
    gtk_widget_destroy(dialog);
    return path;
}
struct LibraryPanel {
    Control* ctrl;
    fs::path directory;
    std::vector<fs::path> sources;
    std::vector<xoj::excalidraw::LibraryItem> items;
    std::vector<unsigned int> usage;
    GtkFlowBox* grid;
    GtkSearchEntry* search;

    void loadAll() {
        items.clear();
        sources.clear();
        usage.clear();
        std::error_code error;
        for (fs::directory_iterator entry(directory, error), end; !error && entry != end; entry.increment(error)) {
            const auto path = entry->path();
            // Files saved by older versions are retained in the same directory.
            if (path.extension() != ".excalidrawlib" || !entry->is_regular_file(error) || error) {
                continue;
            }
            auto parsed = xoj::excalidraw::parseLibrary(readLibrary(path));
            if (!parsed) {
                continue;
            }
            std::ifstream input(path.string() + ".usage");
            for (auto& item: *parsed) {
                unsigned int count = 0;
                input >> count;
                sources.push_back(path);
                items.push_back(std::move(item));
                usage.push_back(count);
            }
        }
        refresh();
    }

    void import() {
        auto* parent = ctrl->getGtkWindow();
        const auto path = chooseLibrary(parent, directory);
        if (path.empty()) {
            return;
        }
        const auto source = readLibrary(path);
        auto parsed = xoj::excalidraw::parseLibrary(source);
        if (!parsed || parsed->empty()) {
            XojMsgBox::showErrorToUser(parent, _("This file contains no supported Excalidraw library items."));
            return;
        }
        const std::unique_ptr<gchar, decltype(&g_free)> hash(
                g_compute_checksum_for_data(G_CHECKSUM_SHA256, reinterpret_cast<const guchar*>(source.data()),
                                            source.size()), &g_free);
        auto cached = directory / (std::string(hash.get(), 12) + "-" + path.filename().string());
        const auto name = Util::toGFilename(cached);
        if (!g_file_set_contents(name.c_str(), source.data(), static_cast<gssize>(source.size()), nullptr) ||
            !(std::ofstream(directory / "last-library") << cached.filename().string())) {
            XojMsgBox::showErrorToUser(parent, _("The library could not be saved for future sessions."));
            return;
        }
        loadAll();
    }

    void refresh() {
        auto* container = GTK_CONTAINER(grid);
        gtk_container_foreach(container, +[](GtkWidget* child, gpointer) { gtk_widget_destroy(child); }, nullptr);
        const std::unique_ptr<gchar, decltype(&g_free)> query(
                g_utf8_casefold(gtk_entry_get_text(GTK_ENTRY(search)), -1), &g_free);
        std::vector<size_t> order;
        for (size_t i = 0; i < items.size(); ++i) {
            order.push_back(i);
        }
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return usage[a] > usage[b]; });
        for (auto i: order) {
            const auto& name = items[i].name;
            const auto displayName = name.empty() ? std::string(_("Object")) + " " + std::to_string(i + 1) : name;
            const std::unique_ptr<gchar, decltype(&g_free)> folded(g_utf8_casefold(displayName.c_str(), -1), &g_free);
            if (query && folded && std::string_view(folded.get()).find(query.get()) == std::string_view::npos) {
                continue;
            }
            auto* button = gtk_button_new();
            gtk_style_context_add_class(gtk_widget_get_style_context(button), "diagram-library-item");
            gtk_widget_set_tooltip_text(button, displayName.c_str());
            atk_object_set_name(gtk_widget_get_accessible(button), displayName.c_str());
            auto* preview = gtk_drawing_area_new();
            gtk_widget_set_size_request(preview, 48, 48);
            gtk_container_add(GTK_CONTAINER(button), preview);
            g_object_set_data(G_OBJECT(preview), "library-index", GSIZE_TO_POINTER(i));
            g_object_set_data(G_OBJECT(button), "library-index", GSIZE_TO_POINTER(i));
            g_signal_connect(preview, "draw", G_CALLBACK(+[](GtkWidget* widget, cairo_t* cr, LibraryPanel* self) -> gboolean {
                                 const auto index = GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(widget), "library-index"));
                                 cairo_set_source_rgb(cr, .93, .93, .96);
                                 cairo_paint(cr);
                                 const auto& objects = self->items[index].drawing.objects;
                                 Range bounds;
                                 for (const auto& object: objects) {
                                     bounds = bounds.unite(Range(object->getBoundingBox()));
                                 }
                                 if (!bounds.isValid()) {
                                     return false;
                                 }
                                 const double scale = std::min(40 / std::max(1., bounds.getWidth()),
                                                               40 / std::max(1., bounds.getHeight()));
                                 cairo_translate(cr, (gtk_widget_get_allocated_width(widget) - scale * bounds.getWidth()) / 2,
                                                 (gtk_widget_get_allocated_height(widget) - scale * bounds.getHeight()) / 2);
                                 cairo_scale(cr, scale, scale);
                                 cairo_translate(cr, -bounds.minX, -bounds.minY);
                                 for (const auto& object: objects) {
                                     xoj::view::ElementView::createFromElement(object.get())
                                             ->draw(xoj::view::Context::createDefault(cr));
                                 }
                                 return false;
                             }), this);
            g_signal_connect(button, "clicked", G_CALLBACK(+[](GtkButton* button, LibraryPanel* self) {
                                 const auto index = GPOINTER_TO_SIZE(g_object_get_data(G_OBJECT(button), "library-index"));
                                 const auto& drawing = self->items[index].drawing;
                                 std::vector<ElementPtr> copies;
                                 for (const auto& item: drawing.objects) {
                                     copies.push_back(item->clone());
                                 }
                                 if (self->usage[index] < G_MAXUINT) {
                                     ++self->usage[index];
                                 }
                                 const auto& path = self->sources[index];
                                 std::ofstream output(path.string() + ".usage", std::ios::trunc);
                                 for (size_t i = 0; i < self->usage.size(); ++i) {
                                     if (self->sources[i] == path) {
                                         output << self->usage[i] << '\n';
                                     }
                                 }
                                 self->ctrl->clipboardPasteObjects(std::move(copies));
                             }), this);
            gtk_container_add(container, button);
        }
        gtk_widget_show_all(GTK_WIDGET(grid));
    }
};
}  // namespace

GtkWidget* Control::createExcalidrawLibraryPanel() {
    auto* box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 8));
    gtk_container_set_border_width(GTK_CONTAINER(box), 12);
    gtk_widget_set_size_request(GTK_WIDGET(box), 260, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(GTK_WIDGET(box)), "diagram-card");

    auto* label = gtk_label_new(_("Excalidraw Libraries"));
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    auto* header = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6));
    gtk_box_pack_start(header, label, true, true, 0);
    auto* close = gtk_button_new_from_icon_name("window-close-symbolic", GTK_ICON_SIZE_BUTTON);
    gtk_widget_set_tooltip_text(close, _("Close library"));
    g_signal_connect(close, "clicked", G_CALLBACK(+[](GtkButton*, Control* ctrl) {
                         ctrl->openExcalidrawLibrary();
                     }), this);
    gtk_box_pack_end(header, close, false, false, 0);
    gtk_box_pack_start(box, GTK_WIDGET(header), false, false, 0);
    auto* search = GTK_SEARCH_ENTRY(gtk_search_entry_new());
    gtk_entry_set_placeholder_text(GTK_ENTRY(search), _("Search library"));
    gtk_box_pack_start(box, GTK_WIDGET(search), false, false, 0);

    auto* scroll = gtk_scrolled_window_new(nullptr, nullptr);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    auto* grid = GTK_FLOW_BOX(gtk_flow_box_new());
    gtk_widget_set_valign(GTK_WIDGET(grid), GTK_ALIGN_START);
    gtk_flow_box_set_selection_mode(grid, GTK_SELECTION_NONE);
    gtk_flow_box_set_max_children_per_line(grid, 4);
    gtk_flow_box_set_homogeneous(grid, true);
    gtk_container_add(GTK_CONTAINER(scroll), GTK_WIDGET(grid));
    gtk_box_pack_start(box, scroll, true, true, 0);

    const auto config = Util::getConfigSubfolder("excalidraw");
    auto* state = new LibraryPanel{this, config, {}, {}, {}, grid, search};
    g_object_set_data_full(G_OBJECT(box), "library-panel", state, +[](gpointer data) {
        delete static_cast<LibraryPanel*>(data);
    });
    g_signal_connect(search, "search-changed", G_CALLBACK(+[](GtkSearchEntry*, LibraryPanel* self) {
                         self->refresh();
                     }), state);

    auto* load = gtk_button_new_with_label(_("Open Library…"));
    g_signal_connect(load, "clicked", G_CALLBACK(+[](GtkButton*, LibraryPanel* self) { self->import(); }), state);
    gtk_box_pack_start(box, load, false, false, 0);
    auto* browse = gtk_button_new_with_label(_("Get Libraries"));
    gtk_style_context_add_class(gtk_widget_get_style_context(browse), "diagram-accent");
    g_signal_connect(browse, "clicked", G_CALLBACK(+[](GtkButton*, LibraryPanel* self) {
                         if (!g_app_info_launch_default_for_uri("https://libraries.excalidraw.com/", nullptr, nullptr)) {
                             XojMsgBox::showErrorToUser(self->ctrl->getGtkWindow(),
                                                       _("Open https://libraries.excalidraw.com/ in your browser."));
                         }
                     }), state);
    gtk_box_pack_start(box, browse, false, false, 0);

    state->loadAll();
    return GTK_WIDGET(box);
}

void Control::openExcalidrawLibrary() { getWindow()->toggleLibraryPanel(); }

#else

GtkWidget* Control::createExcalidrawLibraryPanel() { return nullptr; }
void Control::openExcalidrawLibrary() {}

#endif
