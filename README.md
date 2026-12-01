# village-view

基岩版 LeviLamina 客户端 mod：在本地世界里显示村庄范围、中心、刷铁傀儡范围，读村庄绑定、村民工作状态、交易和铁傀儡刷新，并把结果存成 JSON Lines。只读、只显示、只记录，不改游戏机制。

> 还在开发，功能见 `CHANGELOG.md`。

## 版本

- LeviLamina 26.60.12（客户端版，对应游戏 26.60.5）。
- 别的游戏版本用不了，LeviLamina 跟上新版本以后再跟着升。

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
2. 把 `bin/village-view/` 整个文件夹拷进 LeviLamina 客户端的 `mods` 目录（没有就新建）。
3. 启动实例，进一个本地世界。

## 许可

未定。第三方组件的许可见 `THIRD_PARTY_NOTICES.md`。
