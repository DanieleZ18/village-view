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
    if (!n) return "中心在不在枕头上：还没有 19×19 平台的金块数据（跑 t_auto_a 或 t_auto_b 以后再看）";
    std::string v = south && !north ? std::format("中心在中心床的床头那格 ({}, {})，测试村摆对了", tx, tz)
                  : north && !south ? std::format("中心落在床脚那格 ({}, {})，和资料、刷铁机那期都对不上，截图发我", tx, tz - 1)
                  : !north && !south ? std::string("还看不出（刷得太少，再多跑几段）")
                                     : std::string("两边都有，中心中途可能挪过，截图发我");
    return std::format(
               "中心在不在枕头上（19×19 的 {} 段合起来 {} 只）：最北一行 z={} 刷了 {} 只、最南一行 z={} 刷了 {} 只",
               segs,
               n,
               tz - 9,
               north,
               tz + 8,
               south
           )
         + (odd ? std::format("；另外 {} 只刷在两种说法都刷不到的边上（x={}、x={} 或 z={}），要看金块图", odd, tx - 9, tx + 9, tz + 9)
                : std::string())
         + " → " + v;
}

nlohmann::json toJson(Result const& r) {
    nlohmann::json rings = nlohmann::json::object();
    for (auto const& [k, v] : r.rings) rings[std::to_string(k)] = v;
    nlohmann::json cells = nlohmann::json::array();
    for (auto const& [x, z] : r.cells) cells.push_back({x, z});
    return {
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
    return r;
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
    if (!c.origin) return "还没开始：先输 /ifd count_start";
    double s = static_cast<double>(elapsedTicks(c, now)) / 20, h = s / 3600;
    int    iron = c.nowIron - c.baseIron, poppy = c.nowPoppy - c.basePoppy;

    std::vector<std::string> causeParts;
    for (auto const& [k, v] : c.causes) causeParts.push_back(std::format("{} {}", k, v));
    std::string causes = causeParts.empty() ? std::string("无") : join(causeParts, "、");

    std::string first = c.first ? "开始后 " + fmtDur(static_cast<double>(*c.first - c.t0) / 20) : std::string("还没刷出");
    std::string perH  = h >= 1.0 / 12
                          ? std::format("每小时：铁傀儡约 {} 只、铁锭约 {} 个", jsRound(c.spawned / h), jsRound(iron / h))
                          : std::string("挂满 5 分钟才算每小时");

    std::vector<std::pair<int, int>> ys(c.ys.begin(), c.ys.end());
    std::stable_sort(ys.begin(), ys.end(), [](auto const& a, auto const& b) { return a.second > b.second; });
    std::vector<std::string> yParts;
    for (auto const& [y, n] : ys) yParts.push_back(std::format("脚在 y={} 的 {} 只", y, n));
    std::string yText = yParts.empty() ? std::string("还没有") : join(yParts, "、");

    std::string box = "还没有";
    if (c.box) {
        auto const& b = *c.box;
        box           = std::format(
            "x {}～{}、z {}～{}（正中约 x {}、z {}）",
            b[0],
            b[1],
            b[2],
            b[3],
            (b[0] + b[1]) / 2.0,
            (b[2] + b[3]) / 2.0
        );
    }
    return std::format(
        "挂了 {}{}｜刷出铁傀儡 {} 只、烧掉 {} 只（死因：{}）、刷出猫 {} 只｜箱子里多了铁锭 {}、虞美人 {}｜{}｜第一只：{}｜刷在哪一层：{}｜刷出来的范围：{}",
        fmtDur(s),
        c.tEnd ? "（已停）" : "",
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
