#include "EmbeddedWebPanel.h"

#include <algorithm>
#include <fstream>
#include <string_view>

#include "util/PathUtil.h"
#include "util/XojMsgBox.h"
#include "util/i18n.h"

#ifdef ENABLE_EMBEDDED_WEB
// WebKitGTK still declares legacy menu APIs hidden by GTK_DISABLE_DEPRECATED.
typedef struct _GtkAction GtkAction;
#include <webkit2/webkit2.h>

#include "util/raii/GObjectSPtr.h"

namespace {
constexpr auto PAGE_URI = "xournal-page://content/index.html";
constexpr auto BASE_URI = "xournal-page://content/";
constexpr auto POLICY =
        "default-src 'none'; script-src 'unsafe-inline' xournal-page://content; "
        "style-src 'unsafe-inline'; img-src data:; font-src data:; "
        "base-uri 'none'; form-action 'none'; frame-src 'none'";

struct Bundle {
    EmbeddedWebPagePtr content;
    std::string scriptUri;
};

void serveResource(WebKitURISchemeRequest* request, gpointer userdata) {
    const auto& bundle = *static_cast<const Bundle*>(userdata);
    std::string_view uri = webkit_uri_scheme_request_get_uri(request);
    const std::string* bytes = nullptr;
    const char* mime = nullptr;
    if (uri == PAGE_URI) {
        bytes = &bundle.content->html;
        mime = "text/html; charset=utf-8";
    } else if (uri == bundle.scriptUri && !bundle.scriptUri.empty()) {
        bytes = &bundle.content->script;
        mime = "text/javascript; charset=utf-8";
    }
    if (!bytes) {
        auto* error = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "Resource is not in the document");
        webkit_uri_scheme_request_finish_error(request, error);
        g_error_free(error);
        return;
    }
    auto* storage = g_bytes_new(bytes->data(), bytes->size());
    xoj::util::GObjectSPtr<GInputStream> stream(g_memory_input_stream_new_from_bytes(storage), xoj::util::adopt);
    g_bytes_unref(storage);
    webkit_uri_scheme_request_finish(request, stream.get(), static_cast<gint64>(bytes->size()), mime);
}

auto readSource(const fs::path& path) -> std::string {
    std::error_code error;
    if (!fs::is_regular_file(path, error)) {
        return {};
    }
    std::ifstream input(path, std::ios::binary);
    std::string data(EmbeddedWebPage::MAX_SOURCE_BYTES + 1, '\0');
    input.read(data.data(), static_cast<std::streamsize>(data.size()));
    data.resize(static_cast<size_t>(input.gcount()));
    if (input.bad() || data.size() > EmbeddedWebPage::MAX_SOURCE_BYTES ||
        !g_utf8_validate(data.data(), data.size(), nullptr)) {
        return {};
    }
    return data;
}
}  // namespace
#endif

auto xoj::web::chooseFiles(GtkWindow* parent) -> EmbeddedWebPagePtr {
#ifndef ENABLE_EMBEDDED_WEB
    XojMsgBox::showErrorToUser(parent, _("This build needs WebKitGTK to open interactive pages."));
    return {};
#else
    auto* dialog = gtk_file_chooser_dialog_new(_("Attach HTML and optional JavaScript"), parent,
                                               GTK_FILE_CHOOSER_ACTION_OPEN, _("_Cancel"), GTK_RESPONSE_CANCEL,
                                               _("_Open"), GTK_RESPONSE_ACCEPT, nullptr);
    auto* chooser = GTK_FILE_CHOOSER(dialog);
    gtk_file_chooser_set_select_multiple(chooser, true);
    auto* filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, _("HTML and JavaScript"));
    for (const auto* extension: {"*.html", "*.htm", "*.js", "*.HTML", "*.HTM", "*.JS"}) {
        gtk_file_filter_add_pattern(filter, extension);
    }
    gtk_file_chooser_add_filter(chooser, filter);
    GSList* files = gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT ?
                            gtk_file_chooser_get_filenames(chooser) : nullptr;
    gtk_widget_destroy(dialog);
    if (!files) {
        return {};
    }

    auto content = std::make_shared<EmbeddedWebPage>();
    bool valid = true;
    for (auto* file = files; file && valid; file = file->next) {
        const auto path = Util::fromGFilename(static_cast<const char*>(file->data));
        auto extension = path.extension().string();
        std::transform(extension.begin(), extension.end(), extension.begin(),
                       [](unsigned char c) { return g_ascii_tolower(c); });
        if ((extension == ".html" || extension == ".htm") && content->html.empty()) {
            content->html = readSource(path);
            valid = !content->html.empty();
        } else if (extension == ".js" && content->scriptName.empty()) {
            const auto name = path.filename().u8string();
            content->scriptName.assign(name.begin(), name.end());
            content->script = readSource(path);
            valid = !content->script.empty() && content->scriptName.size() <= 255 &&
                    content->scriptName.find_first_of("/\\") == std::string::npos &&
                    g_utf8_validate(content->scriptName.data(), content->scriptName.size(), nullptr);
        } else {
            valid = false;
        }
    }
    g_slist_free_full(files, g_free);
    if (!valid || content->html.empty()) {
        XojMsgBox::showErrorToUser(parent, _("Select one UTF-8 HTML file and optionally one JavaScript file. "
                                              "Each file must be smaller than or equal to 2 MiB."));
        return {};
    }
    return content;
#endif
}

auto xoj::web::createPanel(EmbeddedWebPagePtr content) -> GtkWidget* {
#ifndef ENABLE_EMBEDDED_WEB
    return nullptr;
#else
    xoj::util::GObjectSPtr<WebKitWebContext> context(webkit_web_context_new_ephemeral(), xoj::util::adopt);
    auto* bundle = new Bundle{std::move(content), {}};
    if (!bundle->content->scriptName.empty()) {
        gchar* escaped = g_uri_escape_string(bundle->content->scriptName.c_str(), nullptr, false);
        bundle->scriptUri = std::string(BASE_URI) + escaped;
        g_free(escaped);
    }
    auto* security = webkit_web_context_get_security_manager(context.get());
    webkit_security_manager_register_uri_scheme_as_secure(security, "xournal-page");
    webkit_web_context_register_uri_scheme(context.get(), "xournal-page", serveResource, bundle,
                                           +[](gpointer data) { delete static_cast<Bundle*>(data); });
    g_signal_connect(context.get(), "download-started",
                     G_CALLBACK(+[](WebKitWebContext*, WebKitDownload* download, gpointer) {
                         webkit_download_cancel(download);
                     }), nullptr);
    auto* view = WEBKIT_WEB_VIEW(g_object_new(WEBKIT_TYPE_WEB_VIEW, "web-context", context.get(),
                                             "default-content-security-policy", POLICY, nullptr));
    auto* settings = webkit_web_view_get_settings(view);
    webkit_settings_set_enable_javascript(settings, true);
    webkit_settings_set_javascript_can_open_windows_automatically(settings, false);
    webkit_settings_set_enable_html5_local_storage(settings, false);
    webkit_settings_set_enable_html5_database(settings, false);
    webkit_settings_set_enable_webgl(settings, false);
    webkit_settings_set_enable_media(settings, false);
    webkit_settings_set_enable_media_stream(settings, false);
    webkit_settings_set_enable_webrtc(settings, false);
    webkit_settings_set_enable_dns_prefetching(settings, false);
    webkit_settings_set_allow_file_access_from_file_urls(settings, false);
    webkit_settings_set_allow_universal_access_from_file_urls(settings, false);

    g_signal_connect(view, "decide-policy",
                     G_CALLBACK(+[](WebKitWebView*, WebKitPolicyDecision* decision, WebKitPolicyDecisionType type,
                                    gpointer) -> gboolean {
                         if (type == WEBKIT_POLICY_DECISION_TYPE_RESPONSE) {
                             return false;
                         }
                         auto* navigation = webkit_navigation_policy_decision_get_navigation_action(
                                 WEBKIT_NAVIGATION_POLICY_DECISION(decision));
                         auto* request = webkit_navigation_action_get_request(navigation);
                         const std::string_view uri = webkit_uri_request_get_uri(request);
                         if (type == WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION &&
                             uri.starts_with(PAGE_URI) &&
                             (uri.size() == std::string_view(PAGE_URI).size() ||
                              uri[std::string_view(PAGE_URI).size()] == '#')) {
                             return false;
                         }
                         webkit_policy_decision_ignore(decision);
                         return true;
                     }), nullptr);
    g_signal_connect(view, "permission-request",
                     G_CALLBACK(+[](WebKitWebView*, WebKitPermissionRequest* request, gpointer) -> gboolean {
                         webkit_permission_request_deny(request);
                         return true;
                     }), nullptr);
    g_signal_connect(view, "run-file-chooser",
                     G_CALLBACK(+[](WebKitWebView*, WebKitFileChooserRequest* request, gpointer) -> gboolean {
                         webkit_file_chooser_request_cancel(request);
                         return true;
                     }), nullptr);
    g_signal_connect(view, "context-menu",
                     G_CALLBACK(+[](WebKitWebView*, WebKitContextMenu*, GdkEvent*, WebKitHitTestResult*, gpointer)
                                        -> gboolean { return true; }), nullptr);

    webkit_web_view_load_uri(view, PAGE_URI);
    return GTK_WIDGET(view);
#endif
}
