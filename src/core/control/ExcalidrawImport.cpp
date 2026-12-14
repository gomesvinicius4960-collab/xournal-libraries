#include "ExcalidrawImport.h"

#ifdef ENABLE_EXCALIDRAW_IMPORT

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <unordered_map>
#include <unordered_set>

#include <json-glib/json-glib.h>

#include "model/Image.h"
#include "model/Stroke.h"
#include "model/StrokeStyle.h"
#include "model/Text.h"
#include "util/Color.h"
#include "util/Matrix.h"
#include "util/raii/GObjectSPtr.h"

using namespace xoj::excalidraw;

namespace {
constexpr size_t MAX_EXCALIDRAW_BYTES = 32 * 1024 * 1024;

JsonNode* member(JsonObject* object, const char* key) {
    return object ? json_object_get_member(object, key) : nullptr;
}

JsonObject* object(JsonNode* node) {
    return node && JSON_NODE_HOLDS_OBJECT(node) ? json_node_get_object(node) : nullptr;
}

JsonArray* array(JsonNode* node) {
    return node && JSON_NODE_HOLDS_ARRAY(node) ? json_node_get_array(node) : nullptr;
}

std::string_view string(JsonObject* item, const char* key) {
    auto* node = member(item, key);
    return node && JSON_NODE_HOLDS_VALUE(node) && json_node_get_value_type(node) == G_TYPE_STRING
                   ? json_node_get_string(node)
                   : "";
}

double number(JsonNode* node, double fallback = 0) {
    if (!node || !JSON_NODE_HOLDS_VALUE(node)) {
        return fallback;
    }
    const auto type = json_node_get_value_type(node);
    if (type != G_TYPE_DOUBLE && type != G_TYPE_INT64) {
        return fallback;
    }
    const auto value = json_node_get_double(node);
    return std::isfinite(value) && std::abs(value) <= 10000000 ? value : fallback;
}

double number(JsonObject* item, const char* key, double fallback = 0) {
    return number(member(item, key), fallback);
}

bool boolean(JsonObject* item, const char* key) {
    auto* node = member(item, key);
    return node && JSON_NODE_HOLDS_VALUE(node) && json_node_get_value_type(node) == G_TYPE_BOOLEAN &&
           json_node_get_boolean(node);
}

Color color(std::string_view value, Color fallback) {
    if (value.empty()) {
        return fallback;
    }
    if (value == "transparent") {
        return Color{};
    }
    GdkRGBA rgba{};
    return gdk_rgba_parse(&rgba, std::string(value).c_str()) ? Util::GdkRGBA_to_argb(rgba) : fallback;
}

auto parse(std::string_view data) -> xoj::util::GObjectSPtr<JsonParser> {
    if (data.empty() || data.size() > MAX_EXCALIDRAW_BYTES || data.find_first_not_of(" \r\n\t") == data.npos ||
        data[data.find_first_not_of(" \r\n\t")] != '{') {
        return {};
    }
    xoj::util::GObjectSPtr<JsonParser> parser(json_parser_new(), xoj::util::adopt);
    if (!json_parser_load_from_data(parser.get(), data.data(), static_cast<gssize>(data.size()), nullptr)) {
        return {};
    }
    return parser;
}

std::vector<Point> makePath(JsonObject* item, std::string_view type, double w, double h) {
    if (type == "rectangle") {
        return {{0, 0}, {w, 0}, {w, h}, {0, h}, {0, 0}};
    }
    if (type == "diamond") {
        return {{w / 2, 0}, {w, h / 2}, {w / 2, h}, {0, h / 2}, {w / 2, 0}};
    }
    if (type == "ellipse") {
        std::vector<Point> points;
        for (int i = 0; i < 72; ++i) {
            const double a = i * 2 * std::numbers::pi / 72;
            points.emplace_back(w / 2 * (1 + std::cos(a)), h / 2 * (1 + std::sin(a)));
        }
        points.push_back(points.front());
        return points;
    }
    if (type != "line" && type != "arrow" && type != "freedraw") {
        return {};
    }

    auto* points = array(member(item, "points"));
    std::vector<Point> path;
    if (points) {
        const auto count = json_array_get_length(points);
        path.reserve(count);
        for (guint i = 0; i < count; ++i) {
            auto* pair = array(json_array_get_element(points, i));
            if (pair && json_array_get_length(pair) >= 2) {
                path.emplace_back(number(json_array_get_element(pair, 0)), number(json_array_get_element(pair, 1)));
            }
        }
    }
    return path;
}

ArrowStyle::Tip arrowTip(std::string_view value) {
    using enum ArrowStyle::Tip;
    if (value == "arrow") return Open;
    if (value == "triangle") return Triangle;
    if (value == "triangle_outline") return TriangleOutline;
    if (value == "bar") return Bar;
    if (value == "dot" || value == "circle") return Dot;
    if (value == "circle_outline") return Circle;
    if (value == "diamond") return Diamond;
    if (value == "diamond_outline") return DiamondOutline;
    return value.empty() ? None : Open;
}

std::unique_ptr<Image> loadImage(JsonObject* item, JsonObject* files) {
    const auto id = std::string(string(item, "fileId"));
    const auto data = string(object(member(files, id.c_str())), "dataURL");
    const auto separator = data.find(',');
    if (separator == data.npos) {
        return {};
    }
    const auto format = data.substr(0, separator);
    if (format != "data:image/png;base64" && format != "data:image/jpeg;base64" &&
        format != "data:image/webp;base64") {
        return {};
    }
    gsize length = 0;
    const auto payload = std::string(data.substr(separator + 1));
    std::unique_ptr<guchar, decltype(&g_free)> bytes(g_base64_decode(payload.c_str(), &length), &g_free);
    const auto mime = std::string(format.substr(5, format.size() - 5 - 7));
    xoj::util::GObjectSPtr<GdkPixbufLoader> loader(
            gdk_pixbuf_loader_new_with_mime_type(mime.c_str(), nullptr), xoj::util::adopt);
    if (!loader || !bytes || length == 0) {
        return {};
    }
    g_signal_connect(loader.get(), "size-prepared", G_CALLBACK(+[](GdkPixbufLoader* target, int width, int height,
                                                                       gpointer) {
        const auto side = std::max(width, height);
        if (side > 4096) {
            gdk_pixbuf_loader_set_size(target, std::max(1, static_cast<int>(width * (4096.0 / side))),
                                       std::max(1, static_cast<int>(height * (4096.0 / side))));
        }
    }), nullptr);
    const bool loaded = gdk_pixbuf_loader_write(loader.get(), bytes.get(), length, nullptr);
    if (!gdk_pixbuf_loader_close(loader.get(), nullptr) || !loaded) {
        return {};
    }
    auto* pixbuf = gdk_pixbuf_loader_get_pixbuf(loader.get());
    if (!pixbuf) {
        return {};
    }
    auto image = std::make_unique<Image>();
    gchar* png = nullptr;
    gsize pngSize = 0;
    if (!gdk_pixbuf_save_to_buffer(pixbuf, &png, &pngSize, "png", nullptr, nullptr)) {
        return {};
    }
    std::unique_ptr<gchar, decltype(&g_free)> buffer(png, &g_free);
    image->setImage(std::string(buffer.get(), pngSize));
    return image;
}

bool append(Drawing& output, JsonObject* item, JsonObject* files) {
    using xoj::util::Matrix;
    const auto type = string(item, "type");
    const auto x = number(item, "x");
    const auto y = number(item, "y");
    const auto w = number(item, "width");
    const auto h = number(item, "height");
    const auto angle = number(item, "angle");
    const auto matrix = Matrix::TRANSLATION(x + w / 2, y + h / 2) * Matrix::ROTATION(angle) *
                        Matrix::TRANSLATION(-w / 2, -h / 2);
    const auto ink = color(string(item, "strokeColor"), Colors::black);
    const double opacity = std::clamp(number(item, "opacity", 100), 0.0, 100.0) / 100;
    if (type == "text" || type == "stickynote") {
        auto text = std::make_unique<Text>();
        text->setText(std::string(string(item, "text")));
        if (text->getText().empty()) {
            return false;
        }
        XojFont font;
        font.setName("Sans");
        font.setSize(std::clamp(number(item, "fontSize", 20), 1.0, 512.0));
        text->setFont(font);
        text->setTransformation(matrix);
        text->setColor(ink);
        if (w > 0 && w <= 100000) {
            text->setWrap(w);
        }
        const auto align = string(item, "textAlign");
        text->setAlignment(align == "center" ? TextAlignment::CENTER :
                           align == "right" ? TextAlignment::RIGHT : TextAlignment::LEFT);
        text->setStickyNote(type == "stickynote");
        output.objects.push_back(std::move(text));
        return true;
    }
    if (type == "image") {
        auto image = loadImage(item, files);
        if (!image || w <= 0 || h <= 0) {
            return false;
        }
        const auto size = image->getNaturalSize();
        if (size.width <= 0 || size.height <= 0) {
            return false;
        }
        image->setTransformation(matrix * Matrix::SCALING(w / size.width, h / size.height));
        output.objects.push_back(std::move(image));
        return true;
    }

    const bool frame = type == "frame" || type == "magicframe";
    auto path = makePath(item, frame ? std::string_view{"rectangle"} : type, w, h);
    if (frame && w > 0 && h > 0 && !string(item, "name").empty()) {
        auto label = std::make_unique<Text>();
        label->setText(std::string(string(item, "name")));
        label->setColor(Colors::black);
        label->setTransformation(matrix * Matrix::TRANSLATION(0, -18));
        output.objects.push_back(std::move(label));
    }
    if (path.size() < 2) {
        return false;
    }
    const double width = std::clamp(number(item, "strokeWidth", 2), .1, 512.0);
    for (auto& point: path) {
        const auto p = matrix * xoj::util::Point<double>{point.x, point.y};
        point = Point(p.x, p.y);
    }

    const auto background = color(string(item, "backgroundColor"), Color{});
    const bool closed = path.front().equalsPos(path.back());
    if (frame || ink.alpha > 0 || (closed && background.alpha > 0)) {
        auto stroke = std::make_unique<Stroke>();
        stroke->setColor(frame ? Color{110, 118, 129} : ink);
        stroke->setWidth(ink.alpha > 0 ? width : 0);
        if (closed && background.alpha > 0) {
            stroke->setFill(255);
        }
        const auto style = string(item, "strokeStyle");
        auto lineStyle = StrokeStyle::parseStyle(style == "dashed" ? "dash" : style == "dotted" ? "dot" : "plain");
        lineStyle.setRoughness(number(item, "roughness"));
        if (auto* seed = member(item, "seed"); seed && JSON_NODE_HOLDS_VALUE(seed) &&
            json_node_get_value_type(seed) == G_TYPE_INT64) {
            const auto value = json_node_get_int(seed);
            if (value > 0 && value <= G_MAXINT) {
                lineStyle.setSketchSeed(static_cast<uint32_t>(value));
            }
        }
        lineStyle.setOpacity(opacity);
        if (type == "arrow") {
            const auto route = boolean(item, "elbowed") ? ArrowStyle::Orthogonal :
                               path.size() > 2 && object(member(item, "roundness")) ? ArrowStyle::Curved :
                                                                                       ArrowStyle::Straight;
            lineStyle.setArrowStyle(ArrowStyle{route, arrowTip(string(item, "startArrowhead")),
                                               member(item, "endArrowhead") ? arrowTip(string(item, "endArrowhead")) :
                                                                               ArrowStyle::Open});
            if (route == ArrowStyle::Orthogonal) {
                if (path.size() > 2) {
                    path = xoj::arrow::roundCorners(path, 14);
                } else {
                    path = xoj::arrow::route(path.front(), path.back(), route, true);
                }
            } else if (route == ArrowStyle::Curved && path.size() > 2) {
                std::vector<Point> waypoints(path.begin() + 1, path.end() - 1);
                path = xoj::arrow::route(path.front(), path.back(), route, true, waypoints);
            }
        }
        lineStyle.setRoundedEdges(closed && object(member(item, "roundness")));
        if (closed && background.alpha > 0) {
            lineStyle.setBackground(background);
        }
        stroke->setLineStyle(lineStyle);
        stroke->setPointVector(std::move(path));
        output.objects.push_back(std::move(stroke));
    }
    return true;
}

Drawing drawing(JsonArray* elements, JsonObject* files) {
    Drawing result;
    std::unordered_map<std::string_view, JsonObject*> frames;
    const auto count = json_array_get_length(elements);
    for (guint i = 0; i < count; ++i) {
        auto* element = object(json_array_get_element(elements, i));
        const auto type = string(element, "type");
        const auto id = string(element, "id");
        if (!id.empty() && (type == "frame" || type == "magicframe") && !boolean(element, "isDeleted")) {
            frames.emplace(id, element);
        }
    }
    for (guint i = 0; i < count; ++i) {
        auto* element = object(json_array_get_element(elements, i));
        if (element && boolean(element, "isDeleted")) {
            continue;
        }
        const auto first = result.objects.size();
        if (!element || !append(result, element, files)) {
            ++result.skipped;
            continue;
        }
        auto frameId = string(element, "frameId");
        if (const auto ownFrame = frames.find(string(element, "id"));
            frameId.empty() && ownFrame != frames.end() && ownFrame->second == element) {
            frameId = ownFrame->first;
        }
        std::unordered_set<std::string_view> visited;
        std::string group;
        while (!frameId.empty() && visited.insert(frameId).second) {
            const auto found = frames.find(frameId);
            if (found == frames.end()) {
                break;
            }
            group = "frame:" + std::string(frameId);
            frameId = string(found->second, "frameId");
        }
        if (group.empty()) {
            if (auto* groups = array(member(element, "groupIds")); groups && json_array_get_length(groups) > 0) {
                auto* node = json_array_get_element(groups, json_array_get_length(groups) - 1);
                if (JSON_NODE_HOLDS_VALUE(node) && json_node_get_value_type(node) == G_TYPE_STRING &&
                    *json_node_get_string(node)) {
                    group = "group:" + std::string(json_node_get_string(node));
                }
            }
        }
        for (size_t index = first; index < result.objects.size(); ++index) {
            result.objects[index]->setObjectGroup(group);
        }
        if (first != result.objects.size()) {
            Element::ObjectLinks links;
            links.id = string(element, "id");
            if (string(element, "type") == "arrow") {
                links.start = string(object(member(element, "startBinding")), "elementId");
                links.end = string(object(member(element, "endBinding")), "elementId");
            }
            result.objects.back()->setObjectLinks(std::move(links));
        }
    }
    return result;
}
}  // namespace

std::optional<Drawing> xoj::excalidraw::parseDrawing(std::string_view data) {
    auto parser = parse(data);
    auto* root = parser ? object(json_parser_get_root(parser.get())) : nullptr;
    const auto type = string(root, "type");
    auto* elements = array(member(root, "elements"));
    if ((type != "excalidraw" && type != "excalidraw/clipboard" && type != "excalidraw-api/clipboard") ||
        !elements) {
        return std::nullopt;
    }
    return drawing(elements, object(member(root, "files")));
}

std::optional<std::vector<LibraryItem>> xoj::excalidraw::parseLibrary(std::string_view data) {
    auto parser = parse(data);
    auto* root = parser ? object(json_parser_get_root(parser.get())) : nullptr;
    if (string(root, "type") != "excalidrawlib") {
        return std::nullopt;
    }
    auto* items = array(member(root, "libraryItems"));
    if (!items) {
        items = array(member(root, "library"));
    }
    if (!items) {
        return std::nullopt;
    }
    std::vector<LibraryItem> result;
    for (guint i = 0; i < json_array_get_length(items); ++i) {
        auto* node = json_array_get_element(items, i);
        auto* item = object(node);
        auto* elements = item ? array(member(item, "elements")) : array(node);
        if (!elements) {
            continue;
        }
        auto* files = object(member(item, "files"));
        if (!files) {
            files = object(member(root, "files"));
        }
        auto content = drawing(elements, files);
        if (!content.objects.empty()) {
            const auto name = string(item, "name");
            result.push_back({std::string(name), std::move(content)});
        }
    }
    return result;
}

#else

std::optional<xoj::excalidraw::Drawing> xoj::excalidraw::parseDrawing(std::string_view) { return std::nullopt; }
std::optional<std::vector<xoj::excalidraw::LibraryItem>> xoj::excalidraw::parseLibrary(std::string_view) {
    return std::nullopt;
}

#endif
