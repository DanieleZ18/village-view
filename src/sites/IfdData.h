// 生成：工作台 bilibili/videos/iron-farm-design/tools/mkpack.py --mod-header <这个文件>，别手改。
// 刷铁塔设计包 1.3.2 的场地：坐标、格子、放方块的原版指令（和包里的函数同一份）。
#pragma once

#include <span>
#include <string_view>

namespace vv::ifd::data {

inline constexpr std::string_view kPackVersion = "1.3.2";
inline constexpr int kP = 286;                       // 平台那一层
inline constexpr int kTX = 3000, kTZ = -160;        // 测试村中心（中心床床头）
inline constexpr int kBedY = 282, kPodY = 283;

struct Pod { int x, z, wz; };   // 村民格 (x, z)，酿造台在 (x, wz)
struct Cell { int x, z; };
struct Zone { int x, y, z, dx, dy, dz; };   // 西北下角和长度，人在 [x, x+dx+1) 这类框里
struct Go { double at[3]; double look[3]; };
struct Pit { char key; int x; int chestY; };
struct Pos { int x, y, z; };
struct Spot { int kind, x, z; };   // T9：第几种方块，摆在 (x, z)

inline constexpr Pod kPods[] = {{3000, -168, -169}, {3000, -152, -151}, {2998, -168, -169}, {2998, -152, -151}, {3002, -168, -169}, {3002, -152, -151}, {2996, -168, -169}, {2996, -152, -151}, {3004, -168, -169}, {3004, -152, -151}, {2994, -168, -169}, {2994, -152, -151}, {3006, -168, -169}, {3006, -152, -151}, {2992, -168, -169}, {2992, -152, -151}, {3008, -168, -169}, {3008, -152, -151}, {2990, -168, -169}, {2990, -152, -151}, {3010, -168, -169}, {3010, -152, -151}, {2988, -168, -169}, {2988, -152, -151}, {3012, -168, -169}, {3012, -152, -151}, {2986, -168, -169}, {2986, -152, -151}, {3014, -168, -169}, {3014, -152, -151}};
inline constexpr Cell kBeds[] = {{3000, -160}, {2997, -164}, {2998, -164}, {2999, -164}, {3000, -164}, {3001, -164}, {3002, -164}, {2997, -162}, {2998, -162}, {2999, -162}, {3000, -162}, {3001, -162}, {3002, -162}, {2997, -160}, {2998, -160}, {2999, -160}, {3001, -160}, {3002, -160}, {2997, -158}, {2998, -158}, {2999, -158}, {3000, -158}, {3001, -158}, {3002, -158}, {2997, -156}, {2998, -156}, {2999, -156}, {3000, -156}, {3001, -156}, {3002, -156}};   // 床头；第一张是中心床
inline constexpr std::string_view kBedBlock = R"c(bed ["direction"=0,"head_piece_bit"=true])c";
inline constexpr int kSizes[] = {19, 17, 15, 13, 11, 9, 7, 5};
inline constexpr int kRadius[] = {9, 8, 7, 6, 5, 4, 3, 2};

inline constexpr Zone kZone_r1 = {2960, 250, -40, 80, 90, 80};
inline constexpr Zone kZone_r2 = {2960, 250, 40, 80, 90, 80};
inline constexpr Zone kZone_r3 = {2960, 250, 120, 80, 90, 80};
inline constexpr Zone kZone_t = {2960, 250, -200, 80, 90, 80};
inline constexpr Zone kZone_r4 = {2960, 250, 200, 80, 90, 80};   // R4 村民安不安全（只有 mod 有）
inline constexpr Zone kZone_t8 = {2930, 250, -200, 250, 90, 80};   // T8 铁傀儡送多远不占名额（只有 mod 有）
inline constexpr Zone kZone_r7 = {2960, 250, 280, 80, 90, 80};   // R7 三叉戟杀怪机（只有 mod 有，12-04）
inline constexpr Zone kZone_t10 = {2960, 250, -200, 200, 90, 80};   // T10 别的村子隔多远不并（只有 mod 有，12-05）
inline constexpr Go kGo_r1 = {{3030.5, 284, -38.5}, {3030.5, 284.5, 0.5}};
inline constexpr Go kGo_r2 = {{3000.5, 318, 80.5}, {3000.5, 286, 80.6}};
inline constexpr Go kGo_r3 = {{3000.5, 318, 160.5}, {3000.5, 286, 160.6}};
inline constexpr Go kGo_t = {{3000.5, 300, -184.5}, {3000.5, 286, -160.5}};
inline constexpr Go kGo_t_top = {{3000.5, 306, -159.5}, {3000.5, 286, -159.4}};
inline constexpr Go kGo_r4 = {{3012.5, 298, 216.5}, {3012.5, 287, 240.5}};
inline constexpr Go kGo_t8 = {{3061.5, 292, -159.5}, {3120.5, 287, -159.5}};
inline constexpr Go kGo_t8_out = {{2940.5, 292, -159.5}, {3000.5, 287, -159.5}};
inline constexpr Go kGo_r7 = {{3001.0, 288, 311.5}, {3001.0, 283.5, 321.0}};
inline constexpr Go kGo_t10 = {{3045.5, 292, -160.5}, {3096.5, 283, -159.5}};
inline constexpr int kR1Z = 0;
inline constexpr Pit kR1Pits[] = {{'A', 2988, 282}, {'B', 3000, 281}, {'C', 3012, 281}, {'D', 3024, 282}, {'E', 3036, 281}, {'F', 3048, 282}, {'G', 3060, 281}, {'H', 3072, 281}};
inline constexpr std::string_view kR1CartPits = "BE";   // 12-05：托的那层下面是铁轨 + 漏斗矿车的坑
inline constexpr std::string_view kR1SlidePits = "GH";   // 12-05 晚：下面一辆来回跑的漏斗矿车的坑
inline constexpr Cell kR1SlideRoute[] = {{-1, -1}, {0, -1}, {1, -1}, {1, 0}, {0, 0}, {-1, 0}, {-1, 1}, {0, 1}, {1, 1}};   // 路线，离坑正中的 dx、dz，按矿车走的顺序
inline constexpr int kR1SlideDir[] = {1, 1, 7, 8, 1, 6, 9, 1, 1};   // 每格的 rail_direction
inline constexpr bool kR1SlidePowered[] = {true, false, false, false, false, false, false, false, true};   // 动力铁轨（两头）
inline constexpr int kR1RailY = 283;   // 那两个坑的铁轨、矿车那一层
inline constexpr Cell kR3Spots3[] = {{2978, 153}, {2992, 153}, {2985, 167}};
inline constexpr Cell kR3Spots4[] = {{3008, 152}, {3023, 152}, {3015, 167}};

inline constexpr std::string_view kTBuild[] = {
    R"c(fill 2984 281 -172 3016 290 -148 air)c",
    R"c(fill 2989 282 -171 3011 290 -149 air)c",
    R"c(fill 2990 286 -170 3010 286 -150 stone_bricks)c",
    R"c(fill 2990 287 -170 3010 287 -150 stone_bricks)c",
    R"c(fill 2991 287 -169 3009 287 -151 air)c",
    R"c(fill 2990 288 -170 3010 288 -150 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(fill 2991 288 -169 3009 288 -151 air)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
    R"c(fill 2998 285 -162 3002 285 -158 glass)c",
    R"c(fill 2998 284 -162 3002 284 -158 glass)c",
    R"c(fill 2999 285 -161 3001 285 -159 air)c",
    R"c(fill 2999 284 -161 3001 284 -159 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(setblock 3000 285 -160 lava)c",
    R"c(setblock 2991 287 -169 glowstone)c",
    R"c(setblock 2991 287 -151 glowstone)c",
    R"c(setblock 3009 287 -169 glowstone)c",
    R"c(setblock 3009 287 -151 glowstone)c",
    R"c(setblock 2992 287 -169 stone_bricks)c",
    R"c(setblock 2992 287 -151 stone_bricks)c",
    R"c(setblock 3008 287 -169 stone_bricks)c",
    R"c(setblock 3008 287 -151 stone_bricks)c",
    R"c(setblock 2991 287 -168 stone_bricks)c",
    R"c(setblock 2991 287 -152 stone_bricks)c",
    R"c(setblock 3009 287 -168 stone_bricks)c",
    R"c(setblock 3009 287 -152 stone_bricks)c",
    R"c(fill 2991 287 -167 2991 287 -153 water)c",
    R"c(fill 3009 287 -167 3009 287 -153 water)c",
    R"c(fill 2993 287 -169 3007 287 -169 water)c",
    R"c(fill 2993 287 -151 3007 287 -151 water)c",
    R"c(setblock 2991 288 -169 flowing_water)c",
    R"c(setblock 2991 288 -151 flowing_water)c",
    R"c(setblock 3009 288 -169 flowing_water)c",
    R"c(setblock 3009 288 -151 flowing_water)c",
    R"c(setblock 2999 283 -161 hopper ["facing_direction"=3])c",
    R"c(setblock 2999 283 -159 hopper ["facing_direction"=2])c",
    R"c(setblock 2999 283 -160 hopper ["facing_direction"=4])c",
    R"c(setblock 3000 283 -161 hopper ["facing_direction"=3])c",
    R"c(setblock 3000 283 -159 hopper ["facing_direction"=2])c",
    R"c(setblock 3000 283 -160 hopper ["facing_direction"=4])c",
    R"c(setblock 3001 283 -161 hopper ["facing_direction"=3])c",
    R"c(setblock 3001 283 -159 hopper ["facing_direction"=2])c",
    R"c(setblock 3001 283 -160 hopper ["facing_direction"=4])c",
    R"c(setblock 2998 283 -160 chest ["minecraft:cardinal_direction"="east"])c",
    R"c(fill 2985 282 -169 3015 285 -167 glass)c",
    R"c(fill 3000 283 -168 3000 284 -168 air)c",
    R"c(fill 2998 283 -168 2998 284 -168 air)c",
    R"c(fill 3002 283 -168 3002 284 -168 air)c",
    R"c(fill 2996 283 -168 2996 284 -168 air)c",
    R"c(fill 3004 283 -168 3004 284 -168 air)c",
    R"c(fill 2994 283 -168 2994 284 -168 air)c",
    R"c(fill 3006 283 -168 3006 284 -168 air)c",
    R"c(fill 2992 283 -168 2992 284 -168 air)c",
    R"c(fill 3008 283 -168 3008 284 -168 air)c",
    R"c(fill 2990 283 -168 2990 284 -168 air)c",
    R"c(fill 3010 283 -168 3010 284 -168 air)c",
    R"c(fill 2988 283 -168 2988 284 -168 air)c",
    R"c(fill 3012 283 -168 3012 284 -168 air)c",
    R"c(fill 2986 283 -168 2986 284 -168 air)c",
    R"c(fill 3014 283 -168 3014 284 -168 air)c",
    R"c(fill 2985 282 -153 3015 285 -151 glass)c",
    R"c(fill 3000 283 -152 3000 284 -152 air)c",
    R"c(fill 2998 283 -152 2998 284 -152 air)c",
    R"c(fill 3002 283 -152 3002 284 -152 air)c",
    R"c(fill 2996 283 -152 2996 284 -152 air)c",
    R"c(fill 3004 283 -152 3004 284 -152 air)c",
    R"c(fill 2994 283 -152 2994 284 -152 air)c",
    R"c(fill 3006 283 -152 3006 284 -152 air)c",
    R"c(fill 2992 283 -152 2992 284 -152 air)c",
    R"c(fill 3008 283 -152 3008 284 -152 air)c",
    R"c(fill 2990 283 -152 2990 284 -152 air)c",
    R"c(fill 3010 283 -152 3010 284 -152 air)c",
    R"c(fill 2988 283 -152 2988 284 -152 air)c",
    R"c(fill 3012 283 -152 3012 284 -152 air)c",
    R"c(fill 2986 283 -152 2986 284 -152 air)c",
    R"c(fill 3014 283 -152 3014 284 -152 air)c",
    R"c(setblock 3000 282 -160 bed ["direction"=0,"head_piece_bit"=true])c",
};

inline constexpr std::string_view kTClear[] = {
    R"c(fill 2984 281 -172 3016 290 -148 air)c",
};

inline constexpr std::string_view kWet[] = {
    R"c(fill 2991 287 -169 3009 288 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 stone_bricks)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
    R"c(setblock 2991 287 -169 glowstone)c",
    R"c(setblock 2991 287 -151 glowstone)c",
    R"c(setblock 3009 287 -169 glowstone)c",
    R"c(setblock 3009 287 -151 glowstone)c",
    R"c(setblock 2992 287 -169 stone_bricks)c",
    R"c(setblock 2992 287 -151 stone_bricks)c",
    R"c(setblock 3008 287 -169 stone_bricks)c",
    R"c(setblock 3008 287 -151 stone_bricks)c",
    R"c(setblock 2991 287 -168 stone_bricks)c",
    R"c(setblock 2991 287 -152 stone_bricks)c",
    R"c(setblock 3009 287 -168 stone_bricks)c",
    R"c(setblock 3009 287 -152 stone_bricks)c",
    R"c(fill 2991 287 -167 2991 287 -153 water)c",
    R"c(fill 3009 287 -167 3009 287 -153 water)c",
    R"c(fill 2993 287 -169 3007 287 -169 water)c",
    R"c(fill 2993 287 -151 3007 287 -151 water)c",
    R"c(setblock 2991 288 -169 flowing_water)c",
    R"c(setblock 2991 288 -151 flowing_water)c",
    R"c(setblock 3009 288 -169 flowing_water)c",
    R"c(setblock 3009 288 -151 flowing_water)c",
};

inline constexpr std::string_view kPlat19[] = {
    R"c(fill 2991 287 -169 3009 288 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 stone_bricks)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
};

inline constexpr std::string_view kPlat17[] = {
    R"c(fill 2991 287 -169 3009 288 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 air)c",
    R"c(fill 2992 286 -168 3008 286 -152 stone_bricks)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
};

inline constexpr std::string_view kPlat15[] = {
    R"c(fill 2991 287 -169 3009 288 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 air)c",
    R"c(fill 2993 286 -167 3007 286 -153 stone_bricks)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
};

inline constexpr std::string_view kPlat13[] = {
    R"c(fill 2991 287 -169 3009 288 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 air)c",
    R"c(fill 2994 286 -166 3006 286 -154 stone_bricks)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
};

inline constexpr std::string_view kPlat11[] = {
    R"c(fill 2991 287 -169 3009 288 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 air)c",
    R"c(fill 2995 286 -165 3005 286 -155 stone_bricks)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
};

inline constexpr std::string_view kPlat9[] = {
    R"c(fill 2991 287 -169 3009 288 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 air)c",
    R"c(fill 2996 286 -164 3004 286 -156 stone_bricks)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
};

inline constexpr std::string_view kPlat7[] = {
    R"c(fill 2991 287 -169 3009 288 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 air)c",
    R"c(fill 2997 286 -163 3003 286 -157 stone_bricks)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
};

inline constexpr std::string_view kPlat5[] = {
    R"c(fill 2991 287 -169 3009 288 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 air)c",
    R"c(fill 2998 286 -162 3002 286 -158 stone_bricks)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
};

inline constexpr std::span<std::string_view const> kPlat[] = {kPlat19, kPlat17, kPlat15, kPlat13, kPlat11, kPlat9, kPlat7, kPlat5};   // 和 kSizes 同序
inline constexpr std::string_view kKillLava[] = {
    R"c(fill 2999 284 -161 3001 284 -159 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(fill 2999 285 -161 3001 285 -159 air)c",
    R"c(setblock 3000 285 -160 lava)c",
};

inline constexpr std::string_view kKillFire[] = {
    R"c(fill 2999 285 -161 3001 285 -159 air)c",
    R"c(fill 2999 284 -161 3001 284 -159 campfire ["extinguished"=false])c",
};

inline constexpr std::string_view kKillSoul[] = {
    R"c(fill 2999 285 -161 3001 285 -159 air)c",
    R"c(fill 2999 284 -161 3001 284 -159 soul_campfire ["extinguished"=false,"minecraft:cardinal_direction"="north"])c",
};

inline constexpr std::string_view kCenterOff[] = {
    R"c(setblock 3000 282 -160 air)c",
    R"c(setblock 3000 282 -161 air)c",
};

inline constexpr std::string_view kR1Build[] = {
    R"c(kill @e[type=hopper_minecart,x=2983,y=280,z=-5,dx=94,dy=9,dz=10])c",
    R"c(kill @e[type=item,x=2983,y=280,z=-5,dx=94,dy=9,dz=10])c",
    R"c(fill 2984 281 -4 2992 289 4 air)c",
    R"c(fill 2985 286 -3 2991 286 3 stone_bricks)c",
    R"c(fill 2987 286 -1 2989 286 1 air)c",
    R"c(fill 2985 287 -3 2991 287 -3 glass)c",
    R"c(fill 2985 287 3 2991 287 3 glass)c",
    R"c(fill 2985 287 -2 2985 287 2 glass)c",
    R"c(fill 2991 287 -2 2991 287 2 glass)c",
    R"c(fill 2985 288 -3 2991 288 -3 glass)c",
    R"c(fill 2985 288 3 2991 288 3 glass)c",
    R"c(fill 2985 288 -2 2985 288 2 glass)c",
    R"c(fill 2991 288 -2 2991 288 2 glass)c",
    R"c(fill 2986 283 -2 2990 283 -2 glass)c",
    R"c(fill 2986 283 2 2990 283 2 glass)c",
    R"c(fill 2986 283 -1 2986 283 1 glass)c",
    R"c(fill 2990 283 -1 2990 283 1 glass)c",
    R"c(fill 2987 283 -1 2989 283 1 air)c",
    R"c(fill 2986 284 -2 2990 284 -2 glass)c",
    R"c(fill 2986 284 2 2990 284 2 glass)c",
    R"c(fill 2986 284 -1 2986 284 1 glass)c",
    R"c(fill 2990 284 -1 2990 284 1 glass)c",
    R"c(fill 2987 284 -1 2989 284 1 air)c",
    R"c(fill 2986 285 -2 2990 285 -2 glass)c",
    R"c(fill 2986 285 2 2990 285 2 glass)c",
    R"c(fill 2986 285 -1 2986 285 1 glass)c",
    R"c(fill 2990 285 -1 2990 285 1 glass)c",
    R"c(fill 2987 285 -1 2989 285 1 air)c",
    R"c(fill 2986 282 -2 2990 282 2 stone_bricks)c",
    R"c(fill 2987 284 -1 2989 284 1 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(setblock 2988 283 0 hopper ["facing_direction"=0])c",
    R"c(setblock 2987 283 0 hopper ["facing_direction"=5])c",
    R"c(setblock 2989 283 0 hopper ["facing_direction"=4])c",
    R"c(setblock 2988 283 -1 hopper ["facing_direction"=3])c",
    R"c(setblock 2988 283 1 hopper ["facing_direction"=2])c",
    R"c(setblock 2987 283 -1 hopper ["facing_direction"=5])c",
    R"c(setblock 2987 283 1 hopper ["facing_direction"=5])c",
    R"c(setblock 2989 283 -1 hopper ["facing_direction"=4])c",
    R"c(setblock 2989 283 1 hopper ["facing_direction"=4])c",
    R"c(setblock 2988 282 0 chest ["minecraft:cardinal_direction"="north"])c",
    R"c(setblock 2988 285 0 lava)c",
    R"c(fill 2996 280 -4 3004 289 4 air)c",
    R"c(fill 2997 286 -3 3003 286 3 stone_bricks)c",
    R"c(fill 2999 286 -1 3001 286 1 air)c",
    R"c(fill 2997 287 -3 3003 287 -3 glass)c",
    R"c(fill 2997 287 3 3003 287 3 glass)c",
    R"c(fill 2997 287 -2 2997 287 2 glass)c",
    R"c(fill 3003 287 -2 3003 287 2 glass)c",
    R"c(fill 2997 288 -3 3003 288 -3 glass)c",
    R"c(fill 2997 288 3 3003 288 3 glass)c",
    R"c(fill 2997 288 -2 2997 288 2 glass)c",
    R"c(fill 3003 288 -2 3003 288 2 glass)c",
    R"c(fill 2998 282 -2 3002 282 -2 glass)c",
    R"c(fill 2998 282 2 3002 282 2 glass)c",
    R"c(fill 2998 282 -1 2998 282 1 glass)c",
    R"c(fill 3002 282 -1 3002 282 1 glass)c",
    R"c(fill 2999 282 -1 3001 282 1 air)c",
    R"c(fill 2998 283 -2 3002 283 -2 glass)c",
    R"c(fill 2998 283 2 3002 283 2 glass)c",
    R"c(fill 2998 283 -1 2998 283 1 glass)c",
    R"c(fill 3002 283 -1 3002 283 1 glass)c",
    R"c(fill 2999 283 -1 3001 283 1 air)c",
    R"c(fill 2998 284 -2 3002 284 -2 glass)c",
    R"c(fill 2998 284 2 3002 284 2 glass)c",
    R"c(fill 2998 284 -1 2998 284 1 glass)c",
    R"c(fill 3002 284 -1 3002 284 1 glass)c",
    R"c(fill 2999 284 -1 3001 284 1 air)c",
    R"c(fill 2998 285 -2 3002 285 -2 glass)c",
    R"c(fill 2998 285 2 3002 285 2 glass)c",
    R"c(fill 2998 285 -1 2998 285 1 glass)c",
    R"c(fill 3002 285 -1 3002 285 1 glass)c",
    R"c(fill 2999 285 -1 3001 285 1 air)c",
    R"c(fill 2998 281 -2 3002 281 2 stone_bricks)c",
    R"c(fill 2999 284 -1 3001 284 1 stone_bricks)c",
    R"c(setblock 3000 282 0 hopper ["facing_direction"=0])c",
    R"c(setblock 2999 282 0 hopper ["facing_direction"=5])c",
    R"c(setblock 3001 282 0 hopper ["facing_direction"=4])c",
    R"c(setblock 3000 282 -1 hopper ["facing_direction"=3])c",
    R"c(setblock 3000 282 1 hopper ["facing_direction"=2])c",
    R"c(setblock 2999 282 -1 hopper ["facing_direction"=5])c",
    R"c(setblock 2999 282 1 hopper ["facing_direction"=5])c",
    R"c(setblock 3001 282 -1 hopper ["facing_direction"=4])c",
    R"c(setblock 3001 282 1 hopper ["facing_direction"=4])c",
    R"c(setblock 3000 281 0 chest ["minecraft:cardinal_direction"="north"])c",
    R"c(fill 2999 283 -1 3001 283 1 rail ["rail_direction"=0])c",
    R"c(summon hopper_minecart 2999.5 283 -0.5)c",
    R"c(summon hopper_minecart 2999.5 283 0.5)c",
    R"c(summon hopper_minecart 2999.5 283 1.5)c",
    R"c(summon hopper_minecart 3000.5 283 -0.5)c",
    R"c(summon hopper_minecart 3000.5 283 0.5)c",
    R"c(summon hopper_minecart 3000.5 283 1.5)c",
    R"c(summon hopper_minecart 3001.5 283 -0.5)c",
    R"c(summon hopper_minecart 3001.5 283 0.5)c",
    R"c(summon hopper_minecart 3001.5 283 1.5)c",
    R"c(fill 2999 285 -1 3001 285 1 crimson_standing_sign ["ground_sign_direction"=0])c",
    R"c(fill 2999 286 -1 3001 286 1 lava)c",
    R"c(fill 3008 280 -4 3016 289 4 air)c",
    R"c(fill 3009 286 -3 3015 286 3 stone_bricks)c",
    R"c(fill 3011 286 -1 3013 286 1 air)c",
    R"c(fill 3009 287 -3 3015 287 -3 glass)c",
    R"c(fill 3009 287 3 3015 287 3 glass)c",
    R"c(fill 3009 287 -2 3009 287 2 glass)c",
    R"c(fill 3015 287 -2 3015 287 2 glass)c",
    R"c(fill 3009 288 -3 3015 288 -3 glass)c",
    R"c(fill 3009 288 3 3015 288 3 glass)c",
    R"c(fill 3009 288 -2 3009 288 2 glass)c",
    R"c(fill 3015 288 -2 3015 288 2 glass)c",
    R"c(fill 3010 282 -2 3014 282 -2 glass)c",
    R"c(fill 3010 282 2 3014 282 2 glass)c",
    R"c(fill 3010 282 -1 3010 282 1 glass)c",
    R"c(fill 3014 282 -1 3014 282 1 glass)c",
    R"c(fill 3011 282 -1 3013 282 1 air)c",
    R"c(fill 3010 283 -2 3014 283 -2 glass)c",
    R"c(fill 3010 283 2 3014 283 2 glass)c",
    R"c(fill 3010 283 -1 3010 283 1 glass)c",
    R"c(fill 3014 283 -1 3014 283 1 glass)c",
    R"c(fill 3011 283 -1 3013 283 1 air)c",
    R"c(fill 3010 284 -2 3014 284 -2 glass)c",
    R"c(fill 3010 284 2 3014 284 2 glass)c",
    R"c(fill 3010 284 -1 3010 284 1 glass)c",
    R"c(fill 3014 284 -1 3014 284 1 glass)c",
    R"c(fill 3011 284 -1 3013 284 1 air)c",
    R"c(fill 3010 285 -2 3014 285 -2 glass)c",
    R"c(fill 3010 285 2 3014 285 2 glass)c",
    R"c(fill 3010 285 -1 3010 285 1 glass)c",
    R"c(fill 3014 285 -1 3014 285 1 glass)c",
    R"c(fill 3011 285 -1 3013 285 1 air)c",
    R"c(fill 3010 281 -2 3014 281 2 stone_bricks)c",
    R"c(fill 3011 284 -1 3013 284 1 crimson_fence_gate ["open_bit"=true,"in_wall_bit"=false,"minecraft:cardinal_direction"="north"])c",
    R"c(setblock 3012 282 0 hopper ["facing_direction"=0])c",
    R"c(setblock 3011 282 0 hopper ["facing_direction"=5])c",
    R"c(setblock 3013 282 0 hopper ["facing_direction"=4])c",
    R"c(setblock 3012 282 -1 hopper ["facing_direction"=3])c",
    R"c(setblock 3012 282 1 hopper ["facing_direction"=2])c",
    R"c(setblock 3011 282 -1 hopper ["facing_direction"=5])c",
    R"c(setblock 3011 282 1 hopper ["facing_direction"=5])c",
    R"c(setblock 3013 282 -1 hopper ["facing_direction"=4])c",
    R"c(setblock 3013 282 1 hopper ["facing_direction"=4])c",
    R"c(setblock 3012 281 0 chest ["minecraft:cardinal_direction"="north"])c",
    R"c(setblock 3012 285 0 lava)c",
    R"c(fill 3020 281 -4 3028 289 4 air)c",
    R"c(fill 3021 286 -3 3027 286 3 stone_bricks)c",
    R"c(fill 3023 286 -1 3025 286 1 air)c",
    R"c(fill 3021 287 -3 3027 287 -3 glass)c",
    R"c(fill 3021 287 3 3027 287 3 glass)c",
    R"c(fill 3021 287 -2 3021 287 2 glass)c",
    R"c(fill 3027 287 -2 3027 287 2 glass)c",
    R"c(fill 3021 288 -3 3027 288 -3 glass)c",
    R"c(fill 3021 288 3 3027 288 3 glass)c",
    R"c(fill 3021 288 -2 3021 288 2 glass)c",
    R"c(fill 3027 288 -2 3027 288 2 glass)c",
    R"c(fill 3022 283 -2 3026 283 -2 glass)c",
    R"c(fill 3022 283 2 3026 283 2 glass)c",
    R"c(fill 3022 283 -1 3022 283 1 glass)c",
    R"c(fill 3026 283 -1 3026 283 1 glass)c",
    R"c(fill 3023 283 -1 3025 283 1 air)c",
    R"c(fill 3022 284 -2 3026 284 -2 glass)c",
    R"c(fill 3022 284 2 3026 284 2 glass)c",
    R"c(fill 3022 284 -1 3022 284 1 glass)c",
    R"c(fill 3026 284 -1 3026 284 1 glass)c",
    R"c(fill 3023 284 -1 3025 284 1 air)c",
    R"c(fill 3022 285 -2 3026 285 -2 glass)c",
    R"c(fill 3022 285 2 3026 285 2 glass)c",
    R"c(fill 3022 285 -1 3022 285 1 glass)c",
    R"c(fill 3026 285 -1 3026 285 1 glass)c",
    R"c(fill 3023 285 -1 3025 285 1 air)c",
    R"c(fill 3022 282 -2 3026 282 2 stone_bricks)c",
    R"c(fill 3023 284 -1 3025 284 1 campfire ["extinguished"=false])c",
    R"c(setblock 3024 283 0 hopper ["facing_direction"=0])c",
    R"c(setblock 3023 283 0 hopper ["facing_direction"=5])c",
    R"c(setblock 3025 283 0 hopper ["facing_direction"=4])c",
    R"c(setblock 3024 283 -1 hopper ["facing_direction"=3])c",
    R"c(setblock 3024 283 1 hopper ["facing_direction"=2])c",
    R"c(setblock 3023 283 -1 hopper ["facing_direction"=5])c",
    R"c(setblock 3023 283 1 hopper ["facing_direction"=5])c",
    R"c(setblock 3025 283 -1 hopper ["facing_direction"=4])c",
    R"c(setblock 3025 283 1 hopper ["facing_direction"=4])c",
    R"c(setblock 3024 282 0 chest ["minecraft:cardinal_direction"="north"])c",
    R"c(fill 3032 280 -4 3040 289 4 air)c",
    R"c(fill 3033 286 -3 3039 286 3 stone_bricks)c",
    R"c(fill 3035 286 -1 3037 286 1 air)c",
    R"c(fill 3033 287 -3 3039 287 -3 glass)c",
    R"c(fill 3033 287 3 3039 287 3 glass)c",
    R"c(fill 3033 287 -2 3033 287 2 glass)c",
    R"c(fill 3039 287 -2 3039 287 2 glass)c",
    R"c(fill 3033 288 -3 3039 288 -3 glass)c",
    R"c(fill 3033 288 3 3039 288 3 glass)c",
    R"c(fill 3033 288 -2 3033 288 2 glass)c",
    R"c(fill 3039 288 -2 3039 288 2 glass)c",
    R"c(fill 3034 282 -2 3038 282 -2 glass)c",
    R"c(fill 3034 282 2 3038 282 2 glass)c",
    R"c(fill 3034 282 -1 3034 282 1 glass)c",
    R"c(fill 3038 282 -1 3038 282 1 glass)c",
    R"c(fill 3035 282 -1 3037 282 1 air)c",
    R"c(fill 3034 283 -2 3038 283 -2 glass)c",
    R"c(fill 3034 283 2 3038 283 2 glass)c",
    R"c(fill 3034 283 -1 3034 283 1 glass)c",
    R"c(fill 3038 283 -1 3038 283 1 glass)c",
    R"c(fill 3035 283 -1 3037 283 1 air)c",
    R"c(fill 3034 284 -2 3038 284 -2 glass)c",
    R"c(fill 3034 284 2 3038 284 2 glass)c",
    R"c(fill 3034 284 -1 3034 284 1 glass)c",
    R"c(fill 3038 284 -1 3038 284 1 glass)c",
    R"c(fill 3035 284 -1 3037 284 1 air)c",
    R"c(fill 3034 285 -2 3038 285 -2 glass)c",
    R"c(fill 3034 285 2 3038 285 2 glass)c",
    R"c(fill 3034 285 -1 3034 285 1 glass)c",
    R"c(fill 3038 285 -1 3038 285 1 glass)c",
    R"c(fill 3035 285 -1 3037 285 1 air)c",
    R"c(fill 3034 281 -2 3038 281 2 stone_bricks)c",
    R"c(fill 3035 284 -1 3037 284 1 magma)c",
    R"c(setblock 3036 282 0 hopper ["facing_direction"=0])c",
    R"c(setblock 3035 282 0 hopper ["facing_direction"=5])c",
    R"c(setblock 3037 282 0 hopper ["facing_direction"=4])c",
    R"c(setblock 3036 282 -1 hopper ["facing_direction"=3])c",
    R"c(setblock 3036 282 1 hopper ["facing_direction"=2])c",
    R"c(setblock 3035 282 -1 hopper ["facing_direction"=5])c",
    R"c(setblock 3035 282 1 hopper ["facing_direction"=5])c",
    R"c(setblock 3037 282 -1 hopper ["facing_direction"=4])c",
    R"c(setblock 3037 282 1 hopper ["facing_direction"=4])c",
    R"c(setblock 3036 281 0 chest ["minecraft:cardinal_direction"="north"])c",
    R"c(fill 3035 283 -1 3037 283 1 rail ["rail_direction"=0])c",
    R"c(summon hopper_minecart 3035.5 283 -0.5)c",
    R"c(summon hopper_minecart 3035.5 283 0.5)c",
    R"c(summon hopper_minecart 3035.5 283 1.5)c",
    R"c(summon hopper_minecart 3036.5 283 -0.5)c",
    R"c(summon hopper_minecart 3036.5 283 0.5)c",
    R"c(summon hopper_minecart 3036.5 283 1.5)c",
    R"c(summon hopper_minecart 3037.5 283 -0.5)c",
    R"c(summon hopper_minecart 3037.5 283 0.5)c",
    R"c(summon hopper_minecart 3037.5 283 1.5)c",
    R"c(fill 3044 281 -4 3052 289 4 air)c",
    R"c(fill 3045 286 -3 3051 286 3 stone_bricks)c",
    R"c(fill 3047 286 -1 3049 286 1 air)c",
    R"c(fill 3045 287 -3 3051 287 -3 glass)c",
    R"c(fill 3045 287 3 3051 287 3 glass)c",
    R"c(fill 3045 287 -2 3045 287 2 glass)c",
    R"c(fill 3051 287 -2 3051 287 2 glass)c",
    R"c(fill 3045 288 -3 3051 288 -3 glass)c",
    R"c(fill 3045 288 3 3051 288 3 glass)c",
    R"c(fill 3045 288 -2 3045 288 2 glass)c",
    R"c(fill 3051 288 -2 3051 288 2 glass)c",
    R"c(fill 3046 283 -2 3050 283 -2 glass)c",
    R"c(fill 3046 283 2 3050 283 2 glass)c",
    R"c(fill 3046 283 -1 3046 283 1 glass)c",
    R"c(fill 3050 283 -1 3050 283 1 glass)c",
    R"c(fill 3047 283 -1 3049 283 1 air)c",
    R"c(fill 3046 284 -2 3050 284 -2 glass)c",
    R"c(fill 3046 284 2 3050 284 2 glass)c",
    R"c(fill 3046 284 -1 3046 284 1 glass)c",
    R"c(fill 3050 284 -1 3050 284 1 glass)c",
    R"c(fill 3047 284 -1 3049 284 1 air)c",
    R"c(fill 3046 285 -2 3050 285 -2 glass)c",
    R"c(fill 3046 285 2 3050 285 2 glass)c",
    R"c(fill 3046 285 -1 3046 285 1 glass)c",
    R"c(fill 3050 285 -1 3050 285 1 glass)c",
    R"c(fill 3047 285 -1 3049 285 1 air)c",
    R"c(fill 3046 282 -2 3050 282 2 stone_bricks)c",
    R"c(fill 3047 284 -1 3049 284 1 soul_campfire ["extinguished"=false,"minecraft:cardinal_direction"="north"])c",
    R"c(setblock 3048 283 0 hopper ["facing_direction"=0])c",
    R"c(setblock 3047 283 0 hopper ["facing_direction"=5])c",
    R"c(setblock 3049 283 0 hopper ["facing_direction"=4])c",
    R"c(setblock 3048 283 -1 hopper ["facing_direction"=3])c",
    R"c(setblock 3048 283 1 hopper ["facing_direction"=2])c",
    R"c(setblock 3047 283 -1 hopper ["facing_direction"=5])c",
    R"c(setblock 3047 283 1 hopper ["facing_direction"=5])c",
    R"c(setblock 3049 283 -1 hopper ["facing_direction"=4])c",
    R"c(setblock 3049 283 1 hopper ["facing_direction"=4])c",
    R"c(setblock 3048 282 0 chest ["minecraft:cardinal_direction"="north"])c",
    R"c(fill 3056 280 -4 3064 289 4 air)c",
    R"c(fill 3057 286 -3 3063 286 3 stone_bricks)c",
    R"c(fill 3059 286 -1 3061 286 1 air)c",
    R"c(fill 3057 287 -3 3063 287 -3 glass)c",
    R"c(fill 3057 287 3 3063 287 3 glass)c",
    R"c(fill 3057 287 -2 3057 287 2 glass)c",
    R"c(fill 3063 287 -2 3063 287 2 glass)c",
    R"c(fill 3057 288 -3 3063 288 -3 glass)c",
    R"c(fill 3057 288 3 3063 288 3 glass)c",
    R"c(fill 3057 288 -2 3057 288 2 glass)c",
    R"c(fill 3063 288 -2 3063 288 2 glass)c",
    R"c(fill 3058 282 -2 3062 282 -2 glass)c",
    R"c(fill 3058 282 2 3062 282 2 glass)c",
    R"c(fill 3058 282 -1 3058 282 1 glass)c",
    R"c(fill 3062 282 -1 3062 282 1 glass)c",
    R"c(fill 3059 282 -1 3061 282 1 air)c",
    R"c(fill 3058 283 -2 3062 283 -2 glass)c",
    R"c(fill 3058 283 2 3062 283 2 glass)c",
    R"c(fill 3058 283 -1 3058 283 1 glass)c",
    R"c(fill 3062 283 -1 3062 283 1 glass)c",
    R"c(fill 3059 283 -1 3061 283 1 air)c",
    R"c(fill 3058 284 -2 3062 284 -2 glass)c",
    R"c(fill 3058 284 2 3062 284 2 glass)c",
    R"c(fill 3058 284 -1 3058 284 1 glass)c",
    R"c(fill 3062 284 -1 3062 284 1 glass)c",
    R"c(fill 3059 284 -1 3061 284 1 air)c",
    R"c(fill 3058 285 -2 3062 285 -2 glass)c",
    R"c(fill 3058 285 2 3062 285 2 glass)c",
    R"c(fill 3058 285 -1 3058 285 1 glass)c",
    R"c(fill 3062 285 -1 3062 285 1 glass)c",
    R"c(fill 3059 285 -1 3061 285 1 air)c",
    R"c(fill 3058 281 -2 3062 281 2 stone_bricks)c",
    R"c(fill 3059 284 -1 3061 284 1 stone_bricks)c",
    R"c(fill 3059 282 -1 3061 282 1 stone_bricks)c",
    R"c(setblock 3059 282 -1 redstone_block)c",
    R"c(setblock 3061 282 1 redstone_block)c",
    R"c(setblock 3058 283 -1 stone_bricks)c",
    R"c(setblock 3062 283 1 stone_bricks)c",
    R"c(setblock 3059 283 -1 golden_rail ["rail_direction"=1,"rail_data_bit"=true])c",
    R"c(setblock 3060 283 -1 rail ["rail_direction"=1])c",
    R"c(setblock 3061 283 -1 rail ["rail_direction"=7])c",
    R"c(setblock 3061 283 0 rail ["rail_direction"=8])c",
    R"c(setblock 3060 283 0 rail ["rail_direction"=1])c",
    R"c(setblock 3059 283 0 rail ["rail_direction"=6])c",
    R"c(setblock 3059 283 1 rail ["rail_direction"=9])c",
    R"c(setblock 3060 283 1 rail ["rail_direction"=1])c",
    R"c(setblock 3061 283 1 golden_rail ["rail_direction"=1,"rail_data_bit"=true])c",
    R"c(summon hopper_minecart 3059.5 283 -0.5)c",
    R"c(fill 3059 285 -1 3061 285 1 crimson_standing_sign ["ground_sign_direction"=0])c",
    R"c(fill 3059 286 -1 3061 286 1 lava)c",
    R"c(fill 3068 280 -4 3076 289 4 air)c",
    R"c(fill 3069 286 -3 3075 286 3 stone_bricks)c",
    R"c(fill 3071 286 -1 3073 286 1 air)c",
    R"c(fill 3069 287 -3 3075 287 -3 glass)c",
    R"c(fill 3069 287 3 3075 287 3 glass)c",
    R"c(fill 3069 287 -2 3069 287 2 glass)c",
    R"c(fill 3075 287 -2 3075 287 2 glass)c",
    R"c(fill 3069 288 -3 3075 288 -3 glass)c",
    R"c(fill 3069 288 3 3075 288 3 glass)c",
    R"c(fill 3069 288 -2 3069 288 2 glass)c",
    R"c(fill 3075 288 -2 3075 288 2 glass)c",
    R"c(fill 3070 282 -2 3074 282 -2 glass)c",
    R"c(fill 3070 282 2 3074 282 2 glass)c",
    R"c(fill 3070 282 -1 3070 282 1 glass)c",
    R"c(fill 3074 282 -1 3074 282 1 glass)c",
    R"c(fill 3071 282 -1 3073 282 1 air)c",
    R"c(fill 3070 283 -2 3074 283 -2 glass)c",
    R"c(fill 3070 283 2 3074 283 2 glass)c",
    R"c(fill 3070 283 -1 3070 283 1 glass)c",
    R"c(fill 3074 283 -1 3074 283 1 glass)c",
    R"c(fill 3071 283 -1 3073 283 1 air)c",
    R"c(fill 3070 284 -2 3074 284 -2 glass)c",
    R"c(fill 3070 284 2 3074 284 2 glass)c",
    R"c(fill 3070 284 -1 3070 284 1 glass)c",
    R"c(fill 3074 284 -1 3074 284 1 glass)c",
    R"c(fill 3071 284 -1 3073 284 1 air)c",
    R"c(fill 3070 285 -2 3074 285 -2 glass)c",
    R"c(fill 3070 285 2 3074 285 2 glass)c",
    R"c(fill 3070 285 -1 3070 285 1 glass)c",
    R"c(fill 3074 285 -1 3074 285 1 glass)c",
    R"c(fill 3071 285 -1 3073 285 1 air)c",
    R"c(fill 3070 281 -2 3074 281 2 stone_bricks)c",
    R"c(fill 3071 284 -1 3073 284 1 magma)c",
    R"c(fill 3071 282 -1 3073 282 1 stone_bricks)c",
    R"c(setblock 3071 282 -1 redstone_block)c",
    R"c(setblock 3073 282 1 redstone_block)c",
    R"c(setblock 3070 283 -1 stone_bricks)c",
    R"c(setblock 3074 283 1 stone_bricks)c",
    R"c(setblock 3071 283 -1 golden_rail ["rail_direction"=1,"rail_data_bit"=true])c",
    R"c(setblock 3072 283 -1 rail ["rail_direction"=1])c",
    R"c(setblock 3073 283 -1 rail ["rail_direction"=7])c",
    R"c(setblock 3073 283 0 rail ["rail_direction"=8])c",
    R"c(setblock 3072 283 0 rail ["rail_direction"=1])c",
    R"c(setblock 3071 283 0 rail ["rail_direction"=6])c",
    R"c(setblock 3071 283 1 rail ["rail_direction"=9])c",
    R"c(setblock 3072 283 1 rail ["rail_direction"=1])c",
    R"c(setblock 3073 283 1 golden_rail ["rail_direction"=1,"rail_data_bit"=true])c",
    R"c(summon hopper_minecart 3071.5 283 -0.5)c",
};

inline constexpr std::string_view kR1Clear[] = {
    R"c(kill @e[type=hopper_minecart,x=2983,y=280,z=-5,dx=94,dy=9,dz=10])c",
    R"c(kill @e[type=item,x=2983,y=280,z=-5,dx=94,dy=9,dz=10])c",
    R"c(fill 2983 280 -5 3077 289 5 air)c",
};

inline constexpr std::string_view kR2Build[] = {
    R"c(fill 2977 282 69 2999 290 91 air)c",
    R"c(fill 2978 286 70 2998 286 90 stone_bricks)c",
    R"c(fill 2978 287 70 2998 287 90 stone_bricks)c",
    R"c(fill 2979 287 71 2997 287 89 air)c",
    R"c(fill 2978 288 70 2998 288 90 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(fill 2979 288 71 2997 288 89 air)c",
    R"c(fill 2987 286 79 2989 286 81 air)c",
    R"c(fill 2986 285 78 2990 285 82 glass)c",
    R"c(fill 2986 284 78 2990 284 82 glass)c",
    R"c(fill 2987 285 79 2989 285 81 air)c",
    R"c(fill 2987 284 79 2989 284 81 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(setblock 2988 285 80 lava)c",
    R"c(fill 3001 282 69 3023 290 91 air)c",
    R"c(fill 3002 286 70 3022 286 90 stone_bricks)c",
    R"c(fill 3002 287 70 3022 287 90 stone_bricks)c",
    R"c(fill 3003 287 71 3021 287 89 air)c",
    R"c(fill 3002 288 70 3022 288 90 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(fill 3003 288 71 3021 288 89 air)c",
    R"c(fill 3011 286 79 3013 286 81 air)c",
    R"c(fill 3010 285 78 3014 285 82 glass)c",
    R"c(fill 3010 284 78 3014 284 82 glass)c",
    R"c(fill 3011 285 79 3013 285 81 air)c",
    R"c(fill 3011 284 79 3013 284 81 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(setblock 3012 285 80 lava)c",
};

inline constexpr std::string_view kR2Water[] = {
    R"c(fill 2979 287 71 2979 287 89 water)c",
    R"c(fill 2997 287 71 2997 287 89 water)c",
    R"c(fill 2980 287 71 2996 287 71 water)c",
    R"c(fill 2980 287 89 2996 287 89 water)c",
    R"c(setblock 3003 287 71 glowstone)c",
    R"c(setblock 3003 287 89 glowstone)c",
    R"c(setblock 3021 287 71 glowstone)c",
    R"c(setblock 3021 287 89 glowstone)c",
    R"c(setblock 3004 287 71 stone_bricks)c",
    R"c(setblock 3004 287 89 stone_bricks)c",
    R"c(setblock 3020 287 71 stone_bricks)c",
    R"c(setblock 3020 287 89 stone_bricks)c",
    R"c(setblock 3003 287 72 stone_bricks)c",
    R"c(setblock 3003 287 88 stone_bricks)c",
    R"c(setblock 3021 287 72 stone_bricks)c",
    R"c(setblock 3021 287 88 stone_bricks)c",
    R"c(fill 3003 287 73 3003 287 87 water)c",
    R"c(fill 3021 287 73 3021 287 87 water)c",
    R"c(fill 3005 287 71 3019 287 71 water)c",
    R"c(fill 3005 287 89 3019 287 89 water)c",
    R"c(setblock 3003 288 71 flowing_water)c",
    R"c(setblock 3003 288 89 flowing_water)c",
    R"c(setblock 3021 288 71 flowing_water)c",
    R"c(setblock 3021 288 89 flowing_water)c",
};

inline constexpr std::string_view kR2Clear[] = {
    R"c(fill 2977 282 69 3023 290 91 air)c",
};

inline constexpr std::string_view kR3Build[] = {
    R"c(fill 2974 282 149 2996 290 171 air)c",
    R"c(fill 2975 286 150 2995 286 170 stone_bricks)c",
    R"c(fill 2975 287 150 2995 287 170 stone_bricks)c",
    R"c(fill 2976 287 151 2994 287 169 air)c",
    R"c(fill 2975 288 150 2995 288 170 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(fill 2976 288 151 2994 288 169 air)c",
    R"c(fill 2984 286 159 2986 286 161 air)c",
    R"c(fill 2983 285 158 2987 285 162 glass)c",
    R"c(fill 2983 284 158 2987 284 162 glass)c",
    R"c(fill 2984 285 159 2986 285 161 air)c",
    R"c(fill 2984 284 159 2986 284 161 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(setblock 2985 285 160 lava)c",
    R"c(setblock 2976 287 151 glowstone)c",
    R"c(setblock 2976 287 169 glowstone)c",
    R"c(setblock 2994 287 151 glowstone)c",
    R"c(setblock 2994 287 169 glowstone)c",
    R"c(setblock 2977 287 151 stone_bricks)c",
    R"c(setblock 2977 287 169 stone_bricks)c",
    R"c(setblock 2993 287 151 stone_bricks)c",
    R"c(setblock 2993 287 169 stone_bricks)c",
    R"c(setblock 2976 287 152 stone_bricks)c",
    R"c(setblock 2976 287 168 stone_bricks)c",
    R"c(setblock 2994 287 152 stone_bricks)c",
    R"c(setblock 2994 287 168 stone_bricks)c",
    R"c(fill 2976 287 153 2976 287 167 water)c",
    R"c(fill 2994 287 153 2994 287 167 water)c",
    R"c(fill 2978 287 151 2992 287 151 water)c",
    R"c(fill 2978 287 169 2992 287 169 water)c",
    R"c(setblock 2976 288 151 flowing_water)c",
    R"c(setblock 2976 288 169 flowing_water)c",
    R"c(setblock 2994 288 151 flowing_water)c",
    R"c(setblock 2994 288 169 flowing_water)c",
    R"c(fill 3004 282 148 3027 290 171 air)c",
    R"c(fill 3005 286 149 3026 286 170 stone_bricks)c",
    R"c(fill 3005 287 149 3026 287 170 stone_bricks)c",
    R"c(fill 3006 287 150 3025 287 169 air)c",
    R"c(fill 3005 288 149 3026 288 170 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(fill 3006 288 150 3025 288 169 air)c",
    R"c(fill 3014 286 158 3017 286 161 air)c",
    R"c(fill 3013 285 157 3018 285 162 glass)c",
    R"c(fill 3013 284 157 3018 284 162 glass)c",
    R"c(fill 3014 285 158 3017 285 161 air)c",
    R"c(fill 3014 284 158 3017 284 161 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(fill 3014 285 158 3017 285 161 lava)c",
    R"c(setblock 3006 287 150 glowstone)c",
    R"c(setblock 3006 287 169 glowstone)c",
    R"c(setblock 3025 287 150 glowstone)c",
    R"c(setblock 3025 287 169 glowstone)c",
    R"c(setblock 3007 287 150 stone_bricks)c",
    R"c(setblock 3007 287 169 stone_bricks)c",
    R"c(setblock 3024 287 150 stone_bricks)c",
    R"c(setblock 3024 287 169 stone_bricks)c",
    R"c(setblock 3006 287 151 stone_bricks)c",
    R"c(setblock 3006 287 168 stone_bricks)c",
    R"c(setblock 3025 287 151 stone_bricks)c",
    R"c(setblock 3025 287 168 stone_bricks)c",
    R"c(fill 3006 287 152 3006 287 167 water)c",
    R"c(fill 3025 287 152 3025 287 167 water)c",
    R"c(fill 3008 287 150 3023 287 150 water)c",
    R"c(fill 3008 287 169 3023 287 169 water)c",
    R"c(setblock 3006 288 150 flowing_water)c",
    R"c(setblock 3006 288 169 flowing_water)c",
    R"c(setblock 3025 288 150 flowing_water)c",
    R"c(setblock 3025 288 169 flowing_water)c",
};

inline constexpr std::string_view kR3Clear[] = {
    R"c(fill 2974 282 149 2996 290 171 air)c",
    R"c(fill 3004 282 148 3027 290 171 air)c",
};

inline constexpr std::string_view kR4Build[] = {
    R"c(kill @e[type=villager_v2,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(kill @e[type=witch,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(kill @e[type=zombie,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(kill @e[type=zombie_villager_v2,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(kill @e[type=iron_golem,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(kill @e[type=item,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(fill 2991 285 231 3033 295 249 air)c",
    R"c(fill 2993 286 232 3031 286 247 stone_bricks)c",
    R"c(fill 2993 287 233 3008 288 233 glass)c",
    R"c(fill 2993 287 247 3008 288 247 glass)c",
    R"c(fill 2993 287 234 2993 288 246 glass)c",
    R"c(fill 3008 287 234 3008 288 246 glass)c",
    R"c(fill 3021 287 233 3031 288 233 glass)c",
    R"c(fill 3021 287 247 3031 288 247 glass)c",
    R"c(fill 3021 287 234 3021 288 246 glass)c",
    R"c(fill 3031 287 234 3031 288 246 glass)c",
    R"c(fill 2997 287 239 2999 289 241 glass)c",
    R"c(fill 2998 287 240 2998 288 240 air)c",
    R"c(fill 3003 287 239 3005 289 241 glass)c",
    R"c(fill 3004 287 240 3004 288 240 air)c",
    R"c(fill 3004 287 241 3004 288 241 air)c",
    R"c(fill 3014 287 239 3016 288 241 glass)c",
    R"c(fill 3015 287 240 3015 288 240 air)c",
    R"c(fill 3014 289 239 3016 289 241 stone_bricks)c",
    R"c(fill 3012 291 237 3018 291 243 stone_bricks)c",
    R"c(fill 3012 292 237 3018 292 243 stone_bricks)c",
    R"c(fill 3013 292 238 3017 292 242 water)c",
    R"c(fill 3025 287 239 3027 289 241 glass)c",
    R"c(fill 3026 287 240 3026 288 240 air)c",
    R"c(fill 3026 287 241 3026 288 241 air)c",
    R"c(summon villager 2998 287 240 0 0 minecraft:spawn_cleric)c",
    R"c(summon villager 3004 287 240 0 0 minecraft:spawn_cleric)c",
    R"c(summon villager 3015 287 240 0 0 minecraft:spawn_cleric)c",
    R"c(summon villager 3026 287 240 0 0 minecraft:spawn_cleric)c",
};

inline constexpr std::string_view kR4Clear[] = {
    R"c(kill @e[type=villager_v2,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(kill @e[type=witch,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(kill @e[type=zombie,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(kill @e[type=zombie_villager_v2,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(kill @e[type=iron_golem,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(kill @e[type=item,x=2991,y=285,z=231,dx=42,dy=10,dz=18])c",
    R"c(fill 2991 285 231 3033 295 249 air)c",
};

inline constexpr Pos kR5Cell = {3015, 287, 240};   // 闪电格里村民的脚
inline constexpr int kR5Gaps[] = {6, 4, 2, 0};   // 离闪电格北边玻璃隔几格，从远到近
inline constexpr Pos kR5Rods[] = {{3015, 287, 232}, {3015, 287, 234}, {3015, 287, 236}, {3015, 287, 238}};   // 避雷针那格，和 kR5Gaps 同序
inline constexpr std::string_view kR5Swap[] = {
    R"c(kill @e[type=villager_v2,x=3015,y=287,z=240,dx=0,dy=1,dz=0])c",
    R"c(kill @e[type=witch,x=3015,y=287,z=240,dx=0,dy=1,dz=0])c",
    R"c(summon villager 3015 287 240 0 0 minecraft:spawn_cleric)c",
};

inline constexpr std::string_view kR5Rod0[] = {
    R"c(setblock 3015 287 232 lightning_rod ["facing_direction"=1])c",
};

inline constexpr std::string_view kR5Rod1[] = {
    R"c(setblock 3015 287 234 lightning_rod ["facing_direction"=1])c",
};

inline constexpr std::string_view kR5Rod2[] = {
    R"c(setblock 3015 287 236 lightning_rod ["facing_direction"=1])c",
};

inline constexpr std::string_view kR5Rod3[] = {
    R"c(setblock 3015 287 238 lightning_rod ["facing_direction"=1])c",
};

inline constexpr std::span<std::string_view const> kR5Rod[] = {kR5Rod0, kR5Rod1, kR5Rod2, kR5Rod3};   // 和 kR5Gaps 同序
inline constexpr std::string_view kR5Bolt0[] = {
    R"c(summon lightning_bolt 3015 288 232)c",
};

inline constexpr std::string_view kR5Bolt1[] = {
    R"c(summon lightning_bolt 3015 288 234)c",
};

inline constexpr std::string_view kR5Bolt2[] = {
    R"c(summon lightning_bolt 3015 288 236)c",
};

inline constexpr std::string_view kR5Bolt3[] = {
    R"c(summon lightning_bolt 3015 288 238)c",
};

inline constexpr std::span<std::string_view const> kR5Bolt[] = {kR5Bolt0, kR5Bolt1, kR5Bolt2, kR5Bolt3};   // 和 kR5Gaps 同序
inline constexpr std::string_view kR5Unrod0[] = {
    R"c(setblock 3015 287 232 air)c",
    R"c(fill 3014 287 231 3016 287 233 air replace fire)c",
};

inline constexpr std::string_view kR5Unrod1[] = {
    R"c(setblock 3015 287 234 air)c",
    R"c(fill 3014 287 233 3016 287 235 air replace fire)c",
};

inline constexpr std::string_view kR5Unrod2[] = {
    R"c(setblock 3015 287 236 air)c",
    R"c(fill 3014 287 235 3016 287 237 air replace fire)c",
};

inline constexpr std::string_view kR5Unrod3[] = {
    R"c(setblock 3015 287 238 air)c",
    R"c(fill 3014 287 237 3016 287 239 air replace fire)c",
};

inline constexpr std::span<std::string_view const> kR5Unrod[] = {kR5Unrod0, kR5Unrod1, kR5Unrod2, kR5Unrod3};   // 和 kR5Gaps 同序
inline constexpr std::string_view kT8Build[] = {
    R"c(fill 3011 286 -163 3170 290 -157 air)c",
    R"c(fill 3011 286 -163 3170 286 -157 glass)c",
    R"c(fill 3011 287 -163 3170 288 -163 glass)c",
    R"c(fill 3011 287 -157 3170 288 -157 glass)c",
    R"c(fill 3171 287 -163 3171 288 -157 glass)c",
    R"c(fill 3155 287 -162 3155 288 -158 glass)c",
    R"c(fill 3018 287 -162 3018 288 -158 glass)c",
    R"c(fill 3022 287 -162 3022 288 -158 glass)c",
};

inline constexpr std::string_view kT8Clear[] = {
    R"c(fill 3011 286 -163 3171 290 -157 air)c",
    R"c(fill 3016 220 -165 3024 223 -155 air)c",
};

inline constexpr std::string_view kT8PenFloor[] = {
    R"c(fill 3019 286 -162 3021 286 -158 glass)c",
};

inline constexpr std::string_view kT8PenOpen[] = {
    R"c(fill 3019 286 -162 3021 286 -158 air)c",
};

inline constexpr std::string_view kT8DropClear[] = {
    R"c(fill 3016 220 -165 3024 223 -155 air)c",
};

inline constexpr std::string_view kT8DropCage0[] = {
    R"c(fill 3016 220 -165 3024 220 -155 glass)c",
    R"c(fill 3016 221 -165 3024 223 -165 glass)c",
    R"c(fill 3016 221 -155 3024 223 -155 glass)c",
    R"c(fill 3016 221 -165 3016 223 -155 glass)c",
    R"c(fill 3024 221 -165 3024 223 -155 glass)c",
};

inline constexpr std::span<std::string_view const> kT8DropCage[] = {kT8DropCage0};   // 和 kT8Drops 同序
inline constexpr int kT8Drops[] = {66};   // 往下掉几格，从深到浅
inline constexpr double kT8Near[] = {3020.5, 287, -159.5};   // 12-07：村边小围栏里站的地方
inline constexpr int kT8PenX = 3018;   // 村边围栏西墙
inline constexpr double kT8Hold[] = {3163.5, 287, -159.5};   // 12-06 晚：铁傀儡关在笼子里这一格
inline constexpr int kT8CageX = 3155;   // 笼子西墙，笼子里 x 比它大
inline constexpr int kT10Dists[] = {88, 96, 100, 104};   // 前哨床头离中心床几格（x 差）
// 每档：床头、村民格（村民的脚）、酿造台，和 kT10Dists 同序
inline constexpr Pos kT10Beds[] = {{3088, 282, -160}, {3096, 282, -160}, {3100, 282, -160}, {3104, 282, -160}};
inline constexpr Pos kT10Pods[] = {{3086, 283, -160}, {3094, 283, -160}, {3098, 283, -160}, {3102, 283, -160}};
inline constexpr Pos kT10Jobs[] = {{3086, 283, -161}, {3094, 283, -161}, {3098, 283, -161}, {3102, 283, -161}};
inline constexpr std::string_view kT10Build88[] = {
    R"c(kill @e[type=villager_v2,x=3086,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3085 282 -161 3088 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3094,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3093 282 -161 3096 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3098,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3097 282 -161 3100 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3102,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3101 282 -161 3104 285 -159 air)c",
    R"c(fill 3085 282 -161 3087 285 -159 glass)c",
    R"c(fill 3086 283 -160 3086 284 -160 air)c",
    R"c(setblock 3088 282 -160 bed ["direction"=0,"head_piece_bit"=true])c",
    R"c(setblock 3086 283 -161 brewing_stand)c",
    R"c(summon villager 3086 283 -160 0 0 minecraft:spawn_cleric)c",
};

inline constexpr std::string_view kT10Build96[] = {
    R"c(kill @e[type=villager_v2,x=3086,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3085 282 -161 3088 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3094,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3093 282 -161 3096 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3098,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3097 282 -161 3100 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3102,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3101 282 -161 3104 285 -159 air)c",
    R"c(fill 3093 282 -161 3095 285 -159 glass)c",
    R"c(fill 3094 283 -160 3094 284 -160 air)c",
    R"c(setblock 3096 282 -160 bed ["direction"=0,"head_piece_bit"=true])c",
    R"c(setblock 3094 283 -161 brewing_stand)c",
    R"c(summon villager 3094 283 -160 0 0 minecraft:spawn_cleric)c",
};

inline constexpr std::string_view kT10Build100[] = {
    R"c(kill @e[type=villager_v2,x=3086,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3085 282 -161 3088 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3094,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3093 282 -161 3096 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3098,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3097 282 -161 3100 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3102,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3101 282 -161 3104 285 -159 air)c",
    R"c(fill 3097 282 -161 3099 285 -159 glass)c",
    R"c(fill 3098 283 -160 3098 284 -160 air)c",
    R"c(setblock 3100 282 -160 bed ["direction"=0,"head_piece_bit"=true])c",
    R"c(setblock 3098 283 -161 brewing_stand)c",
    R"c(summon villager 3098 283 -160 0 0 minecraft:spawn_cleric)c",
};

inline constexpr std::string_view kT10Build104[] = {
    R"c(kill @e[type=villager_v2,x=3086,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3085 282 -161 3088 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3094,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3093 282 -161 3096 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3098,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3097 282 -161 3100 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3102,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3101 282 -161 3104 285 -159 air)c",
    R"c(fill 3101 282 -161 3103 285 -159 glass)c",
    R"c(fill 3102 283 -160 3102 284 -160 air)c",
    R"c(setblock 3104 282 -160 bed ["direction"=0,"head_piece_bit"=true])c",
    R"c(setblock 3102 283 -161 brewing_stand)c",
    R"c(summon villager 3102 283 -160 0 0 minecraft:spawn_cleric)c",
};

inline constexpr std::span<std::string_view const> kT10Build[] = {kT10Build88, kT10Build96, kT10Build100, kT10Build104};   // 和 kT10Dists 同序
inline constexpr std::string_view kT10Clear[] = {
    R"c(kill @e[type=villager_v2,x=3086,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3085 282 -161 3088 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3094,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3093 282 -161 3096 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3098,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3097 282 -161 3100 285 -159 air)c",
    R"c(kill @e[type=villager_v2,x=3102,y=283,z=-160,dx=0,dy=1,dz=0])c",
    R"c(fill 3101 282 -161 3104 285 -159 air)c",
};

inline constexpr int kR7X = 3000, kR7Z = 320, kR7F = 283;   // 井 x kR7X..+1、z kR7Z..+1，井底 y=kR7F
// 四个活塞头进的格子（y=kR7F），顺序 西、东、北、南
inline constexpr Cell kR7Heads[] = {{3000, 320}, {3001, 321}, {3001, 320}, {3000, 321}};
inline constexpr std::string_view kR7Sides[] = {"西", "东", "北", "南"};
// 12-05：四个活塞在哪（同样的顺序）；活塞头要是往外推，会出现在活塞背后那格（贴着的侦测器那格）
inline constexpr Cell kR7PistonAt[] = {{2999, 320}, {3002, 321}, {3001, 319}, {3000, 322}};
inline constexpr Cell kR7Behind[] = {{2998, 320}, {3003, 321}, {3001, 318}, {3000, 323}};
inline constexpr int kR7Ceil = 286;   // 12-05：井盖那一层；铁傀儡站在井底（脚 kR7F）头顶碰不到它
inline constexpr Pos kR7Hoppers[] = {{3000, 282, 320}, {3001, 282, 320}, {3000, 282, 321}, {3001, 282, 321}};
inline constexpr Pos kR7Chest = {3001, 281, 321}, kR7Disp = {3000, 286, 320}, kR7Red = {3000, 287, 320};
inline constexpr Pos kR7BoxMin = {2994, 279, 309}, kR7BoxMax = {3007, 291, 327};
inline constexpr std::string_view kR7Build[] = {
    R"c(kill @e[type=thrown_trident,x=2994,y=279,z=309,dx=13,dy=12,dz=18])c",
    R"c(kill @e[type=iron_golem,x=2994,y=279,z=309,dx=13,dy=12,dz=18])c",
    R"c(kill @e[type=item,x=2994,y=279,z=309,dx=13,dy=12,dz=18])c",
    R"c(fill 2994 279 309 3007 291 327 air)c",
    R"c(fill 2998 287 310 3004 287 312 glass)c",
    R"c(setblock 3000 282 320 hopper ["facing_direction"=5])c",
    R"c(setblock 3001 282 320 hopper ["facing_direction"=3])c",
    R"c(setblock 3000 282 321 hopper ["facing_direction"=5])c",
    R"c(setblock 3001 282 321 hopper ["facing_direction"=0])c",
    R"c(setblock 3001 281 321 chest ["minecraft:cardinal_direction"="north"])c",
    R"c(fill 2999 283 319 3002 283 319 glass)c",
    R"c(fill 2999 283 322 3002 283 322 glass)c",
    R"c(fill 2999 283 320 2999 283 321 glass)c",
    R"c(fill 3002 283 320 3002 283 321 glass)c",
    R"c(fill 2999 284 319 3002 284 319 glass)c",
    R"c(fill 2999 284 322 3002 284 322 glass)c",
    R"c(fill 2999 284 320 2999 284 321 glass)c",
    R"c(fill 3002 284 320 3002 284 321 glass)c",
    R"c(fill 2999 285 319 3002 285 319 glass)c",
    R"c(fill 2999 285 322 3002 285 322 glass)c",
    R"c(fill 2999 285 320 2999 285 321 glass)c",
    R"c(fill 3002 285 320 3002 285 321 glass)c",
    R"c(fill 2999 286 319 3002 286 319 glass)c",
    R"c(fill 2999 286 322 3002 286 322 glass)c",
    R"c(fill 2999 286 320 2999 286 321 glass)c",
    R"c(fill 3002 286 320 3002 286 321 glass)c",
    R"c(fill 3000 286 320 3001 286 321 glass)c",
    R"c(setblock 3000 286 320 dispenser ["facing_direction"=0,"triggered_bit"=false])c",
};

inline constexpr std::string_view kR7Pistons0[] = {
    R"c(setblock 2999 283 320 piston ["facing_direction"=5])c",
    R"c(setblock 3002 283 321 piston ["facing_direction"=4])c",
    R"c(setblock 3001 283 319 piston ["facing_direction"=3])c",
    R"c(setblock 3000 283 322 piston ["facing_direction"=2])c",
};

inline constexpr std::string_view kR7Pistons1[] = {
    R"c(setblock 2999 283 320 piston ["facing_direction"=4])c",
    R"c(setblock 3002 283 321 piston ["facing_direction"=5])c",
    R"c(setblock 3001 283 319 piston ["facing_direction"=2])c",
    R"c(setblock 3000 283 322 piston ["facing_direction"=3])c",
};

inline constexpr std::span<std::string_view const> kR7Pistons[] = {kR7Pistons0, kR7Pistons1};   // 0 照文档，1 反过来
inline constexpr std::string_view kR7Obs0[] = {
    R"c(setblock 2998 283 320 observer ["minecraft:facing_direction"="west","powered_bit"=false])c",
    R"c(setblock 2997 283 320 observer ["minecraft:facing_direction"="east","powered_bit"=false])c",
    R"c(setblock 3003 283 321 observer ["minecraft:facing_direction"="east","powered_bit"=false])c",
    R"c(setblock 3004 283 321 observer ["minecraft:facing_direction"="west","powered_bit"=false])c",
    R"c(setblock 3001 283 318 observer ["minecraft:facing_direction"="north","powered_bit"=false])c",
    R"c(setblock 3001 283 317 observer ["minecraft:facing_direction"="south","powered_bit"=false])c",
    R"c(setblock 3000 283 323 observer ["minecraft:facing_direction"="south","powered_bit"=false])c",
    R"c(setblock 3000 283 324 observer ["minecraft:facing_direction"="north","powered_bit"=false])c",
};

inline constexpr std::string_view kR7Obs1[] = {
    R"c(setblock 2998 283 320 observer ["minecraft:facing_direction"="east","powered_bit"=false])c",
    R"c(setblock 2997 283 320 observer ["minecraft:facing_direction"="west","powered_bit"=false])c",
    R"c(setblock 3003 283 321 observer ["minecraft:facing_direction"="west","powered_bit"=false])c",
    R"c(setblock 3004 283 321 observer ["minecraft:facing_direction"="east","powered_bit"=false])c",
    R"c(setblock 3001 283 318 observer ["minecraft:facing_direction"="south","powered_bit"=false])c",
    R"c(setblock 3001 283 317 observer ["minecraft:facing_direction"="north","powered_bit"=false])c",
    R"c(setblock 3000 283 323 observer ["minecraft:facing_direction"="north","powered_bit"=false])c",
    R"c(setblock 3000 283 324 observer ["minecraft:facing_direction"="south","powered_bit"=false])c",
};

inline constexpr std::span<std::string_view const> kR7Obs[] = {kR7Obs0, kR7Obs1};   // 0 照文档（脸），1 转 180°
inline constexpr std::string_view kR7ObsOff[] = {
    R"c(setblock 2998 283 320 air)c",
    R"c(setblock 2997 283 320 air)c",
    R"c(setblock 3003 283 321 air)c",
    R"c(setblock 3004 283 321 air)c",
    R"c(setblock 3001 283 318 air)c",
    R"c(setblock 3001 283 317 air)c",
    R"c(setblock 3000 283 323 air)c",
    R"c(setblock 3000 283 324 air)c",
};

inline constexpr std::string_view kR7Wet[] = {
    R"c(fill 3000 283 320 3001 283 321 water replace air)c",
};

inline constexpr std::string_view kR7Dry[] = {
    R"c(fill 3000 283 320 3001 283 321 air replace water)c",
    R"c(fill 3000 283 320 3001 283 321 air replace flowing_water)c",
};

inline constexpr std::string_view kR7Clear[] = {
    R"c(kill @e[type=thrown_trident,x=2994,y=279,z=309,dx=13,dy=12,dz=18])c",
    R"c(kill @e[type=iron_golem,x=2994,y=279,z=309,dx=13,dy=12,dz=18])c",
    R"c(kill @e[type=item,x=2994,y=279,z=309,dx=13,dy=12,dz=18])c",
    R"c(fill 2994 279 309 3007 291 327 air)c",
};

inline constexpr std::string_view kT9Names[] = {"荧石", "下半砖", "活板门", "火把", "按钮", "地毯", "玻璃", "空白"};
inline constexpr int kT9Blank = 7;   // 空白对照：什么都不放
inline constexpr Spot kT9Spots[] = {{0, 2994, -166}, {0, 3003, -160}, {0, 2997, -154}, {1, 3006, -166}, {1, 2997, -160}, {1, 3003, -154}, {2, 2994, -154}, {2, 3000, -163}, {2, 3006, -163}, {3, 3006, -154}, {3, 3000, -157}, {3, 2994, -163}, {4, 3000, -166}, {4, 3003, -157}, {4, 2994, -157}, {5, 3000, -154}, {5, 2997, -163}, {5, 3006, -157}, {6, 2994, -160}, {6, 3003, -163}, {6, 2997, -166}, {7, 3006, -160}, {7, 2997, -157}, {7, 3003, -166}};
inline constexpr std::string_view kT9Build[] = {
    R"c(fill 2991 287 -169 3009 288 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 air)c",
    R"c(fill 2991 286 -169 3009 286 -151 stone_bricks)c",
    R"c(fill 2999 286 -161 3001 286 -159 air)c",
    R"c(setblock 2994 287 -166 glowstone)c",
    R"c(setblock 3003 287 -160 glowstone)c",
    R"c(setblock 2997 287 -154 glowstone)c",
    R"c(setblock 3006 287 -166 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(setblock 2997 287 -160 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(setblock 3003 287 -154 polished_andesite_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(setblock 2994 287 -154 trapdoor ["direction"=0,"open_bit"=false,"upside_down_bit"=false])c",
    R"c(setblock 3000 287 -163 trapdoor ["direction"=0,"open_bit"=false,"upside_down_bit"=false])c",
    R"c(setblock 3006 287 -163 trapdoor ["direction"=0,"open_bit"=false,"upside_down_bit"=false])c",
    R"c(setblock 3006 287 -154 torch ["torch_facing_direction"="top"])c",
    R"c(setblock 3000 287 -157 torch ["torch_facing_direction"="top"])c",
    R"c(setblock 2994 287 -163 torch ["torch_facing_direction"="top"])c",
    R"c(setblock 3000 287 -166 stone_button ["facing_direction"=1,"button_pressed_bit"=false])c",
    R"c(setblock 3003 287 -157 stone_button ["facing_direction"=1,"button_pressed_bit"=false])c",
    R"c(setblock 2994 287 -157 stone_button ["facing_direction"=1,"button_pressed_bit"=false])c",
    R"c(setblock 3000 287 -154 white_carpet)c",
    R"c(setblock 2997 287 -163 white_carpet)c",
    R"c(setblock 3006 287 -157 white_carpet)c",
    R"c(setblock 2994 287 -160 glass)c",
    R"c(setblock 3003 287 -163 glass)c",
    R"c(setblock 2997 287 -166 glass)c",
};


inline constexpr int kHX = 3000, kHZ = -560, kHBedY = 282, kHPodY = 283;   // 小村中心（中心床床头）
inline constexpr Zone kZone_h = {2960, 250, -640, 80, 90, 160};   // 小村（只有 mod 有，12-05）
inline constexpr Go kGo_h = {{3000.5, 296, -584.5}, {3000.5, 282, -559.5}};
inline constexpr Go kGo_h_top = {{3000.5, 306, -559.5}, {3000.5, 282, -559.4}};
inline constexpr Pod kHPods[] = {{3011, -555, -554}, {3011, -566, -567}, {3013, -555, -554}, {3013, -566, -567}, {3015, -555, -554}, {3015, -566, -567}, {3017, -555, -554}, {3017, -566, -567}, {3019, -555, -554}, {3019, -566, -567}};   // 离中心床近的在前
inline constexpr Cell kHBeds[] = {{3000, -560}, {3011, -563}, {3012, -563}, {3013, -563}, {3014, -563}, {3015, -563}, {3011, -561}, {3012, -561}, {3013, -561}, {3014, -561}, {3015, -561}, {3011, -559}, {3012, -559}, {3013, -559}, {3014, -559}, {3015, -559}, {3011, -557}, {3012, -557}, {3013, -557}, {3014, -557}};   // 床头；第一张是中心床
struct Rect { int x1, z1, x2, z2; };   // 含两头
inline constexpr Rect kHHole = {2999, -562, 3001, -559};   // 每档平台都空出来的中心床那一圈
inline constexpr int kHFeet[] = {-6, -4, -2, 0, 2, 4, 6};   // T12：脚比中心床高几格
inline constexpr int kHPlatY[] = {275, 277, 279, 281, 283, 285, 287};   // 和 kHFeet 同序：平台方块那一层
inline constexpr std::string_view kHLevel0[] = {
    R"c(fill 2992 275 -568 3008 275 -563 air)c",
    R"c(fill 2992 275 -558 3008 275 -552 air)c",
    R"c(fill 2992 275 -562 2998 275 -559 air)c",
    R"c(fill 3002 275 -562 3008 275 -559 air)c",
    R"c(fill 2992 277 -568 3008 277 -563 air)c",
    R"c(fill 2992 277 -558 3008 277 -552 air)c",
    R"c(fill 2992 277 -562 2998 277 -559 air)c",
    R"c(fill 3002 277 -562 3008 277 -559 air)c",
    R"c(fill 2992 279 -568 3008 279 -563 air)c",
    R"c(fill 2992 279 -558 3008 279 -552 air)c",
    R"c(fill 2992 279 -562 2998 279 -559 air)c",
    R"c(fill 3002 279 -562 3008 279 -559 air)c",
    R"c(fill 2992 281 -568 3008 281 -563 air)c",
    R"c(fill 2992 281 -558 3008 281 -552 air)c",
    R"c(fill 2992 281 -562 2998 281 -559 air)c",
    R"c(fill 3002 281 -562 3008 281 -559 air)c",
    R"c(fill 2992 283 -568 3008 283 -563 air)c",
    R"c(fill 2992 283 -558 3008 283 -552 air)c",
    R"c(fill 2992 283 -562 2998 283 -559 air)c",
    R"c(fill 3002 283 -562 3008 283 -559 air)c",
    R"c(fill 2992 285 -568 3008 285 -563 air)c",
    R"c(fill 2992 285 -558 3008 285 -552 air)c",
    R"c(fill 2992 285 -562 2998 285 -559 air)c",
    R"c(fill 3002 285 -562 3008 285 -559 air)c",
    R"c(fill 2992 286 -568 3008 286 -563 air)c",
    R"c(fill 2992 286 -558 3008 286 -552 air)c",
    R"c(fill 2992 286 -562 2998 286 -559 air)c",
    R"c(fill 3002 286 -562 3008 286 -559 air)c",
    R"c(fill 2992 287 -568 3008 287 -563 air)c",
    R"c(fill 2992 287 -558 3008 287 -552 air)c",
    R"c(fill 2992 287 -562 2998 287 -559 air)c",
    R"c(fill 3002 287 -562 3008 287 -559 air)c",
    R"c(fill 2992 275 -568 3008 275 -563 stone_bricks)c",
    R"c(fill 2992 275 -558 3008 275 -552 stone_bricks)c",
    R"c(fill 2992 275 -562 2998 275 -559 stone_bricks)c",
    R"c(fill 3002 275 -562 3008 275 -559 stone_bricks)c",
};

inline constexpr std::string_view kHLevel1[] = {
    R"c(fill 2992 275 -568 3008 275 -563 air)c",
    R"c(fill 2992 275 -558 3008 275 -552 air)c",
    R"c(fill 2992 275 -562 2998 275 -559 air)c",
    R"c(fill 3002 275 -562 3008 275 -559 air)c",
    R"c(fill 2992 277 -568 3008 277 -563 air)c",
    R"c(fill 2992 277 -558 3008 277 -552 air)c",
    R"c(fill 2992 277 -562 2998 277 -559 air)c",
    R"c(fill 3002 277 -562 3008 277 -559 air)c",
    R"c(fill 2992 279 -568 3008 279 -563 air)c",
    R"c(fill 2992 279 -558 3008 279 -552 air)c",
    R"c(fill 2992 279 -562 2998 279 -559 air)c",
    R"c(fill 3002 279 -562 3008 279 -559 air)c",
    R"c(fill 2992 281 -568 3008 281 -563 air)c",
    R"c(fill 2992 281 -558 3008 281 -552 air)c",
    R"c(fill 2992 281 -562 2998 281 -559 air)c",
    R"c(fill 3002 281 -562 3008 281 -559 air)c",
    R"c(fill 2992 283 -568 3008 283 -563 air)c",
    R"c(fill 2992 283 -558 3008 283 -552 air)c",
    R"c(fill 2992 283 -562 2998 283 -559 air)c",
    R"c(fill 3002 283 -562 3008 283 -559 air)c",
    R"c(fill 2992 285 -568 3008 285 -563 air)c",
    R"c(fill 2992 285 -558 3008 285 -552 air)c",
    R"c(fill 2992 285 -562 2998 285 -559 air)c",
    R"c(fill 3002 285 -562 3008 285 -559 air)c",
    R"c(fill 2992 286 -568 3008 286 -563 air)c",
    R"c(fill 2992 286 -558 3008 286 -552 air)c",
    R"c(fill 2992 286 -562 2998 286 -559 air)c",
    R"c(fill 3002 286 -562 3008 286 -559 air)c",
    R"c(fill 2992 287 -568 3008 287 -563 air)c",
    R"c(fill 2992 287 -558 3008 287 -552 air)c",
    R"c(fill 2992 287 -562 2998 287 -559 air)c",
    R"c(fill 3002 287 -562 3008 287 -559 air)c",
    R"c(fill 2992 277 -568 3008 277 -563 stone_bricks)c",
    R"c(fill 2992 277 -558 3008 277 -552 stone_bricks)c",
    R"c(fill 2992 277 -562 2998 277 -559 stone_bricks)c",
    R"c(fill 3002 277 -562 3008 277 -559 stone_bricks)c",
};

inline constexpr std::string_view kHLevel2[] = {
    R"c(fill 2992 275 -568 3008 275 -563 air)c",
    R"c(fill 2992 275 -558 3008 275 -552 air)c",
    R"c(fill 2992 275 -562 2998 275 -559 air)c",
    R"c(fill 3002 275 -562 3008 275 -559 air)c",
    R"c(fill 2992 277 -568 3008 277 -563 air)c",
    R"c(fill 2992 277 -558 3008 277 -552 air)c",
    R"c(fill 2992 277 -562 2998 277 -559 air)c",
    R"c(fill 3002 277 -562 3008 277 -559 air)c",
    R"c(fill 2992 279 -568 3008 279 -563 air)c",
    R"c(fill 2992 279 -558 3008 279 -552 air)c",
    R"c(fill 2992 279 -562 2998 279 -559 air)c",
    R"c(fill 3002 279 -562 3008 279 -559 air)c",
    R"c(fill 2992 281 -568 3008 281 -563 air)c",
    R"c(fill 2992 281 -558 3008 281 -552 air)c",
    R"c(fill 2992 281 -562 2998 281 -559 air)c",
    R"c(fill 3002 281 -562 3008 281 -559 air)c",
    R"c(fill 2992 283 -568 3008 283 -563 air)c",
    R"c(fill 2992 283 -558 3008 283 -552 air)c",
    R"c(fill 2992 283 -562 2998 283 -559 air)c",
    R"c(fill 3002 283 -562 3008 283 -559 air)c",
    R"c(fill 2992 285 -568 3008 285 -563 air)c",
    R"c(fill 2992 285 -558 3008 285 -552 air)c",
    R"c(fill 2992 285 -562 2998 285 -559 air)c",
    R"c(fill 3002 285 -562 3008 285 -559 air)c",
    R"c(fill 2992 286 -568 3008 286 -563 air)c",
    R"c(fill 2992 286 -558 3008 286 -552 air)c",
    R"c(fill 2992 286 -562 2998 286 -559 air)c",
    R"c(fill 3002 286 -562 3008 286 -559 air)c",
    R"c(fill 2992 287 -568 3008 287 -563 air)c",
    R"c(fill 2992 287 -558 3008 287 -552 air)c",
    R"c(fill 2992 287 -562 2998 287 -559 air)c",
    R"c(fill 3002 287 -562 3008 287 -559 air)c",
    R"c(fill 2992 279 -568 3008 279 -563 stone_bricks)c",
    R"c(fill 2992 279 -558 3008 279 -552 stone_bricks)c",
    R"c(fill 2992 279 -562 2998 279 -559 stone_bricks)c",
    R"c(fill 3002 279 -562 3008 279 -559 stone_bricks)c",
};

inline constexpr std::string_view kHLevel3[] = {
    R"c(fill 2992 275 -568 3008 275 -563 air)c",
    R"c(fill 2992 275 -558 3008 275 -552 air)c",
    R"c(fill 2992 275 -562 2998 275 -559 air)c",
    R"c(fill 3002 275 -562 3008 275 -559 air)c",
    R"c(fill 2992 277 -568 3008 277 -563 air)c",
    R"c(fill 2992 277 -558 3008 277 -552 air)c",
    R"c(fill 2992 277 -562 2998 277 -559 air)c",
    R"c(fill 3002 277 -562 3008 277 -559 air)c",
    R"c(fill 2992 279 -568 3008 279 -563 air)c",
    R"c(fill 2992 279 -558 3008 279 -552 air)c",
    R"c(fill 2992 279 -562 2998 279 -559 air)c",
    R"c(fill 3002 279 -562 3008 279 -559 air)c",
    R"c(fill 2992 281 -568 3008 281 -563 air)c",
    R"c(fill 2992 281 -558 3008 281 -552 air)c",
    R"c(fill 2992 281 -562 2998 281 -559 air)c",
    R"c(fill 3002 281 -562 3008 281 -559 air)c",
    R"c(fill 2992 283 -568 3008 283 -563 air)c",
    R"c(fill 2992 283 -558 3008 283 -552 air)c",
    R"c(fill 2992 283 -562 2998 283 -559 air)c",
    R"c(fill 3002 283 -562 3008 283 -559 air)c",
    R"c(fill 2992 285 -568 3008 285 -563 air)c",
    R"c(fill 2992 285 -558 3008 285 -552 air)c",
    R"c(fill 2992 285 -562 2998 285 -559 air)c",
    R"c(fill 3002 285 -562 3008 285 -559 air)c",
    R"c(fill 2992 286 -568 3008 286 -563 air)c",
    R"c(fill 2992 286 -558 3008 286 -552 air)c",
    R"c(fill 2992 286 -562 2998 286 -559 air)c",
    R"c(fill 3002 286 -562 3008 286 -559 air)c",
    R"c(fill 2992 287 -568 3008 287 -563 air)c",
    R"c(fill 2992 287 -558 3008 287 -552 air)c",
    R"c(fill 2992 287 -562 2998 287 -559 air)c",
    R"c(fill 3002 287 -562 3008 287 -559 air)c",
    R"c(fill 2992 281 -568 3008 281 -563 stone_bricks)c",
    R"c(fill 2992 281 -558 3008 281 -552 stone_bricks)c",
    R"c(fill 2992 281 -562 2998 281 -559 stone_bricks)c",
    R"c(fill 3002 281 -562 3008 281 -559 stone_bricks)c",
};

inline constexpr std::string_view kHLevel4[] = {
    R"c(fill 2992 275 -568 3008 275 -563 air)c",
    R"c(fill 2992 275 -558 3008 275 -552 air)c",
    R"c(fill 2992 275 -562 2998 275 -559 air)c",
    R"c(fill 3002 275 -562 3008 275 -559 air)c",
    R"c(fill 2992 277 -568 3008 277 -563 air)c",
    R"c(fill 2992 277 -558 3008 277 -552 air)c",
    R"c(fill 2992 277 -562 2998 277 -559 air)c",
    R"c(fill 3002 277 -562 3008 277 -559 air)c",
    R"c(fill 2992 279 -568 3008 279 -563 air)c",
    R"c(fill 2992 279 -558 3008 279 -552 air)c",
    R"c(fill 2992 279 -562 2998 279 -559 air)c",
    R"c(fill 3002 279 -562 3008 279 -559 air)c",
    R"c(fill 2992 281 -568 3008 281 -563 air)c",
    R"c(fill 2992 281 -558 3008 281 -552 air)c",
    R"c(fill 2992 281 -562 2998 281 -559 air)c",
    R"c(fill 3002 281 -562 3008 281 -559 air)c",
    R"c(fill 2992 283 -568 3008 283 -563 air)c",
    R"c(fill 2992 283 -558 3008 283 -552 air)c",
    R"c(fill 2992 283 -562 2998 283 -559 air)c",
    R"c(fill 3002 283 -562 3008 283 -559 air)c",
    R"c(fill 2992 285 -568 3008 285 -563 air)c",
    R"c(fill 2992 285 -558 3008 285 -552 air)c",
    R"c(fill 2992 285 -562 2998 285 -559 air)c",
    R"c(fill 3002 285 -562 3008 285 -559 air)c",
    R"c(fill 2992 286 -568 3008 286 -563 air)c",
    R"c(fill 2992 286 -558 3008 286 -552 air)c",
    R"c(fill 2992 286 -562 2998 286 -559 air)c",
    R"c(fill 3002 286 -562 3008 286 -559 air)c",
    R"c(fill 2992 287 -568 3008 287 -563 air)c",
    R"c(fill 2992 287 -558 3008 287 -552 air)c",
    R"c(fill 2992 287 -562 2998 287 -559 air)c",
    R"c(fill 3002 287 -562 3008 287 -559 air)c",
    R"c(fill 2992 283 -568 3008 283 -563 stone_bricks)c",
    R"c(fill 2992 283 -558 3008 283 -552 stone_bricks)c",
    R"c(fill 2992 283 -562 2998 283 -559 stone_bricks)c",
    R"c(fill 3002 283 -562 3008 283 -559 stone_bricks)c",
};

inline constexpr std::string_view kHLevel5[] = {
    R"c(fill 2992 275 -568 3008 275 -563 air)c",
    R"c(fill 2992 275 -558 3008 275 -552 air)c",
    R"c(fill 2992 275 -562 2998 275 -559 air)c",
    R"c(fill 3002 275 -562 3008 275 -559 air)c",
    R"c(fill 2992 277 -568 3008 277 -563 air)c",
    R"c(fill 2992 277 -558 3008 277 -552 air)c",
    R"c(fill 2992 277 -562 2998 277 -559 air)c",
    R"c(fill 3002 277 -562 3008 277 -559 air)c",
    R"c(fill 2992 279 -568 3008 279 -563 air)c",
    R"c(fill 2992 279 -558 3008 279 -552 air)c",
    R"c(fill 2992 279 -562 2998 279 -559 air)c",
    R"c(fill 3002 279 -562 3008 279 -559 air)c",
    R"c(fill 2992 281 -568 3008 281 -563 air)c",
    R"c(fill 2992 281 -558 3008 281 -552 air)c",
    R"c(fill 2992 281 -562 2998 281 -559 air)c",
    R"c(fill 3002 281 -562 3008 281 -559 air)c",
    R"c(fill 2992 283 -568 3008 283 -563 air)c",
    R"c(fill 2992 283 -558 3008 283 -552 air)c",
    R"c(fill 2992 283 -562 2998 283 -559 air)c",
    R"c(fill 3002 283 -562 3008 283 -559 air)c",
    R"c(fill 2992 285 -568 3008 285 -563 air)c",
    R"c(fill 2992 285 -558 3008 285 -552 air)c",
    R"c(fill 2992 285 -562 2998 285 -559 air)c",
    R"c(fill 3002 285 -562 3008 285 -559 air)c",
    R"c(fill 2992 286 -568 3008 286 -563 air)c",
    R"c(fill 2992 286 -558 3008 286 -552 air)c",
    R"c(fill 2992 286 -562 2998 286 -559 air)c",
    R"c(fill 3002 286 -562 3008 286 -559 air)c",
    R"c(fill 2992 287 -568 3008 287 -563 air)c",
    R"c(fill 2992 287 -558 3008 287 -552 air)c",
    R"c(fill 2992 287 -562 2998 287 -559 air)c",
    R"c(fill 3002 287 -562 3008 287 -559 air)c",
    R"c(fill 2992 285 -568 3008 285 -563 stone_bricks)c",
    R"c(fill 2992 285 -558 3008 285 -552 stone_bricks)c",
    R"c(fill 2992 285 -562 2998 285 -559 stone_bricks)c",
    R"c(fill 3002 285 -562 3008 285 -559 stone_bricks)c",
};

inline constexpr std::string_view kHLevel6[] = {
    R"c(fill 2992 275 -568 3008 275 -563 air)c",
    R"c(fill 2992 275 -558 3008 275 -552 air)c",
    R"c(fill 2992 275 -562 2998 275 -559 air)c",
    R"c(fill 3002 275 -562 3008 275 -559 air)c",
    R"c(fill 2992 277 -568 3008 277 -563 air)c",
    R"c(fill 2992 277 -558 3008 277 -552 air)c",
    R"c(fill 2992 277 -562 2998 277 -559 air)c",
    R"c(fill 3002 277 -562 3008 277 -559 air)c",
    R"c(fill 2992 279 -568 3008 279 -563 air)c",
    R"c(fill 2992 279 -558 3008 279 -552 air)c",
    R"c(fill 2992 279 -562 2998 279 -559 air)c",
    R"c(fill 3002 279 -562 3008 279 -559 air)c",
    R"c(fill 2992 281 -568 3008 281 -563 air)c",
    R"c(fill 2992 281 -558 3008 281 -552 air)c",
    R"c(fill 2992 281 -562 2998 281 -559 air)c",
    R"c(fill 3002 281 -562 3008 281 -559 air)c",
    R"c(fill 2992 283 -568 3008 283 -563 air)c",
    R"c(fill 2992 283 -558 3008 283 -552 air)c",
    R"c(fill 2992 283 -562 2998 283 -559 air)c",
    R"c(fill 3002 283 -562 3008 283 -559 air)c",
    R"c(fill 2992 285 -568 3008 285 -563 air)c",
    R"c(fill 2992 285 -558 3008 285 -552 air)c",
    R"c(fill 2992 285 -562 2998 285 -559 air)c",
    R"c(fill 3002 285 -562 3008 285 -559 air)c",
    R"c(fill 2992 286 -568 3008 286 -563 air)c",
    R"c(fill 2992 286 -558 3008 286 -552 air)c",
    R"c(fill 2992 286 -562 2998 286 -559 air)c",
    R"c(fill 3002 286 -562 3008 286 -559 air)c",
    R"c(fill 2992 287 -568 3008 287 -563 air)c",
    R"c(fill 2992 287 -558 3008 287 -552 air)c",
    R"c(fill 2992 287 -562 2998 287 -559 air)c",
    R"c(fill 3002 287 -562 3008 287 -559 air)c",
    R"c(fill 2992 287 -568 3008 287 -563 stone_bricks)c",
    R"c(fill 2992 287 -558 3008 287 -552 stone_bricks)c",
    R"c(fill 2992 287 -562 2998 287 -559 stone_bricks)c",
    R"c(fill 3002 287 -562 3008 287 -559 stone_bricks)c",
};

inline constexpr std::span<std::string_view const> kHLevel[] = {kHLevel0, kHLevel1, kHLevel2, kHLevel3, kHLevel4, kHLevel5, kHLevel6};   // 和 kHFeet 同序
inline constexpr std::string_view kHBuild[] = {
    R"c(kill @e[type=villager_v2,x=2991,y=273,z=-569,dx=30,dy=18,dz=18])c",
    R"c(kill @e[type=iron_golem,x=2991,y=273,z=-569,dx=30,dy=18,dz=18])c",
    R"c(kill @e[type=cat,x=2991,y=273,z=-569,dx=30,dy=18,dz=18])c",
    R"c(kill @e[type=item,x=2991,y=273,z=-569,dx=30,dy=18,dz=18])c",
    R"c(fill 2991 273 -569 3021 291 -551 air)c",
    R"c(fill 3010 282 -567 3020 285 -565 glass)c",
    R"c(fill 3011 283 -566 3011 284 -566 air)c",
    R"c(fill 3013 283 -566 3013 284 -566 air)c",
    R"c(fill 3015 283 -566 3015 284 -566 air)c",
    R"c(fill 3017 283 -566 3017 284 -566 air)c",
    R"c(fill 3019 283 -566 3019 284 -566 air)c",
    R"c(fill 3010 282 -556 3020 285 -554 glass)c",
    R"c(fill 3011 283 -555 3011 284 -555 air)c",
    R"c(fill 3013 283 -555 3013 284 -555 air)c",
    R"c(fill 3015 283 -555 3015 284 -555 air)c",
    R"c(fill 3017 283 -555 3017 284 -555 air)c",
    R"c(fill 3019 283 -555 3019 284 -555 air)c",
    R"c(setblock 3000 282 -560 bed ["direction"=0,"head_piece_bit"=true])c",
};

inline constexpr std::string_view kHClear[] = {
    R"c(kill @e[type=villager_v2,x=2991,y=273,z=-569,dx=30,dy=18,dz=18])c",
    R"c(kill @e[type=iron_golem,x=2991,y=273,z=-569,dx=30,dy=18,dz=18])c",
    R"c(kill @e[type=cat,x=2991,y=273,z=-569,dx=30,dy=18,dz=18])c",
    R"c(kill @e[type=item,x=2991,y=273,z=-569,dx=30,dy=18,dz=18])c",
    R"c(fill 2991 273 -569 3021 291 -551 air)c",
};

inline constexpr std::string_view kHOff[] = {
    R"c(fill 2992 275 -568 3008 275 -563 air)c",
    R"c(fill 2992 275 -558 3008 275 -552 air)c",
    R"c(fill 2992 275 -562 2998 275 -559 air)c",
    R"c(fill 3002 275 -562 3008 275 -559 air)c",
    R"c(fill 2992 277 -568 3008 277 -563 air)c",
    R"c(fill 2992 277 -558 3008 277 -552 air)c",
    R"c(fill 2992 277 -562 2998 277 -559 air)c",
    R"c(fill 3002 277 -562 3008 277 -559 air)c",
    R"c(fill 2992 279 -568 3008 279 -563 air)c",
    R"c(fill 2992 279 -558 3008 279 -552 air)c",
    R"c(fill 2992 279 -562 2998 279 -559 air)c",
    R"c(fill 3002 279 -562 3008 279 -559 air)c",
    R"c(fill 2992 281 -568 3008 281 -563 air)c",
    R"c(fill 2992 281 -558 3008 281 -552 air)c",
    R"c(fill 2992 281 -562 2998 281 -559 air)c",
    R"c(fill 3002 281 -562 3008 281 -559 air)c",
    R"c(fill 2992 283 -568 3008 283 -563 air)c",
    R"c(fill 2992 283 -558 3008 283 -552 air)c",
    R"c(fill 2992 283 -562 2998 283 -559 air)c",
    R"c(fill 3002 283 -562 3008 283 -559 air)c",
    R"c(fill 2992 285 -568 3008 285 -563 air)c",
    R"c(fill 2992 285 -558 3008 285 -552 air)c",
    R"c(fill 2992 285 -562 2998 285 -559 air)c",
    R"c(fill 3002 285 -562 3008 285 -559 air)c",
    R"c(fill 2992 286 -568 3008 286 -563 air)c",
    R"c(fill 2992 286 -558 3008 286 -552 air)c",
    R"c(fill 2992 286 -562 2998 286 -559 air)c",
    R"c(fill 3002 286 -562 3008 286 -559 air)c",
    R"c(fill 2992 287 -568 3008 287 -563 air)c",
    R"c(fill 2992 287 -558 3008 287 -552 air)c",
    R"c(fill 2992 287 -562 2998 287 -559 air)c",
    R"c(fill 3002 287 -562 3008 287 -559 air)c",
};

inline constexpr std::string_view kHCatsOff[] = {
    R"c(kill @e[type=cat,x=2991,y=273,z=-569,dx=30,dy=18,dz=18])c",
};

inline constexpr int kHFloorY = 286;   // T13 地板那一层（比床高 4 格，和用户那座一样）
inline constexpr std::string_view kHFloorNames[] = {"上半砖", "下半砖", "荧石", "海晶灯", "玻璃", "石砖"};
inline constexpr int kHFloorRef = 5;   // 对照：石砖
struct Patch { int kind, x1, z1, x2, z2; };   // T13：第几种材料，铺在 x1..x2、z1..z2（含）
inline constexpr Patch kHPatches[] = {{0, 2992, -568, 2998, -564}, {1, 3002, -568, 3008, -564}, {2, 2992, -562, 2998, -558}, {3, 3002, -562, 3008, -558}, {4, 2992, -556, 2998, -552}, {5, 3002, -556, 3008, -552}};
inline constexpr std::string_view kHFloor[] = {
    R"c(fill 2992 275 -568 3008 275 -563 air)c",
    R"c(fill 2992 275 -558 3008 275 -552 air)c",
    R"c(fill 2992 275 -562 2998 275 -559 air)c",
    R"c(fill 3002 275 -562 3008 275 -559 air)c",
    R"c(fill 2992 277 -568 3008 277 -563 air)c",
    R"c(fill 2992 277 -558 3008 277 -552 air)c",
    R"c(fill 2992 277 -562 2998 277 -559 air)c",
    R"c(fill 3002 277 -562 3008 277 -559 air)c",
    R"c(fill 2992 279 -568 3008 279 -563 air)c",
    R"c(fill 2992 279 -558 3008 279 -552 air)c",
    R"c(fill 2992 279 -562 2998 279 -559 air)c",
    R"c(fill 3002 279 -562 3008 279 -559 air)c",
    R"c(fill 2992 281 -568 3008 281 -563 air)c",
    R"c(fill 2992 281 -558 3008 281 -552 air)c",
    R"c(fill 2992 281 -562 2998 281 -559 air)c",
    R"c(fill 3002 281 -562 3008 281 -559 air)c",
    R"c(fill 2992 283 -568 3008 283 -563 air)c",
    R"c(fill 2992 283 -558 3008 283 -552 air)c",
    R"c(fill 2992 283 -562 2998 283 -559 air)c",
    R"c(fill 3002 283 -562 3008 283 -559 air)c",
    R"c(fill 2992 285 -568 3008 285 -563 air)c",
    R"c(fill 2992 285 -558 3008 285 -552 air)c",
    R"c(fill 2992 285 -562 2998 285 -559 air)c",
    R"c(fill 3002 285 -562 3008 285 -559 air)c",
    R"c(fill 2992 286 -568 3008 286 -563 air)c",
    R"c(fill 2992 286 -558 3008 286 -552 air)c",
    R"c(fill 2992 286 -562 2998 286 -559 air)c",
    R"c(fill 3002 286 -562 3008 286 -559 air)c",
    R"c(fill 2992 287 -568 3008 287 -563 air)c",
    R"c(fill 2992 287 -558 3008 287 -552 air)c",
    R"c(fill 2992 287 -562 2998 287 -559 air)c",
    R"c(fill 3002 287 -562 3008 287 -559 air)c",
    R"c(fill 2992 286 -568 2998 286 -564 stone_brick_slab ["minecraft:vertical_half"="top"])c",
    R"c(fill 3002 286 -568 3008 286 -564 stone_brick_slab ["minecraft:vertical_half"="bottom"])c",
    R"c(fill 2992 286 -562 2998 286 -558 glowstone)c",
    R"c(fill 3002 286 -562 3008 286 -558 sea_lantern)c",
    R"c(fill 2992 286 -556 2998 286 -552 glass)c",
    R"c(fill 3002 286 -556 3008 286 -552 stone_bricks)c",
};


inline constexpr int kWX = 3000, kWZ = -960, kWBedY = 282, kWPodY = 283, kWPlatY = 285;   // T14 中心床床头、平台方块那层
inline constexpr Zone kZone_t14 = {2960, 250, -1010, 100, 90, 110};   // T14（只有 mod 有，12-09）
inline constexpr Go kGo_t14 = {{3000.5, 306, -1000.5}, {3000.5, 282, -959.5}};
inline constexpr Go kGo_t14_top = {{3000.5, 322, -959.5}, {3000.5, 282, -959.4}};
inline constexpr Pod kWPods[] = {{3011, -966, -967}};   // 第一个村民的格子
inline constexpr Cell kWBeds[] = {{3000, -960}, {2996, -974}, {2998, -974}, {3000, -974}, {3002, -974}, {3004, -974}, {3018, -956}, {3020, -956}, {3022, -956}, {3024, -956}, {3026, -956}, {2996, -931}, {2998, -931}, {3000, -931}, {3002, -931}, {3004, -931}, {2976, -956}, {2978, -956}, {2980, -956}, {2982, -956}};   // 床头；第一张是中心床，其余在四个区
inline constexpr Rect kWHole = {2999, -962, 3001, -959};   // 平台空出来的中心床那一圈
struct Field { std::string_view name; int cx, cz, x1, z1, x2, z2, men; };   // 农田区：中心、连墙的范围（含）、几个农民
inline constexpr Field kWFields[] = {{"北区", 3000, -978, 2995, -983, 3005, -973, 2}, {"东区", 3022, -960, 3017, -965, 3027, -955, 3}, {"南区", 3000, -935, 2995, -940, 3005, -930, 2}, {"西区", 2980, -960, 2975, -965, 2985, -955, 2}};
inline constexpr Field kWFar = {"东区（挪远）", 3044, -960, 3039, -965, 3049, -955, 3};   // B 段东区挪到这里
inline constexpr int kWEast = 1;   // B 段挪走的是 kWFields 里这一块
inline constexpr Pos kWMen[] = {{2997, 282, -976}, {2999, 282, -976}, {3019, 282, -958}, {3021, 282, -958}, {3023, 282, -958}, {2997, 282, -933}, {2999, 282, -933}, {2977, 282, -958}, {2979, 282, -958}};   // 农民放在哪（脚），和 kWFields 同序
inline constexpr Pos kWFarSpot = {3041, 282, -958};   // 东区农民传到这里
inline constexpr std::string_view kWBuild[] = {
    R"c(kill @e[type=villager_v2,x=2974,y=278,z=-984,dx=76,dy=12,dz=55])c",
    R"c(kill @e[type=iron_golem,x=2974,y=278,z=-984,dx=76,dy=12,dz=55])c",
    R"c(kill @e[type=cat,x=2974,y=278,z=-984,dx=76,dy=12,dz=55])c",
    R"c(kill @e[type=item,x=2974,y=278,z=-984,dx=76,dy=12,dz=55])c",
    R"c(fill 2974 278 -984 2981 290 -929 air)c",
    R"c(fill 2982 278 -984 2989 290 -929 air)c",
    R"c(fill 2990 278 -984 2997 290 -929 air)c",
    R"c(fill 2998 278 -984 3005 290 -929 air)c",
    R"c(fill 3006 278 -984 3013 290 -929 air)c",
    R"c(fill 3014 278 -984 3021 290 -929 air)c",
    R"c(fill 3022 278 -984 3029 290 -929 air)c",
    R"c(fill 3030 278 -984 3037 290 -929 air)c",
    R"c(fill 3038 278 -984 3045 290 -929 air)c",
    R"c(fill 3046 278 -984 3050 290 -929 air)c",
    R"c(fill 3010 282 -967 3012 285 -965 glass)c",
    R"c(fill 3011 283 -966 3011 284 -966 air)c",
    R"c(setblock 3000 282 -960 bed ["direction"=0,"head_piece_bit"=true])c",
    R"c(fill 2992 285 -968 3008 285 -963 stone_bricks)c",
    R"c(fill 2992 285 -958 3008 285 -952 stone_bricks)c",
    R"c(fill 2992 285 -962 2998 285 -959 stone_bricks)c",
    R"c(fill 3002 285 -962 3008 285 -959 stone_bricks)c",
    R"c(fill 2995 281 -983 3005 281 -973 grass_block)c",
    R"c(fill 2995 282 -983 3005 284 -973 glass)c",
    R"c(fill 2996 282 -982 3004 284 -974 air)c",
    R"c(fill 2996 281 -982 3004 281 -982 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -982 3004 282 -982 wheat ["growth"=7])c",
    R"c(fill 2996 281 -981 3004 281 -981 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -981 3004 282 -981 wheat ["growth"=7])c",
    R"c(fill 2996 281 -980 3004 281 -980 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -980 3004 282 -980 carrots ["growth"=7])c",
    R"c(fill 2996 281 -979 3004 281 -979 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -979 3004 282 -979 carrots ["growth"=7])c",
    R"c(fill 2996 281 -978 3004 281 -978 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -978 3004 282 -978 potatoes ["growth"=7])c",
    R"c(fill 2996 281 -977 3004 281 -977 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -977 3004 282 -977 potatoes ["growth"=7])c",
    R"c(setblock 3004 282 -982 air)c",
    R"c(setblock 3004 281 -982 grass_block)c",
    R"c(setblock 2996 282 -982 air)c",
    R"c(setblock 2996 281 -982 grass_block)c",
    R"c(setblock 3000 282 -978 air)c",
    R"c(setblock 3000 281 -978 water)c",
    R"c(setblock 2996 281 -976 glowstone)c",
    R"c(setblock 3000 281 -976 glowstone)c",
    R"c(setblock 3004 281 -976 glowstone)c",
    R"c(fill 3017 281 -965 3027 281 -955 grass_block)c",
    R"c(fill 3017 282 -965 3027 284 -955 glass)c",
    R"c(fill 3018 282 -964 3026 284 -956 air)c",
    R"c(fill 3018 281 -964 3026 281 -964 farmland ["moisturized_amount"=7])c",
    R"c(fill 3018 282 -964 3026 282 -964 wheat ["growth"=7])c",
    R"c(fill 3018 281 -963 3026 281 -963 farmland ["moisturized_amount"=7])c",
    R"c(fill 3018 282 -963 3026 282 -963 wheat ["growth"=7])c",
    R"c(fill 3018 281 -962 3026 281 -962 farmland ["moisturized_amount"=7])c",
    R"c(fill 3018 282 -962 3026 282 -962 carrots ["growth"=7])c",
    R"c(fill 3018 281 -961 3026 281 -961 farmland ["moisturized_amount"=7])c",
    R"c(fill 3018 282 -961 3026 282 -961 carrots ["growth"=7])c",
    R"c(fill 3018 281 -960 3026 281 -960 farmland ["moisturized_amount"=7])c",
    R"c(fill 3018 282 -960 3026 282 -960 potatoes ["growth"=7])c",
    R"c(fill 3018 281 -959 3026 281 -959 farmland ["moisturized_amount"=7])c",
    R"c(fill 3018 282 -959 3026 282 -959 potatoes ["growth"=7])c",
    R"c(setblock 3026 282 -964 air)c",
    R"c(setblock 3026 281 -964 grass_block)c",
    R"c(setblock 3018 282 -964 air)c",
    R"c(setblock 3018 281 -964 grass_block)c",
    R"c(setblock 3022 282 -964 air)c",
    R"c(setblock 3022 281 -964 grass_block)c",
    R"c(setblock 3022 282 -960 air)c",
    R"c(setblock 3022 281 -960 water)c",
    R"c(setblock 3018 281 -958 glowstone)c",
    R"c(setblock 3022 281 -958 glowstone)c",
    R"c(setblock 3026 281 -958 glowstone)c",
    R"c(fill 2995 281 -940 3005 281 -930 grass_block)c",
    R"c(fill 2995 282 -940 3005 284 -930 glass)c",
    R"c(fill 2996 282 -939 3004 284 -931 air)c",
    R"c(fill 2996 281 -939 3004 281 -939 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -939 3004 282 -939 wheat ["growth"=7])c",
    R"c(fill 2996 281 -938 3004 281 -938 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -938 3004 282 -938 wheat ["growth"=7])c",
    R"c(fill 2996 281 -937 3004 281 -937 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -937 3004 282 -937 carrots ["growth"=7])c",
    R"c(fill 2996 281 -936 3004 281 -936 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -936 3004 282 -936 carrots ["growth"=7])c",
    R"c(fill 2996 281 -935 3004 281 -935 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -935 3004 282 -935 potatoes ["growth"=7])c",
    R"c(fill 2996 281 -934 3004 281 -934 farmland ["moisturized_amount"=7])c",
    R"c(fill 2996 282 -934 3004 282 -934 potatoes ["growth"=7])c",
    R"c(setblock 3004 282 -939 air)c",
    R"c(setblock 3004 281 -939 grass_block)c",
    R"c(setblock 2996 282 -939 air)c",
    R"c(setblock 2996 281 -939 grass_block)c",
    R"c(setblock 3000 282 -935 air)c",
    R"c(setblock 3000 281 -935 water)c",
    R"c(setblock 2996 281 -933 glowstone)c",
    R"c(setblock 3000 281 -933 glowstone)c",
    R"c(setblock 3004 281 -933 glowstone)c",
    R"c(fill 2975 281 -965 2985 281 -955 grass_block)c",
    R"c(fill 2975 282 -965 2985 284 -955 glass)c",
    R"c(fill 2976 282 -964 2984 284 -956 air)c",
    R"c(fill 2976 281 -964 2984 281 -964 farmland ["moisturized_amount"=7])c",
    R"c(fill 2976 282 -964 2984 282 -964 wheat ["growth"=7])c",
    R"c(fill 2976 281 -963 2984 281 -963 farmland ["moisturized_amount"=7])c",
    R"c(fill 2976 282 -963 2984 282 -963 wheat ["growth"=7])c",
    R"c(fill 2976 281 -962 2984 281 -962 farmland ["moisturized_amount"=7])c",
    R"c(fill 2976 282 -962 2984 282 -962 carrots ["growth"=7])c",
    R"c(fill 2976 281 -961 2984 281 -961 farmland ["moisturized_amount"=7])c",
    R"c(fill 2976 282 -961 2984 282 -961 carrots ["growth"=7])c",
    R"c(fill 2976 281 -960 2984 281 -960 farmland ["moisturized_amount"=7])c",
    R"c(fill 2976 282 -960 2984 282 -960 potatoes ["growth"=7])c",
    R"c(fill 2976 281 -959 2984 281 -959 farmland ["moisturized_amount"=7])c",
    R"c(fill 2976 282 -959 2984 282 -959 potatoes ["growth"=7])c",
    R"c(setblock 2984 282 -964 air)c",
    R"c(setblock 2984 281 -964 grass_block)c",
    R"c(setblock 2976 282 -964 air)c",
    R"c(setblock 2976 281 -964 grass_block)c",
    R"c(setblock 2980 282 -960 air)c",
    R"c(setblock 2980 281 -960 water)c",
    R"c(setblock 2976 281 -958 glowstone)c",
    R"c(setblock 2980 281 -958 glowstone)c",
    R"c(setblock 2984 281 -958 glowstone)c",
};

inline constexpr std::string_view kWClear[] = {
    R"c(kill @e[type=villager_v2,x=2974,y=278,z=-984,dx=76,dy=12,dz=55])c",
    R"c(kill @e[type=iron_golem,x=2974,y=278,z=-984,dx=76,dy=12,dz=55])c",
    R"c(kill @e[type=cat,x=2974,y=278,z=-984,dx=76,dy=12,dz=55])c",
    R"c(kill @e[type=item,x=2974,y=278,z=-984,dx=76,dy=12,dz=55])c",
    R"c(fill 2974 278 -984 2981 290 -929 air)c",
    R"c(fill 2982 278 -984 2989 290 -929 air)c",
    R"c(fill 2990 278 -984 2997 290 -929 air)c",
    R"c(fill 2998 278 -984 3005 290 -929 air)c",
    R"c(fill 3006 278 -984 3013 290 -929 air)c",
    R"c(fill 3014 278 -984 3021 290 -929 air)c",
    R"c(fill 3022 278 -984 3029 290 -929 air)c",
    R"c(fill 3030 278 -984 3037 290 -929 air)c",
    R"c(fill 3038 278 -984 3045 290 -929 air)c",
    R"c(fill 3046 278 -984 3050 290 -929 air)c",
};

inline constexpr std::string_view kWPoisOn[] = {
    R"c(setblock 2996 282 -982 composter)c",
    R"c(setblock 3004 282 -982 composter)c",
    R"c(setblock 3018 282 -964 composter)c",
    R"c(setblock 3026 282 -964 composter)c",
    R"c(setblock 3022 282 -964 composter)c",
    R"c(setblock 2996 282 -939 composter)c",
    R"c(setblock 3004 282 -939 composter)c",
    R"c(setblock 2976 282 -964 composter)c",
    R"c(setblock 2984 282 -964 composter)c",
};

inline constexpr std::string_view kWFarBuild[] = {
    R"c(fill 3039 281 -965 3049 281 -955 grass_block)c",
    R"c(fill 3039 282 -965 3049 284 -955 glass)c",
    R"c(fill 3040 282 -964 3048 284 -956 air)c",
    R"c(fill 3040 281 -964 3048 281 -964 farmland ["moisturized_amount"=7])c",
    R"c(fill 3040 282 -964 3048 282 -964 wheat ["growth"=7])c",
    R"c(fill 3040 281 -963 3048 281 -963 farmland ["moisturized_amount"=7])c",
    R"c(fill 3040 282 -963 3048 282 -963 wheat ["growth"=7])c",
    R"c(fill 3040 281 -962 3048 281 -962 farmland ["moisturized_amount"=7])c",
    R"c(fill 3040 282 -962 3048 282 -962 carrots ["growth"=7])c",
    R"c(fill 3040 281 -961 3048 281 -961 farmland ["moisturized_amount"=7])c",
    R"c(fill 3040 282 -961 3048 282 -961 carrots ["growth"=7])c",
    R"c(fill 3040 281 -960 3048 281 -960 farmland ["moisturized_amount"=7])c",
    R"c(fill 3040 282 -960 3048 282 -960 potatoes ["growth"=7])c",
    R"c(fill 3040 281 -959 3048 281 -959 farmland ["moisturized_amount"=7])c",
    R"c(fill 3040 282 -959 3048 282 -959 potatoes ["growth"=7])c",
    R"c(setblock 3048 282 -964 air)c",
    R"c(setblock 3048 281 -964 grass_block)c",
    R"c(setblock 3040 282 -964 air)c",
    R"c(setblock 3040 281 -964 grass_block)c",
    R"c(setblock 3044 282 -964 air)c",
    R"c(setblock 3044 281 -964 grass_block)c",
    R"c(setblock 3044 282 -960 air)c",
    R"c(setblock 3044 281 -960 water)c",
    R"c(setblock 3040 281 -958 glowstone)c",
    R"c(setblock 3044 281 -958 glowstone)c",
    R"c(setblock 3048 281 -958 glowstone)c",
    R"c(setblock 3040 282 -956 bed ["direction"=0,"head_piece_bit"=true])c",
    R"c(setblock 3042 282 -956 bed ["direction"=0,"head_piece_bit"=true])c",
    R"c(setblock 3044 282 -956 bed ["direction"=0,"head_piece_bit"=true])c",
    R"c(setblock 3046 282 -956 bed ["direction"=0,"head_piece_bit"=true])c",
    R"c(setblock 3048 282 -956 bed ["direction"=0,"head_piece_bit"=true])c",
    R"c(setblock 3048 282 -964 composter)c",
    R"c(setblock 3040 282 -964 composter)c",
    R"c(setblock 3044 282 -964 composter)c",
};

inline constexpr std::string_view kWEastClear[] = {
    R"c(kill @e[type=item,x=3017,y=281,z=-965,dx=10,dy=4,dz=10])c",
    R"c(fill 3017 281 -965 3027 285 -955 air)c",
};

inline constexpr std::string_view kWCatsOff[] = {
    R"c(kill @e[type=cat,x=2991,y=283,z=-969,dx=18,dy=6,dz=18])c",
};

} // namespace vv::ifd::data
