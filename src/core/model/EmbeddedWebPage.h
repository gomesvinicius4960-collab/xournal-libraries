#pragma once

#include <cstddef>
#include <memory>
#include <string>

struct EmbeddedWebPage {
    static constexpr size_t MAX_SOURCE_BYTES = 2 * 1024 * 1024;

    std::string html;
    std::string scriptName;
    std::string script;
};

using EmbeddedWebPagePtr = std::shared_ptr<const EmbeddedWebPage>;
