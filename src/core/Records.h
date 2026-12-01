#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

namespace vv {

// dataDir / <sanitized world name> / <stream>.jsonl
// worldName is UTF-8. Characters Windows does not allow in file names become '_';
// leading/trailing spaces and dots are dropped; an empty result becomes "world".
std::filesystem::path recordFile(std::filesystem::path const& dataDir, std::string_view worldName, std::string_view stream);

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
