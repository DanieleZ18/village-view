#include "core/Records.h"

#include <fstream>
#include <system_error>

namespace vv {

namespace {

bool isForbidden(unsigned char c) {
    if (c < 0x20) return true;
    switch (c) {
    case '<':
    case '>':
    case ':':
    case '"':
    case '/':
    case '\\':
    case '|':
    case '?':
    case '*':
        return true;
    default:
        return false;
    }
}

std::string cleanName(std::string_view raw) {
    std::string s;
    s.reserve(raw.size());
    for (unsigned char c : raw) s.push_back(isForbidden(c) ? '_' : static_cast<char>(c));
    auto        keep = [](char c) { return c != ' ' && c != '.'; };
    std::size_t b = 0, e = s.size();
    while (b < e && !keep(s[b])) ++b;
    while (e > b && !keep(s[e - 1])) --e;
    s = s.substr(b, e - b);
    return s.empty() ? std::string("world") : s;
}

std::filesystem::path fromUtf8(std::string_view s) {
    return std::filesystem::path(std::u8string(reinterpret_cast<char8_t const*>(s.data()), s.size()));
}

} // namespace

std::filesystem::path worldFile(std::filesystem::path const& dataDir, std::string_view worldName, std::string_view fileName) {
    return dataDir / fromUtf8(cleanName(worldName)) / fromUtf8(fileName);
}

std::filesystem::path recordFile(std::filesystem::path const& dataDir, std::string_view worldName, std::string_view stream) {
    return worldFile(dataDir, worldName, std::string(stream) + ".jsonl");
}

std::optional<nlohmann::json> readJsonFile(std::filesystem::path const& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) return std::nullopt;
    auto value = nlohmann::json::parse(in, nullptr, false);
    if (value.is_discarded()) return std::nullopt;
    return value;
}

bool writeJsonFile(std::filesystem::path const& file, nlohmann::json const& value) {
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec) return false;
    auto tmp = file;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out << value.dump(1, ' ', false, nlohmann::json::error_handler_t::replace) << '\n';
        if (!out) return false;
    }
    std::filesystem::rename(tmp, file, ec);
    return !ec;
}

JsonlSink::JsonlSink(std::filesystem::path dataDir, std::function<void(std::string const&)> onError)
: mDataDir(std::move(dataDir)),
  mOnError(std::move(onError)) {}

void JsonlSink::setWorld(std::optional<std::string> worldName) { mWorld = std::move(worldName); }

bool JsonlSink::write(std::string_view stream, nlohmann::json const& obj) {
    if (!mWorld) return false;
    auto            file = recordFile(mDataDir, *mWorld, stream);
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    bool ok = !ec;
    if (ok) {
        std::ofstream out(file, std::ios::binary | std::ios::app);
        if (out) out << obj.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) << '\n';
        ok = static_cast<bool>(out);
    }
    if (ok) {
        mFailing = false;
        return true;
    }
    if (!mFailing && mOnError) mOnError(std::string(stream));
    mFailing = true;
    return false;
}

} // namespace vv
