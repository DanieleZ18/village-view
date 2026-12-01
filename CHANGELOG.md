# Changelog

格式参照 [Keep a Changelog](https://keepachangelog.com/zh-CN/1.1.0/)，版本号参照 [语义化版本](https://semver.org/lang/zh-CN/)。

## [未发布]

### 新增

- 空的客户端 mod：能被 LeviLamina 加载，加载时在日志里打一行 `village-view loaded`。
- `/vv probe`：打出离玩家最近的村庄的边界和中心、床和工作站点归哪个村民、村民上次上班是多少刻以前、一个村民的交易表、中心那格是床头还是床脚。
- 记录（按世界分文件，JSON Lines）：`claims.jsonl` 每个服务端刻比一次认领表，记认领、换、释放；世界加载后先等 40 刻再开始比，避免把村庄晚加载当成变化。`golems.jsonl` 记铁傀儡出生的位置、所在村庄、离中心几格、站在方块正中还是角上、名额。
- 村庄显示（从游戏里读）：`/vv start|stop|rescan|clear|box|spawn|active|grid|golems|bar|all|off|info|sim <4~12>`。村庄盒子（绿）、中心白线、刷铁范围 17×13×17（橙）、激活范围（蓝）、能刷的格子（星点，规则照行为包 village-view 1.1.0）、铁傀儡落点（红）、底部状态栏。认领一变当刻重画。显示开关和模拟距离存在 mod 数据目录的 `view.json`。
- 只读、只显示、只记录：不挂改返回值的钩子，不改游戏里的东西。
