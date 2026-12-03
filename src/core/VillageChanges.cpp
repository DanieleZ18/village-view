#include "core/VillageChanges.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace vv {

namespace {

nlohmann::json pos(BlockPos const& p) { return nlohmann::json::array({p.x, p.y, p.z}); }
nlohmann::json vec(Vec3 const& p) { return nlohmann::json::array({p.x, p.y, p.z}); }
nlohmann::json box(RealBox const& b) { return nlohmann::json::array({vec(b.min), vec(b.max)}); }

nlohmann::json claimsJson(std::vector<ClaimEntry> const& claims) {
    auto out = nlohmann::json::array();
    for (auto const& c : claims) out.push_back(nlohmann::json::array({c.villager, c.bed ? pos(*c.bed) : nlohmann::json()}));
    return out;
}

nlohmann::json opt(std::optional<int> v) { return v ? nlohmann::json(*v) : nlohmann::json(); }
nlohmann::json opt(std::optional<std::int64_t> v) { return v ? nlohmann::json(*v) : nlohmann::json(); }

} // namespace

std::optional<std::int64_t> bedOwnerAt(VillageState const& s, BlockPos const& c) {
    for (auto const& e : s.claims) {
        if (e.bed && e.bed->x == c.x && e.bed->z == c.z && std::abs(e.bed->y - c.y) <= 1) return e.villager;
    }
    return std::nullopt;
}

std::optional<int> rankIn(std::vector<ClaimEntry> const& claims, std::int64_t villager) {
    for (std::size_t i = 0; i < claims.size(); ++i) {
        if (claims[i].villager == villager) return static_cast<int>(i) + 1;
    }
    return std::nullopt;
}

std::optional<int> rankIn(std::vector<std::int64_t> const& ids, std::int64_t id) {
    auto it = std::find(ids.begin(), ids.end(), id);
    return it == ids.end() ? std::nullopt : std::optional<int>(static_cast<int>(it - ids.begin()) + 1);
}

double boxDistance(RealBox const& b, Vec3 const& p) {
    auto d = [](double v, double lo, double hi) { return v < lo ? lo - v : v > hi ? v - hi : 0.0; };
    return std::hypot(d(p.x, b.min.x, b.max.x), d(p.y, b.min.y, b.max.y), d(p.z, b.min.z, b.max.z));
}

std::optional<nlohmann::json>
centerRecord(std::uint64_t t, std::string const& village, VillageState const* before, VillageState const* after) {
    if (!before && !after) return std::nullopt;
    if (!before) {
        auto owner = bedOwnerAt(*after, after->center);
        return nlohmann::json{
            {"t",         t                          },
            {"kind",      "seen"                     },
            {"village",   village                    },
            {"center",    pos(after->center)         },
            {"bounds",    box(after->bounds)         },
            {"owner",     opt(owner)                 },
            {"claims",    claimsJson(after->claims)  },
            {"villagers", after->villagers           },
            {"golems",    after->golems              },
        };
    }
    if (!after) {
        return nlohmann::json{
            {"t",       t                  },
            {"kind",    "gone"             },
            {"village", village            },
            {"center",  pos(before->center)},
        };
    }
    if (before->center == after->center) return std::nullopt;
    auto oldOwner = bedOwnerAt(*before, before->center);
    auto newOwner = bedOwnerAt(*after, after->center);
    auto ranks    = [&](std::optional<std::int64_t> who) {
        if (!who) return nlohmann::json();
        return nlohmann::json{
            {"claimsBefore",    opt(rankIn(before->claims, *who))   },
            {"claimsAfter",     opt(rankIn(after->claims, *who))    },
            {"villagersBefore", opt(rankIn(before->villagers, *who))},
            {"villagersAfter",  opt(rankIn(after->villagers, *who)) },
        };
    };
    return nlohmann::json{
        {"t",                t                                                                                },
        {"kind",             "center"                                                                         },
        {"village",          village                                                                          },
        {"before",           {{"center", pos(before->center)}, {"bounds", box(before->bounds)}, {"owner", opt(oldOwner)}}},
        {"after",            {{"center", pos(after->center)}, {"bounds", box(after->bounds)}, {"owner", opt(newOwner)}}},
        {"newOwnerRanks",    ranks(newOwner)                                                                  },
        {"oldOwnerRanks",    ranks(oldOwner)                                                                  },
        {"claimsBefore",     claimsJson(before->claims)                                                       },
        {"claimsAfter",      claimsJson(after->claims)                                                        },
        {"villagersBefore",  before->villagers                                                                },
        {"villagersAfter",   after->villagers                                                                 },
    };
}

std::vector<nlohmann::json> golemListRecords(
    std::uint64_t                                         t,
    std::string const&                                    village,
    VillageState const&                                   before,
    VillageState const&                                   after,
    std::function<std::optional<Vec3>(std::int64_t)> const& where
) {
    std::vector<nlohmann::json> out;
    auto record = [&](char const* kind, std::int64_t id) {
        auto           p   = where ? where(id) : std::nullopt;
        nlohmann::json rec = {
            {"t",       t                                                          },
            {"kind",    kind                                                       },
            {"village", village                                                    },
            {"golem",   id                                                         },
            {"pos",     p ? vec(*p) : nlohmann::json()                             },
            {"alive",   p.has_value()                                              },
            {"boxDist", p ? nlohmann::json(boxDistance(after.bounds, *p)) : nlohmann::json()},
            {"places",  after.golems.size()                                        },
        };
        if (p) rec["centerDist"] = std::hypot(p->x - (after.center.x + 0.5), p->z - (after.center.z + 0.5));
        out.push_back(std::move(rec));
    };
    for (auto id : after.golems) {
        if (!rankIn(before.golems, id)) record("golem_joined", id);
    }
    for (auto id : before.golems) {
        if (!rankIn(after.golems, id)) record("golem_left", id);
    }
    return out;
}

} // namespace vv
