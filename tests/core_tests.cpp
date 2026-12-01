#include "check.h"

#include "core/Records.h"

using check::blockWithFile;
using check::readLines;
using check::tempDir;
using check::unblock;

namespace fs = std::filesystem;

static fs::path u8(char const* s) {
    std::string_view v(s);
    return fs::path(std::u8string(reinterpret_cast<char8_t const*>(v.data()), v.size()));
}

TEST_CASE("recordFile splits by world and cleans names") {
    auto p = vv::recordFile("D:/x", "a/b:c?", "golems");
    CHECK_EQ(p, fs::path("D:/x") / "a_b_c_" / "golems.jsonl");
    CHECK_EQ(vv::recordFile("D:/x", "  . ", "s").parent_path().filename(), fs::path("world"));
    CHECK_EQ(vv::recordFile("D:/x", "测试世界", "claims"), fs::path("D:/x") / u8("测试世界") / "claims.jsonl");
}

TEST_CASE("JsonlSink writes nothing outside a world and reports a failure once") {
    auto dir    = tempDir();
    int  errors = 0;
    vv::JsonlSink sink(dir, [&](std::string const&) { ++errors; });
    CHECK(!sink.write("golems", {{"t", 1}, {"kind", "spawn"}}));
    CHECK_EQ(errors, 0);

    sink.setWorld("w");
    blockWithFile(dir / "w");
    CHECK(!sink.write("golems", {{"t", 2}, {"kind", "spawn"}}));
    CHECK(!sink.write("golems", {{"t", 3}, {"kind", "spawn"}}));
    CHECK_EQ(errors, 1);

    unblock(dir / "w");
    CHECK(sink.write("golems", {{"t", 4}, {"kind", "spawn"}}));
    auto lines = readLines(dir / "w" / "golems.jsonl");
    CHECK_EQ(lines.size(), 1u);
    CHECK(!lines.empty() && nlohmann::json::parse(lines[0])["t"] == 4);

    blockWithFile(dir / "w2");
    sink.setWorld("w2");
    CHECK(!sink.write("golems", {{"t", 5}, {"kind", "spawn"}}));
    CHECK_EQ(errors, 2);
}

int main() {
    int passed = 0, failed = 0;
    for (auto const& c : check::registry()) {
        int before = check::failures();
        c.fn();
        if (check::failures() == before) {
            ++passed;
        } else {
            ++failed;
            std::printf("FAILED: %s\n", c.name);
        }
    }
    std::printf("core-tests: %d passed, %d failed\n", passed, failed);
    return failed == 0 ? 0 : 1;
}
