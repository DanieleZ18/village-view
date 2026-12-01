#pragma once
// A tiny test harness for the core library (no third-party test framework).

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace check {

struct Case {
    char const* name;
    void (*fn)();
};

inline std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Registrar {
    Registrar(char const* name, void (*fn)()) { registry().push_back({name, fn}); }
};

// A fresh directory under the system temp folder. Test files are left there, never deleted.
inline std::filesystem::path tempDir() {
    static int counter = 0;
    auto base = std::filesystem::temp_directory_path() / "village-view-tests";
    for (;;) {
        auto dir = base / (std::to_string(std::filesystem::file_time_type::clock::now().time_since_epoch().count()) + "-"
                           + std::to_string(++counter));
        if (!std::filesystem::exists(dir)) {
            std::filesystem::create_directories(dir);
            return dir;
        }
    }
}

inline std::vector<std::string> readLines(std::filesystem::path const& file) {
    std::vector<std::string> lines;
    std::ifstream            in(file, std::ios::binary);
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

// Puts a plain file where a directory is expected, so creating that directory fails.
inline void blockWithFile(std::filesystem::path const& where) { std::ofstream(where, std::ios::binary) << "x"; }

// Moves the blocking file aside (renamed, not deleted).
inline void unblock(std::filesystem::path const& where) {
    std::filesystem::rename(where, std::filesystem::path(where.native() + L".blocked"));
}

} // namespace check

#define CHECK_CAT2(a, b) a##b
#define CHECK_CAT(a, b)  CHECK_CAT2(a, b)

#define TEST_CASE(name)                                                                                                \
    static void            CHECK_CAT(check_fn_, __LINE__)();                                                         \
    static check::Registrar CHECK_CAT(check_reg_, __LINE__)(name, &CHECK_CAT(check_fn_, __LINE__));                  \
    static void            CHECK_CAT(check_fn_, __LINE__)()

#define CHECK(expr)                                                                                                    \
    do {                                                                                                               \
        if (!(expr)) {                                                                                                 \
            ++check::failures();                                                                                       \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr);                                              \
        }                                                                                                              \
    } while (0)

#define CHECK_EQ(a, b)                                                                                                 \
    do {                                                                                                               \
        if (!((a) == (b))) {                                                                                           \
            ++check::failures();                                                                                       \
            std::printf("  FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b);                                       \
        }                                                                                                              \
    } while (0)
