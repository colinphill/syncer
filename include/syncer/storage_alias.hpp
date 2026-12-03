#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace syncer {

// A device path that starts with "[sdcard]" or "[sdcardN]" (N >= 1, case-insensitive), followed by
// a folder below that removable volume. The server substitutes the volume's mount point.
struct RemovableStorageAlias {
    std::size_t card{};    // 1-based card number (1-99); 0 for "[sdcard]", which requires exactly one card
    std::string relative;  // folder below the card root, already validated as a relative path
};

// Returns nullopt when the path does not start with '['. Throws Error(safety) for a malformed alias.
[[nodiscard]] std::optional<RemovableStorageAlias> parse_removable_storage_alias(std::string_view path);

// Resolves an alias's validated relative folder below card_root, matching each existing component
// ASCII-case-insensitively and returning the name as stored on the card, so differently cased spellings
// select (and lock) the same folder. An exact-case match wins; otherwise exactly one case-insensitive
// match is required. From the first missing component on, the remaining components are kept as typed.
[[nodiscard]] std::filesystem::path resolve_removable_storage_folder(const std::filesystem::path& card_root,
                                                                     std::string_view relative);

}
