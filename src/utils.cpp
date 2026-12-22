#include "utils.hpp"
#include "ansi_colors.hpp"
#include "compiler_cxt.hpp"

#include <iostream>
#include <fstream>

namespace utils {

void error(
    ErrorInfo error,
    CompilerCxt& cxt,
    bool is_warning,
    bool fatal,
    bool is_note
) {
    if (!cxt.show_warnings && is_warning)
        return;

    // Determine message type and color
    const char* label;
    const char* color;

    if (is_note) {
        label = "note";
        color = ansiColors::orange;
    }
    else if (is_warning) {
        label = "Warning";
        color = ansiColors::yellow;
    }
    else {
        label = "Error";
        color = fatal
            ? ansiColors::bright_red
            : ansiColors::orange;
    }

    std::cerr << color << label;

    // File information
    if (cxt.current_file && !cxt.current_file->empty()) {
        std::cerr << ansiColors::reset
                  << " in file '"
                  << ansiColors::bright_cyan
                  << ansiColors::underline
                  << cxt.current_file->string();

        if (error.loc.line >= 0 && error.loc.column >= 0) {
            std::cerr << ":"
                      << error.loc.line
                      << ":"
                      << error.loc.column;
        }

        std::cerr << ansiColors::reset << "'";
    }

    // Main message
    std::cerr << ansiColors::reset << ":\n"
              << ansiColors::bright_blue
              << ">> "
              << error.message
              << " <<\n\n"
              << ansiColors::reset;

    // Context notes
    for (const auto& note : error.context) {
        utils::error(note, cxt, is_warning, fatal, true);
    }

    if (!is_warning && !is_note && fatal) {
        std::exit(1);
    }
}

void error(
    std::string prompt,
    CompilerCxt& cxt,
    ErrorLocation* loc,
    bool is_warning,
    bool fatal,
    std::vector<std::string> note_info
) {
    ErrorInfo info;

    info.message = std::move(prompt);

    if (loc)
        info.loc = *loc;

    for (const auto& note : note_info) {
        info.context.push_back(ErrorInfo{note, info.loc});
    }

    utils::error(info, cxt, is_warning, fatal);
}

std::filesystem::path &validate_path(const std::filesystem::path &path, CompilerCxt &cxt)
{
    if (!std::filesystem::exists(path)) {
        utils::error("path does not exist: " + path.string(), cxt);
    }
    return const_cast<std::filesystem::path&>(path);
}

std::filesystem::path get_path(std::string filename, CompilerCxt& cxt) {
    std::filesystem::path path(filename);

    if (path.is_relative()) {
        path = std::filesystem::current_path() / path;
    }

    if (!std::filesystem::exists(path)) {
        utils::error("path does not exist: " + path.string(), cxt);
    }

    return path;
}

std::string read_file(const std::filesystem::path& path, CompilerCxt& cxt) {
    std::ifstream file(path, std::ios::binary);

    if (!file) {
        utils::error("Failed to open file: " + path.string(), cxt);
    }

    return std::string(
        std::istreambuf_iterator<char>(file),
        std::istreambuf_iterator<char>()
    );
}

std::string visualize_whitespaces(const std::string& s) {
    std::string out;
    out.reserve(s.size());

    for (unsigned char c : s) {
        switch (c) {
            case '\n': out += "\\n"; break;
            case '\t': out += "\\t"; break;
            case '\r': out += "\\r"; break;

            case ' ':  out += "#"; break;

            default:
                out += c;
                break;
        }
    }
    return out;
}

std::optional<double> parse_double(std::string_view sv) noexcept {
    double value = 0.0;
    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value);

    if (ec == std::errc() && ptr == sv.data() + sv.size()) {
        return value;
    }
    return std::nullopt;
}
std::optional<int64_t> parse_int64(std::string_view sv, int base = 10) noexcept {
    int64_t value = 0;
    auto [ptr, ec] = std::from_chars(sv.data(), sv.data() + sv.size(), value, base);

    if (ec == std::errc() && ptr == sv.data() + sv.size()) {
        return value;
    }
    return std::nullopt;
}
}