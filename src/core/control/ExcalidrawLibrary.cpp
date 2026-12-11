#include "control/Control.h"

#ifdef ENABLE_EXCALIDRAW_IMPORT

#include <algorithm>
#include <fstream>
#include <memory>

#include "control/ExcalidrawImport.h"
#include "util/PathUtil.h"
#include "util/XojMsgBox.h"
#include "util/i18n.h"

namespace {
constexpr std::streamoff MAX_LIBRARY_SIZE = 32 * 1024 * 1024;
constexpr int OPEN_LIBRARY = 1;
constexpr int GET_LIBRARIES = 2;
constexpr int INSERT_RECENT = 100;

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
}  // namespace

void Control::openExcalidrawLibrary() {
    auto* parent = getGtkWindow();
    const auto config = Util::getConfigSubfolder("excalidraw");
    std::error_code error;
    fs::create_directories(config, error);
    const auto lastLibrary = config / "last-library";
    auto savedLibrary = config / fs::path(readLibrary(lastLibrary)).filename();
    auto usageFile = savedLibrary;
    usageFile += ".usage";
    auto contents = readLibrary(savedLibrary);
    auto items = xoj::excalidraw::parseLibrary(contents);
    std::vector<unsigned int> counts(items ? items->size() : 0);
    {
        std::ifstream settings(usageFile);
        for (auto& count: counts) {
            settings >> count;
        }
    }

    for (;;) {
        auto* dialog = gtk_dialog_new_with_buttons(_("Excalidraw Libraries"), parent, GTK_DIALOG_MODAL,
                                                   _("_Close"), GTK_RESPONSE_CLOSE, _("Get Libraries"),
                                                   GET_LIBRARIES, _("Open Library…"), OPEN_LIBRARY, nullptr);
        gtk_window_set_default_size(GTK_WINDOW(dialog), 480, 240);
        auto* content = gtk_dialog_get_content_area(GTK_DIALOG(dialog));
        gtk_container_set_border_width(GTK_CONTAINER(content), 12);
        auto* dropdown = gtk_combo_box_text_new();
        auto names = std::vector<std::string>{};
        auto displayed = std::vector<size_t>{};
        if (items && !items->empty()) {
            gtk_dialog_add_button(GTK_DIALOG(dialog), _("_Insert"), GTK_RESPONSE_ACCEPT);
            for (size_t i = 0; i < items->size(); ++i) {
                const auto& name = (*items)[i].name;
                names.push_back(name.empty() ? std::string(_("Object")) + " " + std::to_string(i + 1) : name);
                gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(dropdown), names.back().c_str());
                if (counts[i] > 0) {
                    displayed.push_back(i);
                }
            }
            gtk_combo_box_set_active(GTK_COMBO_BOX(dropdown), 0);
            gtk_box_pack_end(GTK_BOX(content), dropdown, false, false, 6);
            std::stable_sort(displayed.begin(), displayed.end(), [&](size_t a, size_t b) { return counts[a] > counts[b]; });
            displayed.resize(std::min<size_t>(displayed.size(), 6));
            if (!displayed.empty()) {
                auto* row = gtk_flow_box_new();
                gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(row), GTK_SELECTION_NONE);
                gtk_box_pack_start(GTK_BOX(content), gtk_label_new(_("Frequently Used")), false, false, 6);
                gtk_box_pack_start(GTK_BOX(content), row, false, false, 6);
                for (size_t i = 0; i < displayed.size(); ++i) {
                    auto* button = gtk_button_new_with_label(names[displayed[i]].c_str());
                    g_object_set_data(G_OBJECT(button), "library-response",
                                      GINT_TO_POINTER(INSERT_RECENT + static_cast<int>(i)));
                    g_signal_connect(button, "clicked", G_CALLBACK(+[](GtkWidget* source, gpointer destination) {
                        gtk_dialog_response(GTK_DIALOG(destination),
                                            GPOINTER_TO_INT(g_object_get_data(G_OBJECT(source), "library-response")));
                    }), dialog);
                    gtk_container_add(GTK_CONTAINER(row), button);
                }
            }
        } else {
            gtk_widget_destroy(dropdown);
            dropdown = nullptr;
            gtk_box_pack_start(GTK_BOX(content), gtk_label_new(_("Open a downloaded .excalidrawlib file to insert its objects.")),
                               false, false, 6);
        }
        gtk_widget_show_all(content);
        const int response = gtk_dialog_run(GTK_DIALOG(dialog));
        const int selected = dropdown ? gtk_combo_box_get_active(GTK_COMBO_BOX(dropdown)) : -1;
        gtk_widget_destroy(dialog);

        if (response == GET_LIBRARIES) {
            if (!g_app_info_launch_default_for_uri("https://libraries.excalidraw.com/", nullptr, nullptr)) {
                XojMsgBox::showErrorToUser(parent, _("Open https://libraries.excalidraw.com/ in your browser."));
            }
        } else if (response == OPEN_LIBRARY) {
            const auto path = chooseLibrary(parent, config);
            if (path.empty()) {
                continue;
            }
            auto data = readLibrary(path);
            auto library = xoj::excalidraw::parseLibrary(data);
            if (!library || library->empty()) {
                XojMsgBox::showErrorToUser(parent, _("This file contains no supported Excalidraw library items."));
                continue;
            }
            std::unique_ptr<gchar, decltype(&g_free)> hash(
                    g_compute_checksum_for_data(G_CHECKSUM_SHA256, reinterpret_cast<const guchar*>(data.data()),
                                                data.size()), &g_free);
            savedLibrary = config / (std::string(hash.get(), 12) + "-" + path.filename().string());
            if (path.parent_path() == config) {
                savedLibrary = path;
            }
            usageFile = savedLibrary;
            usageFile += ".usage";
            const auto localName = Util::toGFilename(savedLibrary);
            if (!g_file_set_contents(localName.c_str(), data.data(), static_cast<gssize>(data.size()), nullptr) ||
                !(std::ofstream(lastLibrary) << savedLibrary.filename().string())) {
                XojMsgBox::showErrorToUser(parent, _("The library could not be saved for future sessions."));
            }
            items = std::move(library);
            counts.assign(items->size(), 0);
            std::ifstream input(usageFile);
            for (auto& count: counts) {
                input >> count;
            }
        } else if (items && ((response == GTK_RESPONSE_ACCEPT && selected >= 0) ||
                             (response >= INSERT_RECENT && static_cast<size_t>(response - INSERT_RECENT) < displayed.size()))) {
            const size_t index = response == GTK_RESPONSE_ACCEPT ? static_cast<size_t>(selected) :
                                                                  displayed[response - INSERT_RECENT];
            auto& drawing = (*items)[index].drawing;
            ++counts[index];
            std::ofstream output(usageFile, std::ios::trunc);
            for (auto count: counts) {
                output << count << '\n';
            }
            clipboardPasteObjects(std::move(drawing.objects));
            if (drawing.skipped) {
                XojMsgBox::showErrorToUser(parent, _("Some Excalidraw elements could not be imported."));
            }
            return;
        } else {
            return;
        }
    }
}

#else

void Control::openExcalidrawLibrary() {}

#endif
