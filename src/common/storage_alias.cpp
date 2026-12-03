#include "syncer/storage_alias.hpp"

#include "syncer/error.hpp"
#include "syncer/manifest.hpp"

#include <algorithm>
#include <cctype>
#include <system_error>
#include <vector>

namespace syncer {
namespace {

bool ascii_iequals(std::string_view left, std::string_view right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
        return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
    });
}

std::string utf8_name(const std::filesystem::path& name) {
    const auto value = name.u8string();
    return std::string(value.begin(), value.end());
}

std::filesystem::path path_from_utf8(std::string_view value) {
    return std::filesystem::path(std::u8string(value.begin(), value.end()));
}

}

std::optional<RemovableStorageAlias> parse_removable_storage_alias(std::string_view path) {
    if (path.empty() || path.front() != '[') return std::nullopt;
    constexpr std::string_view usage =
        "start the Android destination with [sdcard] or [sdcardN] followed by a folder, such as [sdcard]/Music";
    const auto close = path.find(']');
    constexpr std::string_view keyword = "sdcard";
    if (close == path.npos || close < 1 + keyword.size())
        throw Error(ExitCode::safety, std::string(usage));
    const auto token = path.substr(1, close - 1);
    for (std::size_t index = 0; index < keyword.size(); ++index)
        if (std::tolower(static_cast<unsigned char>(token[index])) != keyword[index])
            throw Error(ExitCode::safety, std::string(usage));
    RemovableStorageAlias alias;
    const auto digits = token.substr(keyword.size());
    if (!digits.empty()) {
        if (digits.front() == '0' || digits.size() > 2 ||
            !std::all_of(digits.begin(), digits.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
            throw Error(ExitCode::safety, std::string(usage));
        for (const auto digit : digits) alias.card = alias.card * 10 + static_cast<std::size_t>(digit - '0');
    }
    auto rest = path.substr(close + 1);
    if (!rest.empty() && rest.front() != '/') throw Error(ExitCode::safety, std::string(usage));
    while (!rest.empty() && rest.front() == '/') rest.remove_prefix(1);
    while (!rest.empty() && rest.back() == '/') rest.remove_suffix(1);
    if (rest.empty())
        throw Error(ExitCode::safety,
                    "add a folder after " + std::string(path.substr(0, close + 1)) +
                    "; the SD card root itself cannot be a destination");
    if (!valid_relative_path(rest))
        throw Error(ExitCode::safety, "the folder after " + std::string(path.substr(0, close + 1)) +
                                          " must not contain empty, '.', or '..' components");
    alias.relative = std::string(rest);
    return alias;
}

std::filesystem::path resolve_removable_storage_folder(const std::filesystem::path& card_root,
                                                       std::string_view relative) {
    auto current = card_root;
    bool missing{};
    std::size_t start{};
    while (start <= relative.size()) {
        const auto end = relative.find('/', start);
        const auto component = relative.substr(start, end == relative.npos ? relative.npos : end - start);
        start = end == relative.npos ? relative.size() + 1 : end + 1;
        if (missing) { current /= path_from_utf8(component); continue; }

        std::error_code error;
        // A missing folder or a non-folder ends matching; later root validation reports the real problem.
        const auto status = std::filesystem::status(current, error);
        if (error == std::errc::no_such_file_or_directory || (!error && !std::filesystem::is_directory(status))) {
            missing = true;
            current /= path_from_utf8(component);
            continue;
        }
        if (error) throw Error(ExitCode::safety, "cannot inspect SD card folder " + utf8_name(current));
        std::filesystem::directory_iterator entries(current, error), finish;
        if (error) throw Error(ExitCode::safety, "cannot inspect SD card folder " + utf8_name(current));
        std::optional<std::filesystem::path> exact;
        std::vector<std::filesystem::path> folded;
        for (; entries != finish; entries.increment(error)) {
            if (error) throw Error(ExitCode::safety, "cannot inspect SD card folder " + utf8_name(current));
            const auto name = entries->path().filename();
            const auto text = utf8_name(name);
            if (text == component) exact = name;
            else if (ascii_iequals(text, component)) folded.push_back(name);
        }
        if (exact) current /= *exact;
        else if (folded.size() == 1) current /= folded.front();
        else if (folded.empty()) { missing = true; current /= path_from_utf8(component); }
        else throw Error(ExitCode::safety, "SD card folder " + utf8_name(current) + " has several entries named " +
                                               std::string(component) + " that differ only in case");
    }
    return current;
}

}
