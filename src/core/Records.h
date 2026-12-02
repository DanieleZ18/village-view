#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

namespace vv {

// dataDir / <sanitized world name> / <fileName>
// worldName and fileName are UTF-8. Characters Windows does not allow in file names become '_';
// leading/trailing spaces and dots are dropped; an empty result becomes "world".
std::filesystem::path worldFile(std::filesystem::path const& dataDir, std::string_view worldName, std::string_view fileName);

// dataDir / <sanitized world name> / <stream>.jsonl
std::filesystem::path recordFile(std::filesystem::path const& dataDir, std::string_view worldName, std::string_view stream);

// One JSON value per file (per-world state such as test results). Empty when the file is missing or not JSON.
std::optional<nlohmann::json> readJsonFile(std::filesystem::path const& file);
// Written to <file>.tmp first and then renamed over the file, so a crash never leaves half a file. False on failure.
bool writeJsonFile(std::filesystem::path const& file, nlohmann::json const& value);

// Appends one JSON object per line. Writes nothing while no world is set.
// A failed write reports through onError once; the next successful write re-arms the report.
class JsonlSink {
public:
    JsonlSink(std::filesystem::path dataDir, std::function<void(std::string const&)> onError);

    void setWorld(std::optional<std::string> worldName);
    bool write(std::string_view stream, nlohmann::json const& obj);

private:
    std::filesystem::path                   mDataDir;
    std::function<void(std::string const&)> mOnError;
    std::optional<std::string>              mWorld;
    bool                                    mFailing = false;
};

} // namespace vv
