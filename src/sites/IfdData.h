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

inline constexpr Pod kPods[] = {{3000, -168, -169}, {3000, -152, -151}, {2998, -168, -169}, {2998, -152, -151}, {3002, -168, -169}, {3002, -152, -151}, {2996, -168, -169}, {2996, -152, -151}, {3004, -168, -169}, {3004, -152, -151}, {2994, -168, -169}, {2994, -152, -151}, {3006, -168, -169}, {3006, -152, -151}, {2992, -168, -169}, {2992, -152, -151}, {3008, -168, -169}, {3008, -152, -151}, {2990, -168, -169}, {2990, -152, -151}, {3010, -168, -169}, {3010, -152, -151}, {2988, -168, -169}, {2988, -152, -151}, {3012, -168, -169}, {3012, -152, -151}, {2986, -168, -169}, {2986, -152, -151}, {3014, -168, -169}, {3014, -152, -151}};
inline constexpr Cell kBeds[] = {{3000, -160}, {2997, -164}, {2998, -164}, {2999, -164}, {3000, -164}, {3001, -164}, {3002, -164}, {2997, -162}, {2998, -162}, {2999, -162}, {3000, -162}, {3001, -162}, {3002, -162}, {2997, -160}, {2998, -160}, {2999, -160}, {3001, -160}, {3002, -160}, {2997, -158}, {2998, -158}, {2999, -158}, {3000, -158}, {3001, -158}, {3002, -158}, {2997, -156}, {2998, -156}, {2999, -156}, {3000, -156}, {3001, -156}, {3002, -156}};   // 床头；第一张是中心床
inline constexpr std::string_view kBedBlock = R"c(bed ["direction"=0,"head_piece_bit"=true])c";
inline constexpr int kSizes[] = {19, 17, 15, 13, 11, 9, 7, 5};
inline constexpr int kRadius[] = {9, 8, 7, 6, 5, 4, 3, 2};

inline constexpr Zone kZone_r1 = {2960, 250, -40, 80, 90, 80};
inline constexpr Zone kZone_r2 = {2960, 250, 40, 80, 90, 80};
inline constexpr Zone kZone_r3 = {2960, 250, 120, 80, 90, 80};
inline constexpr Zone kZone_t = {2960, 250, -200, 80, 90, 80};
inline constexpr Go kGo_r1 = {{3012.5, 284, -33.5}, {3012.5, 284.5, 0.5}};
inline constexpr Go kGo_r2 = {{3000.5, 318, 80.5}, {3000.5, 286, 80.6}};
inline constexpr Go kGo_r3 = {{3000.5, 318, 160.5}, {3000.5, 286, 160.6}};
inline constexpr Go kGo_t = {{3000.5, 300, -184.5}, {3000.5, 286, -160.5}};
inline constexpr Go kGo_t_top = {{3000.5, 306, -159.5}, {3000.5, 286, -159.4}};
inline constexpr int kR1Z = 0;
inline constexpr Pit kR1Pits[] = {{'A', 2988, 282}, {'B', 3000, 282}, {'C', 3012, 281}, {'D', 3024, 282}, {'E', 3036, 282}};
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
    R"c(fill 2991 287 -167 2991 287 -153 water)c",
    R"c(fill 3009 287 -167 3009 287 -153 water)c",
    R"c(fill 2993 287 -169 3007 287 -169 water)c",
    R"c(fill 2993 287 -151 3007 287 -151 water)c",
    R"c(setblock 2991 288 -169 water)c",
    R"c(setblock 2991 288 -151 water)c",
    R"c(setblock 3009 288 -169 water)c",
    R"c(setblock 3009 288 -151 water)c",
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
    R"c(fill 2991 287 -167 2991 287 -153 water)c",
    R"c(fill 3009 287 -167 3009 287 -153 water)c",
    R"c(fill 2993 287 -169 3007 287 -169 water)c",
    R"c(fill 2993 287 -151 3007 287 -151 water)c",
    R"c(setblock 2991 288 -169 water)c",
    R"c(setblock 2991 288 -151 water)c",
    R"c(setblock 3009 288 -169 water)c",
    R"c(setblock 3009 288 -151 water)c",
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

inline constexpr std::string_view kCenterOff[] = {
    R"c(setblock 3000 282 -160 air)c",
    R"c(setblock 3000 282 -161 air)c",
};

inline constexpr std::string_view kR1Build[] = {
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
    R"c(fill 2996 281 -4 3004 289 4 air)c",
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
    R"c(fill 2998 282 -2 3002 282 2 stone_bricks)c",
    R"c(fill 2999 284 -1 3001 284 1 stone_bricks)c",
    R"c(setblock 3000 283 0 hopper ["facing_direction"=0])c",
    R"c(setblock 2999 283 0 hopper ["facing_direction"=5])c",
    R"c(setblock 3001 283 0 hopper ["facing_direction"=4])c",
    R"c(setblock 3000 283 -1 hopper ["facing_direction"=3])c",
    R"c(setblock 3000 283 1 hopper ["facing_direction"=2])c",
    R"c(setblock 2999 283 -1 hopper ["facing_direction"=5])c",
    R"c(setblock 2999 283 1 hopper ["facing_direction"=5])c",
    R"c(setblock 3001 283 -1 hopper ["facing_direction"=4])c",
    R"c(setblock 3001 283 1 hopper ["facing_direction"=4])c",
    R"c(setblock 3000 282 0 chest ["minecraft:cardinal_direction"="north"])c",
    R"c(setblock 3000 285 0 lava)c",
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
    R"c(fill 3032 281 -4 3040 289 4 air)c",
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
    R"c(fill 3034 282 -2 3038 282 2 stone_bricks)c",
    R"c(fill 3035 284 -1 3037 284 1 magma)c",
    R"c(setblock 3036 283 0 hopper ["facing_direction"=0])c",
    R"c(setblock 3035 283 0 hopper ["facing_direction"=5])c",
    R"c(setblock 3037 283 0 hopper ["facing_direction"=4])c",
    R"c(setblock 3036 283 -1 hopper ["facing_direction"=3])c",
    R"c(setblock 3036 283 1 hopper ["facing_direction"=2])c",
    R"c(setblock 3035 283 -1 hopper ["facing_direction"=5])c",
    R"c(setblock 3035 283 1 hopper ["facing_direction"=5])c",
    R"c(setblock 3037 283 -1 hopper ["facing_direction"=4])c",
    R"c(setblock 3037 283 1 hopper ["facing_direction"=4])c",
    R"c(setblock 3036 282 0 chest ["minecraft:cardinal_direction"="north"])c",
};

inline constexpr std::string_view kR1Clear[] = {
    R"c(fill 2983 280 -5 3041 289 5 air)c",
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
    R"c(fill 3003 287 73 3003 287 87 water)c",
    R"c(fill 3021 287 73 3021 287 87 water)c",
    R"c(fill 3005 287 71 3019 287 71 water)c",
    R"c(fill 3005 287 89 3019 287 89 water)c",
    R"c(setblock 3003 288 71 water)c",
    R"c(setblock 3003 288 89 water)c",
    R"c(setblock 3021 288 71 water)c",
    R"c(setblock 3021 288 89 water)c",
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
    R"c(fill 2976 287 153 2976 287 167 water)c",
    R"c(fill 2994 287 153 2994 287 167 water)c",
    R"c(fill 2978 287 151 2992 287 151 water)c",
    R"c(fill 2978 287 169 2992 287 169 water)c",
    R"c(setblock 2976 288 151 water)c",
    R"c(setblock 2976 288 169 water)c",
    R"c(setblock 2994 288 151 water)c",
    R"c(setblock 2994 288 169 water)c",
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
    R"c(fill 3006 287 152 3006 287 167 water)c",
    R"c(fill 3025 287 152 3025 287 167 water)c",
    R"c(fill 3008 287 150 3023 287 150 water)c",
    R"c(fill 3008 287 169 3023 287 169 water)c",
    R"c(setblock 3006 288 150 water)c",
    R"c(setblock 3006 288 169 water)c",
    R"c(setblock 3025 288 150 water)c",
    R"c(setblock 3025 288 169 water)c",
};

inline constexpr std::string_view kR3Clear[] = {
    R"c(fill 2974 282 149 2996 290 171 air)c",
    R"c(fill 3004 282 148 3027 290 171 air)c",
};

} // namespace vv::ifd::data
