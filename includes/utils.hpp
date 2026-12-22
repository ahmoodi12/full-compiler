#pragma once

#include "error_info.hpp"
#include "compiler_cxt.hpp"

namespace utils {

void error(
    std::string prompt, 
    CompilerCxt &cxt, 
    ErrorLocation *loc = nullptr,
    bool is_warning = false, 
    bool fatal = true, 
    std::vector<std::string> note_info = {}
);

void error(
    ErrorInfo error, 
    CompilerCxt &cxt, 
    bool is_warning = false, 
    bool fatal = true, 
    bool is_note = false
);

std::filesystem::path &validate_path(const std::filesystem::path &path, CompilerCxt &cxt);
std::filesystem::path get_path(std::string filename, CompilerCxt& cxt);
std::string read_file(const std::filesystem::path& path, CompilerCxt& cxt);

std::string visualize_whitespaces(const std::string& s);

std::optional<double> parse_double(std::string_view sv) noexcept;

std::optional<int64_t> parse_int64(std::string_view sv, int base) noexcept;

template <typename Json>
Json& json_get(Json& parent, const char* item, CompilerCxt& cxt) {
    if (!parent.contains(item)) {
        utils::error("Json missing the key: " + std::string(item), cxt, {}, false, true, {"--- JSON ---\n" + parent.dump(4)});
}
    return parent.at(item);
}
}
