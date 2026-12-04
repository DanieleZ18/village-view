# 指令对照：行为包 → mod

左边是行为包里的写法，右边是 mod 的。「一样」指行为一样；「更准」指同一样东西改成从游戏里读；「变了」写明怎么变。

## 村庄显示（行为包 village-view 1.1.0 → mod）

| 行为包 | mod | 对照 |
|---|---|---|
| `/function vv/start` | `/vv start` | 变了：不再以站的位置为中心扫床；打开以后一直显示离玩家最近的村庄（玩家在村庄盒子外扩 64 格以内） |
| `/function vv/stop` | `/vv stop` | 一样 |
| `/function vv/rescan` | `/vv rescan` | 变了：没有扫描了，只是马上重算能刷的格子、重画 |
| `/function vv/center` | `/vv center` | 变了：中心从游戏里读，不用指定，只回一句说明 |
| `/function vv/auto` | `/vv auto` | 同上 |
| `/function vv/clear` | `/vv clear` | 一样（清铁傀儡落点） |
| `/function vv/box` | `/vv box` | 更准：绿框是游戏里的村庄盒子，白线在盒子中心取整那格 |
| `/function vv/spawn` | `/vv spawn` | 更准：刷铁范围按读到的盒子中心算，17×13×17 |
| `/function vv/active` | `/vv active` | 更准：激活范围按读到的盒子算（盒子外扩 模拟距离×8） |
| `/function vv/grid` | `/vv grid` | 一样（规则照 1.1.0 搬，每 5 秒重算） |
| `/function vv/golems` | `/vv golems` | 一样（新刷出的铁傀儡，最近 32 只；mod 每刻看一遍新出现的） |
| `/function vv/bar` | `/vv bar` | 更准：床数、认领数、过去一天上过班的人数都是读到的；「中心:读到」 |
| `/function vv/all` | `/vv all` | 一样 |
| `/function vv/off` | `/vv off` | 一样 |
| `/function vv/sim4`～`sim12` | `/vv sim 4`～`/vv sim 12` | 一样 |
| `/function vv/info` | `/vv info` | 更准：多了认领数、上班记录、铁傀儡数、中心那格是床头还是床脚 |
| — | `/vv speed <1~100>` | 新的（12-04）：游戏速度，游戏自带的模拟时间倍率；状态栏末尾显示「×N」，进世界回到 1 倍 |
| — | `/vv skip <分钟> <倍数>` | 新的（12-04）：快进这么多分钟游戏时间，到了自己回到 1 倍 |
| — | `/vv probe` | 新的：一次打出读到的村庄、认领、村民、一个村民的交易表，写 `probe.jsonl` |

1.1.0 里「猜的 / 有人睡 / 对得上 / 手动」那套推中心的办法没有搬：中心和认领都能从游戏里读到。读不到村庄时显示「附近没有村庄」，不猜。

## 刷铁塔设计包（1.3.2 → mod）

全部是 `/function ifd/<名字>` → `/ifd <名字>`，名字不变；聊天栏的话前面还是「[刷铁塔]」，侧边栏计分板还叫「刷铁塔」。行为包不用再开：两个一起开，铁傀儡会被记两遍。

| 行为包 | mod | 对照 |
|---|---|---|
| `help`、`sun`、`weather_on` | 同名 | 一样 |
| `count_start`、`count_show`、`count_stop`、`count_rescan` | 同名 | 一样（箱子一次扫完，行为包是一层一层分几刻扫） |
| `go_r1`～`go_r3`、`go_t`、`go_t_top`、`back` | 同名 | 一样；`back` 回去的位置存在 mod 数据目录 `ifd.json`（行为包存在世界里） |
| `r1_*`、`r2_*`、`r3_*` | 同名 | 一样；R1 掉落物的高度：行为包用实体出生事件，mod 每刻看一次 R1 旁边新出现的掉落物。12-04 起 mod 的 R1 多一个灵魂营火坑（x=3048），`go_r1` 看台挪到 x=3018.5 |
| `t_build`、`t_clear` | 同名 | 变了：自动跑着的时候输，会先停掉自动跑 |
| `t_v30`、`t_v20`、`t_v10` | 同名 | 一样；新加：放第一个村民 10 秒后读一次中心床认没认上、读到的村庄中心在哪，聊天栏说一句 |
| `t_work`、`t_start`、`t_stop`、`t_show`、`t_real`、`t_instant`、`t_forget` | 同名 | 一样 |
| `t_wet`、`t_p19`～`t_p5`、`t_lava`、`t_fire` | 同名 | 变了：自动跑着的时候不让输（行为包能输，那一段标「数不准」） |
| `t_auto_a`、`t_auto_b`、`t_auto_c`、`t_auto_stop` | 同名 | 一样（段落、每段 25 只或 20 分钟、走开暂停都照搬） |
| `t_maps` | 同名 | 一样 |
| — | `t_blocks` | 新的（12-04）：T9，平台铺成 19×19 不带水，摆六种方块（荧石、下半砖、活板门、火把、按钮、地毯）加玻璃和空白两个对照，各 3 处；`t_instant` 后 `t_start` 计时，`t_show` 按方块报自己那格、周围 8 格各刷了几只和平均该有几只，记进 `tests.jsonl`（`kind: t9`）；`t_wet` 或 `t_p19` 拿掉方块 |
| — | `go_t8`、`t8_build`、`t8_start`、`t8_stop`、`t8_clear` | 新的（12-03）：铁傀儡要送多远才不占名额。跑道在测试村东墙外；`t8_start` 抓测试村刷出的下一只，用原版 `tp` 每 40 秒往外挪 8 格，读游戏里村庄的铁傀儡名单，离开名单就报在村庄盒子外几格 |
| — | `go_r4`、`r4_build`、`r4_clear` | 新的（12-03）：村民安不安全的测试台，一块地板上三个关着测试村民的玻璃格：僵尸隔一格玻璃打不打得到（一格封死、一格朝南开着当对照）、照用户那座高度的平台底下挨不挨雷劈、打到村民铁傀儡追不追。僵尸、闪电、铁傀儡由人用原版 `summon` 召唤；再输一次 `r4_build` 换新村民 |
| — | `go_r7`、`r7_build`、`r7_fire`、`r7_wet`、`r7_dry`、`r7_drop`、`r7_check`、`r7_kick`、`r7_clear` | 新的（12-04）：三叉戟杀怪机。`r7_build` 搭井、漏斗、活塞、侦测器、朝下的发射器，搭完读 3 秒活塞头动没动，不动就换活塞、侦测器的朝向再试（四种）；`r7_fire` 发射器里没三叉戟就放一把普通的再射（有就射原来那把，附魔的要人手放）；`r7_wet`、`r7_dry` 井底放水、放掉水；`r7_drop` 丢一只铁傀儡，从丢到死计时、数铁，记进 `tests.jsonl`；`r7_check` 看三叉戟在哪、活塞动没动；`r7_kick` 重放侦测器 |

测试村的结果存在 mod 数据目录 `data/<世界名>/results.json`（行为包存在世界的动态属性 `ifd:tres` 里，搬过来不带旧结果），每段结束另记一行 `tests.jsonl`。

铁傀儡出生、死亡：行为包用脚本的 `entitySpawn`（跳过 `Loaded`）、`entityDie`。mod 的死亡用 LeviLamina 的 `MobDieEvent`；出生每刻看一遍玩家周围新出现的铁傀儡和猫（LeviLamina 的 `SpawnedMobEvent` 在 26.60 里不管村庄刷的和 `/summon`，12-03 游戏内实测），只在已经看了 5 秒以上的区块里新出现的才算，相当于行为包跳过 `Loaded`；位置是第一次看到的地方（最多晚一刻）。`summon` 出来的按召唤的位置当场认。死因的名字照脚本的写法（`lava`、`fire`、`fireTick` 等）。
