# True Cone Shouts 1.4.1 更新审计

日期：2026-10-02。Nexus 模组：183927。

1.4.1 恢复并推进之前未发布的 1.4.0 兼容性更新，目标为 Steam Skyrim 1.7.104、SKSE64 2.3.1、Address Library v13 与 CommonLibSSE-NG 10.0.1。Release 编译和包验证完成；未在游戏中测试。

## 来源与上次记录

- [作者源码](https://github.com/dickmna/TrueConeShouts)，原始 commit `15b80c65d37c33068eeabd3c03a86d7a0cce607b`。
- [Nexus Files](https://www.nexusmods.com/skyrimspecialedition/mods/183927?tab=files) 检查时仍为 1.3.1。
- 本机历史 session `rollout-2026-07-28T14-09-54-019fa758-1238-7752-8190-b6916c885e7b.jsonl` 的 2026-08-26 操作记录含未发布的 1.4.0：移除旧依赖 registry、迁移 BSGeometry alpha/shader 字段和版本说明。此次恢复相应修复，但未沿用错误的“无结构依赖”元数据。
- [CommonLibSSE-NG v10.0.1](https://github.com/alandtse/CommonLibSSE-NG/releases/tag/v10.0.1)，commit `de1ca9826919d04649e21e93358d7313459e0a68`。

## 评论和 Bugs

- [Bugs](https://www.nexusmods.com/skyrimspecialedition/mods/183927?tab=bugs) 有一条 2026-09-01 “Needs recompiling for Skyrim 1.7.104”，作者 09-02 回复即将更新，09-13 用户感谢。本次编译针对该版本；这不等同于已在游戏内复现并验证。
- [Posts](https://www.nexusmods.com/skyrimspecialedition/mods/183927?tab=posts) 的新版 Skyrim 更新请求在本次版本范围内。
- 旧反馈中的 MO2 Data 目录和 Soul Tear 文本问题已按当前正确安装根及稳定英文名称处理。
- Cyclone/Bend Will 密度补偿例外保留，未误删其碰撞与尺寸调整。缺少 crash log 的历史 AE 崩溃无法归因或声称解决。

## 改动

- 使用 CLNG 10.0.1 当前 BSGeometry `alphaProperty` / `shaderProperty` 字段，修正密度补偿与场景诊断读取。
- SKSE 导出元数据声明 Address Library 与更新后结构依赖；不再错误设置 UsesNoStructs。最低 SKSE 2.3.1、兼容列表 1.7.104；装载时再次检查版本，检查发生在读取配置和写入 Hook 前。
- ConeProjectile 的 UpdateImpl 0xAB、Handle3DLoaded 0xC0 与 CLNG 当前 SE/AE 定义一致。
- 保留 1.3.1 碰撞、4x 初始视觉尺寸、距离包络、2.2 密度、120 world-Z 偏移，以及可选 Soul Tear 原有功能。
- Soul Tear 生成工具使用固定 Mutagen 0.53.1，更新作者和版本说明；添加独立二进制记录验证器。
- 包含完整项目源码、对应第三方源码归档、许可文本和准确构建信息，安装在专属 Docs 路径。

## 已验证

- MSVC 19.44.35227 / Windows SDK 10.0.26100 / C++23 / x64 Release 编译成功。CLNG 同编译器源码构建，SE/AE ON、VR OFF，未使用不匹配的 19.51 预编译库。
- `dumpbin` 确认 x64 DLL 导出 `SKSEPlugin_Load`、`SKSEPlugin_Version`；无额外 spdlog、fmt 或 OpenVR 动态库依赖。
- 对 PE 导出区做静态解析：版本 1.4.1、Address Library 格式 V5、UsesNoStructs 未设置、结构依赖位正确、兼容 1.7.104、最低 SKSE 2.3.1。Address Library 格式 V5 与 Nexus 包版本 v13 是不同字段。
- 可选 SoulTearCone.esp 使用本机 Skyrim 1.7.104 master 生成，验证 11 个记录、2 个稳定新增 FormID（0x800/0x801）、三词 Voice 类型、cone delivery、第三词 EFIT 300 伤害、60 秒重生与命令上限 perk。
- 两种 FOMOD 组合解析成功：仅 DLL/INI 主文件，或主文件加 SoulTearCone ESP；正确 Data 根与 Docs 路径，无 Data/Data，无冲突文件。
- `git diff --check` 通过，运行包与源码包已生成 SHA-256。

仍需游戏内确认 SKSE 装载日志、Hook 运行、Cone 命中/VFX、Soul Tear 和既有存档。运行包说明没有将静态验证写成游戏实测。

归档：`TrueConeShouts-1.4.1-FOMOD.zip`、`TrueConeShouts-1.4.1-Source.zip`；校验：`TrueConeShouts-1.4.1-SHA256SUMS.txt`。
