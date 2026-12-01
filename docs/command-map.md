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
| `/function vv/golems` | `/vv golems` | 一样（铁傀儡出生事件，最近 32 只） |
| `/function vv/bar` | `/vv bar` | 更准：床数、认领数、过去一天上过班的人数都是读到的；「中心:读到」 |
| `/function vv/all` | `/vv all` | 一样 |
| `/function vv/off` | `/vv off` | 一样 |
| `/function vv/sim4`～`sim12` | `/vv sim 4`～`/vv sim 12` | 一样 |
| `/function vv/info` | `/vv info` | 更准：多了认领数、上班记录、铁傀儡数、中心那格是床头还是床脚 |
| — | `/vv probe` | 新的：一次打出读到的村庄、认领、村民、一个村民的交易表，写 `probe.jsonl` |

1.1.0 里「猜的 / 有人睡 / 对得上 / 手动」那套推中心的办法没有搬：中心和认领都能从游戏里读到。读不到村庄时显示「附近没有村庄」，不猜。

## 刷铁塔设计包（1.3.2 → mod）

（第 3 步搬）
