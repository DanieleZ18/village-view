# village-view

基岩版 LeviLamina 客户端 mod：在本地世界里显示村庄范围、中心、刷铁傀儡范围，读村庄绑定、村民工作状态、交易和铁傀儡刷新，并把结果存成 JSON Lines。只读、只显示、只记录，不改游戏机制。

> 代码是作者让 AI（Claude Code）写的，给 B站 刷铁塔设计那期视频做实测用。有些功能还没进游戏试过，每条改动和试没试过见 `CHANGELOG.md`。

## 版本

- LeviLamina 26.60.12（客户端版，对应游戏 26.60.5）。
- 别的游戏版本用不了，LeviLamina 跟上新版本以后再跟着升。

## 下载

**第一次装，看 [图文安装教程](docs/安装教程.md)**（从装 LeviLauncher 开始，一步步来）。只支持 Windows 电脑，手机用不了。

**手机或最新版本**：用 [村庄显示行为包](docs/行为包.md)。按公式推算、读不到真实中心，但装上就能用，不用 LeviLauncher。

不想自己编译的话，到右边的 Releases 下载：`village-view-v*.mcmod` 用启动器的「导入 .mcmod」导入；`village-view-v*.zip` 解压出来是一个 `village-view` 文件夹，照下面「安装」手动放进去。两个文件内容一样。

## 编译

要装：

- [xmake](https://github.com/xmake-io/xmake)（3.1 以上）
- [LLVM](https://github.com/llvm/llvm-project)（clang-cl，22 版；LeviLamina 官方编译流程用的也是 22）
- Visual Studio 2022（MSVC 和 Windows SDK）

在仓库根目录：

```powershell
xmake repo -u
xmake f -a x64 -m release -p windows -y --target_type=client
xmake -y
```

第一次编译会自动下载并从源码编译 LeviLamina 和它的依赖，要一段时间。编好以后，mod 在 `bin/village-view/`。

## 安装

1. 用 LeviLauncher 建一个 26.60 实例，装上 LeviLamina 客户端版。建议勾选「实例隔离」，让测试世界和平时玩的存档分开。
2. 把 `village-view` 文件夹（Releases 里下载解压的，或者自己编出来的 `bin/village-view/`）整个拷进 LeviLamina 客户端的 `mods` 目录（没有就新建）。
3. 启动实例，进一个本地世界。

## 用法

在本地世界里（要开作弊）：

- `/vv start`：打开显示。之后一直显示离你最近的村庄：绿框是村庄盒子，白线是中心，橙框是铁傀儡刷新范围，底部状态栏写床、村民、过去一天上过班的人数和条件够不够。
- `/vv grid`、`/vv active`、`/vv golems`、`/vv box`、`/vv spawn`、`/vv bar`：分别开关能刷的格子、激活范围、铁傀儡落点、村庄盒子、刷新范围、状态栏；`/vv all`、`/vv off` 全开、全关。
- `/vv sim 4`～`/vv sim 12`：激活范围按的模拟距离。
- `/vv info`：在聊天栏列出详情。
- `/vv probe`：自检，列出读到的村庄数据。
- `/vv speed 4`：游戏速度调到 4 倍（1～100，状态栏括号里是实际跑到的倍数，调的是游戏自带的模拟时间倍率，少挂机用；进世界时总是 1 倍）。
- `/vv skip 60 10`：用 10 倍速快进 60 分钟游戏时间，到了自己回到 1 倍。
- `/vv stop`：关掉显示。

刷铁塔设计的测试场地（主塔计数、R1～R4、R7 对照、测试村、自动跑、金块图、T8、T9 方块、T10 前哨、T12 和 T13 的小村）：`/ifd help` 列出全部（八行），都是 `/ifd` 加名字（输开头几个字，提示里只剩对得上的）。场地只用原版指令搭（`fill`、`setblock`、`summon`），要站在场地旁边输（`/ifd go_t` 之类会传过去）。

记录在 mod 文件夹的 `data/<世界名>/` 里：`claims.jsonl`、`golems.jsonl`、`villages.jsonl`（中心挪动、铁傀儡进出名额）、`probe.jsonl`、`tests.jsonl` 每行一个 JSON；`results.json` 是测试村每段的结果，`hamlet.json` 是小村（T12、T13）每段的结果，`ifd.json` 记 `/ifd back` 回去的位置和 `/ifd t_long` 开没开。指令和旧行为包的对照见 `docs/command-map.md`。

## 许可

MIT，见 `LICENSE`。第三方组件的许可见 `THIRD_PARTY_NOTICES.md`。
