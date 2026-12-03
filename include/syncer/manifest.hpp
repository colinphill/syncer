#pragma once

#include "syncer/glob.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace syncer {

enum class EntryType : std::uint8_t { file = 1, directory = 2, other = 3 };

struct ManifestEntry {
    std::string path;
    EntryType type{EntryType::file};
    std::uint64_t size{};
    std::int64_t modified_seconds{};
    bool operator==(const ManifestEntry&) const = default;
};

using Manifest = std::unordered_map<std::string, ManifestEntry>;
using PathSet = std::unordered_set<std::string>;

// Destination filesystems that store local time (FAT, exFAT without a valid UTC offset)
// reinterpret stored times when the device's daylight-saving offset changes.
inline constexpr std::uint64_t kDaylightSavingShiftSeconds = 3600;

enum class PlanAction {
    create_directory,
    replace_with_directory,
    add_file,
    update_file,
    replace_with_file,
    delete_file,
    delete_directory,
    delete_other,
    record_timestamp
};

struct PlannedChange {
    ManifestEntry entry;
    PlanAction action{};
    std::string reason;
};

struct SyncPlan {
    std::vector<PlannedChange> directories;
    std::vector<PlannedChange> files;
    std::vector<PlannedChange> deletions;
    // Unchanged files whose destination time is not yet in the timestamp catalog. Recording
    // them transfers no file data; it pins their comparison time against filesystem drift.
    std::vector<PlannedChange> timestamps;
    std::uint64_t transfer_bytes{};
};

struct DestinationPrecondition {
    std::string path;
    bool exists{};
    ManifestEntry entry;
};

[[nodiscard]] SyncPlan make_plan(const Manifest& source, const Manifest& destination,
                                 const GlobSet& exclusions, bool delete_extras,
                                 std::uint64_t mtime_tolerance_seconds = 60,
                                 const PathSet& untracked_destination_times = {});
[[nodiscard]] bool valid_relative_path(std::string_view path);
[[nodiscard]] std::size_t path_depth(std::string_view path);

// A device path that starts with "[sdcard]" or "[sdcardN]" (N >= 1, case-insensitive), followed by
// a folder below that removable volume. The server substitutes the volume's mount point.
struct RemovableStorageAlias {
    std::size_t card{};    // 1-based card number (1-99); 0 for "[sdcard]", which requires exactly one card
    std::string relative;  // folder below the card root, already validated as a relative path
};
// Returns nullopt when the path does not start with '['. Throws Error(safety) for a malformed alias.
[[nodiscard]] std::optional<RemovableStorageAlias> parse_removable_storage_alias(std::string_view path);

}
