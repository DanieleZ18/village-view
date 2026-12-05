#include "core/IronFarmStats.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <set>
#include <tuple>

namespace vv::ifd {

namespace {

std::string join(std::vector<std::string> const& parts, std::string const& sep) {
    std::string out;
    for (std::size_t i = 0; i < parts.size(); ++i) {
        if (i) out += sep;
        out += parts[i];
    }
    return out;
}

std::optional<std::array<int, 4>> cellBox(std::vector<std::pair<int, int>> const& cells) {
    if (cells.empty()) return std::nullopt;
    std::array<int, 4> b{cells[0].first, cells[0].first, cells[0].second, cells[0].second};
    for (auto const& [x, z] : cells) {
        b[0] = std::min(b[0], x);
        b[1] = std::max(b[1], x);
        b[2] = std::min(b[2], z);
        b[3] = std::max(b[3], z);
    }
    return b;
}

} // namespace

long long jsRound(double v) { return static_cast<long long>(std::floor(v + 0.5)); }

double round1(double v) { return static_cast<double>(jsRound(v * 10)) / 10; }

double ticksToSec(std::uint64_t ticks) { return static_cast<double>(jsRound(static_cast<double>(ticks) / 2)) / 10; }

std::string fmtDur(double s) {
    auto m = static_cast<long long>(std::floor(s / 60));
    if (m) return std::format("{} 分 {} 秒", m, jsRound(std::fmod(s, 60)));
    return std::format("{} 秒", jsRound(s));
}

double avg(std::vector<double> const& a) {
    if (a.empty()) return 0;
    double sum = 0;
    for (double v : a) sum += v;
    return round1(sum / static_cast<double>(a.size()));
}

int spotKind(double x, double z) {
    double fx = x - std::floor(x), fz = z - std::floor(z);
    if (std::abs(fx - 0.5) < 0.15 && std::abs(fz - 0.5) < 0.15) return 0;
    if (std::min(fx, 1 - fx) < 0.15 && std::min(fz, 1 - fz) < 0.15) return 1;
    return 2;
}

ContainerSum sumContainers(std::vector<ContainerRow> const& rows) {
    auto key = [](BlockPos const& p) { return std::tuple(p.x, p.y, p.z); };
    std::set<std::tuple<int, int, int>> skip;
    for (auto const& a : rows) {
        if (skip.contains(key(a.pos)) || a.info.size != 54) continue;
        for (auto const& b : rows) {
            if (&b == &a || skip.contains(key(b.pos)) || b.info.size != 54 || b.info.sig != a.info.sig) continue;
            if (b.pos.y == a.pos.y && std::abs(b.pos.x - a.pos.x) + std::abs(b.pos.z - a.pos.z) == 1) skip.insert(key(b.pos));
        }
    }
    ContainerSum s;
    for (auto const& r : rows) {
        if (skip.contains(key(r.pos))) continue;
        s.iron  += r.info.iron;
        s.poppy += r.info.poppy;
    }
    s.n = static_cast<int>(rows.size() - skip.size());
    return s;
}

double segSec(Segment const& s, std::uint64_t now) {
    double end = static_cast<double>(s.t1.value_or(now));
    return std::max(0.0, (end - static_cast<double>(s.t0) - static_cast<double>(s.paused)) / 20);
}

Result summarize(Segment const& s, std::uint64_t now, std::string at) {
    double sc = segSec(s, now);
    Result r;
    r.label   = s.label;
    r.sec     = jsRound(sc);
    r.spawned = s.spawned;
    r.died    = s.died;
    r.outside = s.outside;
    if (!s.killT.empty()) r.kill = avg(s.killT);
    r.rings = s.rings;
    r.frac  = s.frac;
    if (s.real && sc > 0) r.full = jsRound(static_cast<double>(s.full) / 20 / sc * 100);
    r.cap    = s.cap;
    r.paused = jsRound(static_cast<double>(s.paused) / 20);
    r.note   = s.note;
    r.cells  = s.cells;
    r.size   = s.size;
    r.wet    = s.wet;
    r.at     = std::move(at);
    r.blocks = s.blocks;
    r.cols   = s.cols;
    r.ys     = s.ys;
    return r;
}

std::string tLine(Result const& r, int tx, int tz) {
    std::string per;
    if (r.spawned) {
        per = std::format(
            "（{} 秒一只，每小时约 {} 只）",
            round1(static_cast<double>(r.sec) / r.spawned),
            jsRound(static_cast<double>(r.spawned) * 3600 / static_cast<double>(std::max(1LL, r.sec)))
        );
    }
    std::string kt   = r.kill ? std::format("，出生到死平均 {} 秒", *r.kill) : std::string();
    std::string full = r.full ? std::format("，名额 {} 只占满 {}% 的时间", std::max(1, r.cap), *r.full) : std::string();
    std::vector<std::string> ringParts;
    for (auto const& [k, v] : r.rings) ringParts.push_back(std::format("{}格 {}", k, v));
    std::string ring = join(ringParts, "、");
    std::string fr   = r.spawned
                         ? std::format("；出生点在方块正中 {}、角上 {}、别处 {}", r.frac.mid, r.frac.corner, r.frac.other)
                         : std::string();
    std::string box;
    if (auto b = cellBox(r.cells)) box = std::format("；刷出来的范围 x {}～{}、z {}～{}", tx + (*b)[0], tx + (*b)[1], tz + (*b)[2], tz + (*b)[3]);
    return std::format("{}：{}，刷出 {} 只{}", r.label, fmtDur(static_cast<double>(r.sec)), r.spawned, per)
         + (r.outside ? std::format("，其中 {} 只不在平台上", r.outside) : std::string()) + kt + full
         + (ring.empty() ? std::string() : "；离中心几格：" + ring) + box + fr
         + (r.paused ? "；人离开暂停了 " + fmtDur(static_cast<double>(r.paused)) : std::string())
         + (r.note.empty() ? std::string() : "；" + r.note) + (r.at.empty() ? std::string() : "（" + r.at + " 结束）");
}

std::string tHead(std::string const& label, int size, bool wet) {
    std::string tag, vill, kill;
    bool        broke = false;
    std::size_t from  = 0;
    std::string const sep = "｜";
    while (from <= label.size()) {
        auto        cut  = label.find(sep, from);
        std::string part = label.substr(from, cut == std::string::npos ? std::string::npos : cut - from);
        from             = cut == std::string::npos ? label.size() + 1 : cut + sep.size();
        if (part.size() >= 2 && part[0] == 'T' && part[1] >= '0' && part[1] <= '9') {
            tag = part;
        } else if (part.starts_with("村民 ")) {
            vill = part.substr(std::string("村民 ").size()) + " 个村民";
        } else if (part.starts_with("平台")) {
            continue;
        } else if (part == "拆了中心床") {
            broke = true;
        } else if (part.find("灵魂营火") != std::string::npos) { // 12-05, before the plain campfire it contains
            kill = "灵魂营火";
        } else if (part.find("营火") != std::string::npos) {
            kill = "营火";
        } else if (part.find("清掉") != std::string::npos) {
            kill = "刷出来就清掉";
        } else if (part.find("岩浆") != std::string::npos) {
            kill = "岩浆";
        }
    }
    std::string plat = std::format("{}×{} {}", size, size, wet ? "带水" : "不带水");
    std::vector<std::string> what;
    if (tag == "T5") {
        what.push_back(plat);
    } else if (tag == "T7") {
        what.push_back(broke ? std::string("拆了中心床") : plat);
    } else if (tag == "T9") {
        what.push_back("方块");
    } else if (tag == "T4" || tag == "T6") {
        if (!vill.empty()) what.push_back(vill);
        if (kill == "灵魂营火") what.push_back(kill); // T6 runs a campfire and a soul campfire segment per villager count
    } else {
        if (!vill.empty()) what.push_back(vill);
        if (size != 19 || !wet) what.push_back(plat);
        if (!kill.empty() && kill != "岩浆") what.push_back(kill);
        if (broke) what.push_back("拆了中心床");
    }
    std::string rest = join(what, "，");
    if (tag.empty()) return rest;
    return rest.empty() ? tag : tag + " " + rest;
}

std::string tLineShort(Result const& r) {
    std::string line = std::format("{}：{} {} 只", tHead(r.label, r.size, r.wet), fmtDur(static_cast<double>(r.sec)), r.spawned);
    if (r.spawned) line += std::format("，每小时 {}", jsRound(static_cast<double>(r.spawned) * 3600 / static_cast<double>(std::max(1LL, r.sec))));
    // 12-05: segments where golems really die say the average spawn-to-death time (T0-b compares it between 1x and 20x).
    if (r.kill) line += std::format("，出生到死 {} 秒", *r.kill);
    if (r.paused) line += "，暂停了 " + fmtDur(static_cast<double>(r.paused));
    std::size_t       from = 0;
    std::string const sep  = "；";
    while (!r.note.empty() && from <= r.note.size()) {
        auto        cut  = r.note.find(sep, from);
        std::string part = r.note.substr(from, cut == std::string::npos ? std::string::npos : cut - from);
        from             = cut == std::string::npos ? r.note.size() + 1 : cut + sep.size();
        if (!part.empty()) line += "，" + (part.find("作废") != std::string::npos ? std::string("作废") : part);
    }
    return line;
}

std::string centerVerdict(std::vector<Result> const& results, int tx, int tz) {
    int segs = 0, n = 0, north = 0, south = 0, odd = 0;
    for (auto const& r : results) {
        if (r.size != 19 || r.label.starts_with("T7")) continue;
        ++segs;
        for (auto const& [dx, dz] : r.cells) {
            ++n;
            if (dz == -9) ++north;
            if (dz == 8) ++south;
            if (std::abs(dx) == 9 || dz == 9) ++odd;
        }
    }
    if (!n) return "中心在不在枕头上：还没有 19×19 的数据，先跑 t_auto_a";
    std::string v = south && !north ? std::format("中心在床头 ({}, {})，测试村摆对了", tx, tz)
                  : north && !south ? std::format("中心在床脚 ({}, {})，和资料、刷铁机那期都对不上", tx, tz - 1)
                  : !north && !south ? std::string("还看不出，再多跑几段")
                                     : std::string("两边都有，中心中途可能挪过");
    return std::format("中心在不在枕头上：19×19 的 {} 段共 {} 只，最北 z={} 刷了 {} 只，最南 z={} 刷了 {} 只", segs, n, tz - 9, north, tz + 8, south)
         + (odd ? std::format("，边上 x={}、x={} 或 z={} 刷了 {} 只", tx - 9, tx + 9, tz + 9, odd) : std::string()) + "，" + v;
}

nlohmann::json toJson(Result const& r) {
    nlohmann::json rings = nlohmann::json::object();
    for (auto const& [k, v] : r.rings) rings[std::to_string(k)] = v;
    nlohmann::json cells = nlohmann::json::array();
    for (auto const& [x, z] : r.cells) cells.push_back({x, z});
    nlohmann::json j = {
        {"label",   r.label                                                                  },
        {"sec",     r.sec                                                                    },
        {"spawned", r.spawned                                                                },
        {"died",    r.died                                                                   },
        {"outside", r.outside                                                                },
        {"kill",    r.kill ? nlohmann::json(*r.kill) : nlohmann::json()                      },
        {"rings",   rings                                                                    },
        {"frac",    {{"mid", r.frac.mid}, {"corner", r.frac.corner}, {"other", r.frac.other}}},
        {"full",    r.full ? nlohmann::json(*r.full) : nlohmann::json()                      },
        {"cap",     r.cap                                                                    },
        {"paused",  r.paused                                                                 },
        {"note",    r.note                                                                   },
        {"cells",   cells                                                                    },
        {"size",    r.size                                                                   },
        {"wet",     r.wet                                                                    },
        {"at",      r.at                                                                     },
    };
    if (r.blocks) j["blocks"] = true; // T9 only: older rows stay as they were
    if (r.blocks || !r.cols.empty()) { // T9, T13 (12-05)
        nlohmann::json cols = nlohmann::json::array();
        for (auto const& [c, n] : r.cols) cols.push_back({c.first, c.second, n});
        j["cols"] = cols;
    }
    if (!r.ys.empty()) { // small village (12-05)
        nlohmann::json ys = nlohmann::json::object();
        for (auto const& [y, n] : r.ys) ys[std::to_string(y)] = n;
        j["ys"] = ys;
    }
    return j;
}

Result resultFromJson(nlohmann::json const& j) {
    Result r;
    if (!j.is_object()) return r;
    r.label   = j.value("label", std::string());
    r.sec     = j.value("sec", 0LL);
    r.spawned = j.value("spawned", 0);
    r.died    = j.value("died", 0);
    r.outside = j.value("outside", 0);
    if (j.contains("kill") && j["kill"].is_number()) r.kill = j["kill"].get<double>();
    if (j.contains("rings") && j["rings"].is_object()) {
        for (auto const& [k, v] : j["rings"].items()) {
            if (v.is_number_integer()) r.rings[std::stoi(k)] = v.get<int>();
        }
    }
    if (j.contains("frac") && j["frac"].is_object()) {
        r.frac.mid    = j["frac"].value("mid", 0);
        r.frac.corner = j["frac"].value("corner", 0);
        r.frac.other  = j["frac"].value("other", 0);
    }
    if (j.contains("full") && j["full"].is_number()) r.full = j["full"].get<long long>();
    r.cap    = j.value("cap", 0);
    r.paused = j.value("paused", 0LL);
    r.note   = j.value("note", std::string());
    if (j.contains("cells") && j["cells"].is_array()) {
        for (auto const& c : j["cells"]) {
            if (c.is_array() && c.size() == 2) r.cells.emplace_back(c[0].get<int>(), c[1].get<int>());
        }
    }
    r.size = j.value("size", 19);
    r.wet  = j.value("wet", true);
    r.at   = j.value("at", std::string());
    r.blocks = j.value("blocks", false);
    if (j.contains("cols") && j["cols"].is_array()) {
        for (auto const& c : j["cols"]) {
            if (c.is_array() && c.size() == 3) r.cols[{c[0].get<int>(), c[1].get<int>()}] += c[2].get<int>();
        }
    }
    if (j.contains("ys") && j["ys"].is_object()) {
        for (auto const& [k, v] : j["ys"].items()) {
            if (v.is_number_integer()) r.ys[std::stoi(k)] = v.get<int>();
        }
    }
    return r;
}

BlockStats blockStats(
    std::map<std::pair<int, int>, int> const& cols,
    std::span<BlockSpot const>               spots,
    std::span<std::string_view const>        names,
    int                                      blank,
    int                                      range,
    int                                      hole
) {
    BlockStats st;
    auto       at = [&](int dx, int dz) {
        auto it = cols.find({dx, dz});
        return it == cols.end() ? 0 : it->second;
    };
    auto inArea = [&](int dx, int dz) {
        return std::max(std::abs(dx), std::abs(dz)) <= range && std::max(std::abs(dx), std::abs(dz)) > hole;
    };
    for (auto const& [c, n] : cols) {
        if (inArea(c.first, c.second)) st.total += n;
    }
    int countCells = 0;
    for (int dx = -range; dx <= range; ++dx) {
        for (int dz = -range; dz <= range; ++dz) {
            if (!inArea(dx, dz)) continue;
            ++countCells;
            bool open = std::all_of(spots.begin(), spots.end(), [&](BlockSpot const& b) {
                return b.kind == blank || std::max(std::abs(dx - b.dx), std::abs(dz - b.dz)) >= 2;
            });
            if (!open) continue;
            ++st.openCells;
            st.openGolems += at(dx, dz);
        }
    }
    st.perCell = st.openCells ? static_cast<double>(st.openGolems) / st.openCells : 0;
    st.rows.resize(names.size());
    for (std::size_t k = 0; k < names.size(); ++k) st.rows[k].name = std::string(names[k]);
    for (auto const& b : spots) {
        if (b.kind < 0 || b.kind >= static_cast<int>(st.rows.size())) continue;
        auto& row = st.rows[b.kind];
        ++row.spots;
        for (int a = -1; a <= 1; ++a) {
            for (int c = -1; c <= 1; ++c) row.grid[(c + 1) * 3 + (a + 1)] += at(b.dx + a, b.dz + c);
        }
    }
    int minSpots = 0;
    for (auto& row : st.rows) {
        row.self    = row.grid[4];
        row.near    = 0;
        for (int i = 0; i < 9; ++i) row.near += i == 4 ? 0 : row.grid[i];
        row.selfExp = round1(st.perCell * row.spots);
        row.nearExp = round1(st.perCell * row.spots * 8);
        if (row.spots && (!minSpots || row.spots < minSpots)) minSpots = row.spots;
    }
    if (minSpots && st.openCells) {
        // Enough when perCell * minSpots >= kBlockEnough, i.e. open golems >= kBlockEnough * openCells / minSpots.
        int need  = static_cast<int>(std::ceil(kBlockEnough * st.openCells / minSpots - 1e-9));
        st.enough = st.openGolems >= need;
        if (!st.enough) {
            double ratio = st.openGolems ? static_cast<double>(st.total) / st.openGolems : static_cast<double>(countCells) / st.openCells;
            st.more      = static_cast<int>(std::ceil((need - st.openGolems) * ratio - 1e-9));
        }
    }
    return st;
}

std::vector<std::string> blockLines(BlockStats const& s, int segments) {
    std::vector<std::string> out;
    out.push_back(
        segments > 1 ? std::format("T9 方块：{} 段一共 {} 只，每种是 3 处加起来", segments, s.total)
                     : std::format("T9 方块：一共 {} 只，每种是 3 处加起来", s.total)
    );
    for (auto const& r : s.rows) {
        out.push_back(std::format("{}：自己那格 {} 只，周围 8 格 {} 只，平均该有 {} 和 {}", r.name, r.self, r.near, r.selfExp, r.nearExp));
    }
    out.push_back(std::format("空地 {} 格刷了 {} 只，每格 {} 只", s.openCells, s.openGolems, round1(s.perCell)));
    out.push_back(s.enough ? std::string("样本够了") : std::format("样本还不够，大约还要刷 {} 只", s.more));
    return out;
}

nlohmann::json toJson(BlockStats const& s) {
    nlohmann::json rows = nlohmann::json::array();
    for (auto const& r : s.rows) {
        rows.push_back({
            {"name",    r.name   },
            {"spots",   r.spots  },
            {"self",    r.self   },
            {"near",    r.near   },
            {"selfExp", r.selfExp},
            {"nearExp", r.nearExp},
            {"grid",    r.grid   },
        });
    }
    return {
        {"total",      s.total               },
        {"openCells",  s.openCells           },
        {"openGolems", s.openGolems          },
        {"perCell",    round1(s.perCell)     },
        {"enough",     s.enough              },
        {"more",       s.more                },
        {"rows",       rows                  },
    };
}

std::string hLineShort(Result const& r) {
    std::string head = r.label;
    std::string const bar = "｜";
    for (auto at = head.find(bar); at != std::string::npos; at = head.find(bar, at)) head.replace(at, bar.size(), " ");
    std::string line = std::format("{}：{} {} 只", head, fmtDur(static_cast<double>(r.sec)), r.spawned);
    if (r.spawned) line += std::format("，每小时 {}", jsRound(static_cast<double>(r.spawned) * 3600 / static_cast<double>(std::max(1LL, r.sec))));
    if (r.outside) {
        line += std::format("，不在平台上 {} 只", r.outside);
    } else if (r.spawned) {
        line += "，都在平台上";
    }
    if (r.paused) line += "，暂停了 " + fmtDur(static_cast<double>(r.paused));
    if (!r.note.empty()) line += "，" + r.note;
    return line;
}

FloorStats floorStats(
    std::map<std::pair<int, int>, int> const& cols,
    std::span<FloorPatch const>               patches,
    std::span<std::string_view const>         names,
    int                                       ref
) {
    FloorStats st;
    st.rows.resize(names.size());
    for (std::size_t k = 0; k < names.size(); ++k) st.rows[k].name = std::string(names[k]);
    auto valid = [&](int kind) { return kind >= 0 && kind < static_cast<int>(st.rows.size()); };
    for (auto const& p : patches) {
        if (valid(p.kind)) st.rows[p.kind].cells += (p.x2 - p.x1 + 1) * (p.z2 - p.z1 + 1);
    }
    for (auto const& [c, n] : cols) {
        auto it = std::find_if(patches.begin(), patches.end(), [&](FloorPatch const& p) {
            return c.first >= p.x1 && c.first <= p.x2 && c.second >= p.z1 && c.second <= p.z2;
        });
        if (it == patches.end() || !valid(it->kind)) {
            st.outside += n;
            continue;
        }
        st.rows[it->kind].golems += n;
        st.total                 += n;
    }
    if (!valid(ref) || !st.rows[ref].cells) return st;
    auto const& r  = st.rows[ref];
    st.refPerCell  = static_cast<double>(r.golems) / r.cells;
    int minCells   = 0;
    for (auto& row : st.rows) {
        row.perCell  = row.cells ? round1(static_cast<double>(row.golems) / row.cells) : 0;
        row.expected = round1(st.refPerCell * row.cells);
        if (row.cells && (!minCells || row.cells < minCells)) minCells = row.cells;
    }
    // Enough when refPerCell * minCells >= kFloorEnough, i.e. the reference's golems >= kFloorEnough * its cells / minCells.
    int need  = static_cast<int>(std::ceil(kFloorEnough * r.cells / minCells - 1e-9));
    st.enough = r.golems >= need;
    if (!st.enough) {
        int    all   = st.total + st.outside;
        double ratio = r.golems ? static_cast<double>(all) / r.golems : 0;
        if (!r.golems) {
            int cells = 0;
            for (auto const& row : st.rows) cells += row.cells;
            ratio = static_cast<double>(cells) / r.cells; // nothing yet: as if every floor were like the reference
        }
        st.more = static_cast<int>(std::ceil((need - r.golems) * ratio - 1e-9));
    }
    return st;
}

std::vector<std::string> floorLines(FloorStats const& s, int segments, int ref) {
    std::vector<std::string> out;
    out.push_back(
        segments > 1 ? std::format("T13 地板：{} 段一共 {} 只，每种和石砖那块比", segments, s.total)
                     : std::format("T13 地板：一共 {} 只，每种和石砖那块比", s.total)
    );
    for (std::size_t k = 0; k < s.rows.size(); ++k) {
        auto const& r = s.rows[k];
        if (static_cast<int>(k) == ref) {
            out.push_back(std::format("{}：{} 格刷了 {} 只，每格 {} 只", r.name, r.cells, r.golems, r.perCell));
        } else {
            out.push_back(std::format("{}：{} 格刷了 {} 只，每格 {} 只，照石砖该有 {} 只", r.name, r.cells, r.golems, r.perCell, r.expected));
        }
    }
    if (s.outside) out.push_back(std::format("不在地板上的 {} 只", s.outside));
    out.push_back(s.enough ? std::string("样本够了") : std::format("样本还不够，大约还要刷 {} 只", s.more));
    return out;
}

nlohmann::json toJson(FloorStats const& s) {
    nlohmann::json rows = nlohmann::json::array();
    for (auto const& r : s.rows) {
        rows.push_back({
            {"name",     r.name    },
            {"cells",    r.cells   },
            {"golems",   r.golems  },
            {"perCell",  r.perCell },
            {"expected", r.expected},
        });
    }
    return {
        {"total",      s.total               },
        {"outside",    s.outside             },
        {"refPerCell", round1(s.refPerCell * 10) / 10},
        {"enough",     s.enough              },
        {"more",       s.more                },
        {"rows",       rows                  },
    };
}

std::uint64_t elapsedTicks(Counter const& c, std::uint64_t now) {
    auto end = c.tEnd.value_or(now);
    return end > c.t0 ? end - c.t0 : 0;
}

void addCause(Counter& c, std::string const& cause) {
    for (auto& [name, n] : c.causes) {
        if (name == cause) {
            ++n;
            return;
        }
    }
    c.causes.emplace_back(cause, 1);
}

std::string counterSummary(Counter const& c, std::uint64_t now) {
    if (!c.origin) return "还没开始计数，先输 count_start";
    double s = static_cast<double>(elapsedTicks(c, now)) / 20, h = s / 3600;
    int    iron = c.nowIron - c.baseIron, poppy = c.nowPoppy - c.basePoppy;

    std::vector<std::string> causeParts;
    for (auto const& [k, v] : c.causes) causeParts.push_back(std::format("{} {}", k, v));
    std::string causes = causeParts.empty() ? std::string("无") : join(causeParts, "、");

    std::string first = c.first ? "第一只在 " + fmtDur(static_cast<double>(*c.first - c.t0) / 20) + "后" : std::string("第一只还没刷出");
    std::string perH  = h >= 1.0 / 12 ? std::format("每小时 {} 只、铁锭 {} 个", jsRound(c.spawned / h), jsRound(iron / h))
                                      : std::string("挂满 5 分钟才算每小时");

    std::vector<std::pair<int, int>> ys(c.ys.begin(), c.ys.end());
    std::stable_sort(ys.begin(), ys.end(), [](auto const& a, auto const& b) { return a.second > b.second; });
    std::vector<std::string> yParts;
    for (auto const& [y, n] : ys) yParts.push_back(std::format("y={} {} 只", y, n));
    std::string yText = yParts.empty() ? std::string("还没有") : join(yParts, "、");

    std::string box = "还没有";
    if (c.box) {
        auto const& b = *c.box;
        box           = std::format(
            "x {}～{}、z {}～{}，正中 x {}、z {}",
            b[0],
            b[1],
            b[2],
            b[3],
            (b[0] + b[1]) / 2.0,
            (b[2] + b[3]) / 2.0
        );
    }
    return std::format(
        "挂了 {}{}｜刷出铁傀儡 {} 只，烧掉 {} 只，死因 {}，猫 {} 只｜铁锭多了 {}，虞美人多了 {}｜{}｜{}｜脚的高度 {}｜范围 {}",
        fmtDur(s),
        c.tEnd ? "，停了" : "",
        c.spawned,
        c.died,
        causes,
        c.cats,
        iron,
        poppy,
        perH,
        first,
        yText,
        box
    );
}

} // namespace vv::ifd
