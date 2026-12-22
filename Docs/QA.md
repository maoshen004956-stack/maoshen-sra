# MaoJam 1.0.0 · 本地验证记录

2026 年 12 月 22 日，构建号 1。测试环境为 Apple Silicon Mac、macOS 26.7.3、Xcode 27.2。此份记录涵盖本次迭代的自动化检查，分发前还要补齐[发布清单](Release.md)。

## 已做的检查

| 项目 | 方法和结果 |
|---|---|
| Mac | Release 通用程序包含 arm64 与 x86_64，部署目标 13.0。Apple Silicon 本机自动演奏接通 48 kHz 音频回调，切换到 Dm7 并触发 Fill B。实测非零输出。临时签名和 DMG 完整性检查通过。 |
| iPhone | 从单独的 iPhoneOS 与 iPhoneSimulator SDK 构建 ARM64，部署目标 16.0。iPhone 17 与 18 Pro 模拟器分别显示演奏台。在 18 Pro 模拟器中运行自动演奏，检查到 Dm7 及非零输出。模拟器不代表硬件延迟或真机外设表现。 |
| 演奏引擎 | 44.1 kHz、120 BPM 下离线渲染 600 秒，计数为 28,800 个时钟脉冲，停止后干声归零。覆盖 324 个和弦组合、分区、循环、同步、加花、换音源和急停。 |
| 内置风格 | 每套 12 次，共 120 次演奏检查，覆盖 Main、Fill、Intro、Ending 和 Break。10 套另经音源合成回归检查。 |
| 旧库兼容性 | 旧版 GM 182 个、Genos2 791 个，共 973 个文件，逐个加载并离线合成前 2 秒，973 个均有非零输出。包含 4 个 FPS 文件。没有对每首进行完整听评，硬件专有音色可能有差异。 |
| 素材库 | 检查导入、9 种风格扩展名、重复导入、更新后重启、回滚、删除、损坏和超限文件、内置资源保护。 |

首轮同时启动两台模拟器并编译时，一次启动遇到 Core Audio 服务超时退出，后续重启并复核显示正常。调整了 iOS 打开音频与 MIDI 的顺序，增加带标志的启动页。真机还需要观察冷启动和系统音频会话。自动演奏使用隔离的测试数据，交付构建已关闭 MAOJAM_QA。

## 实测画面与试听

[Mac 演奏](Images/Mac.png) · [iPhone 演奏](Images/iPhone.png) · [iPhone 换和弦](Images/iPhone-playing.png) · [Mac 曲库](Images/Library.png) · [Mac 混音](Images/Mixer.png)

Products 中的 MaoJam-Demo.m4a 使用本版内核及随包音源离线合成，依次为 Velvet Pop、Coral Bossa 和 Pocket Funk，共约 61 秒。使用 ffmpeg 可重建试听文件。

```sh
c++ -std=c++17 -O2 -ICore Tools/Preview.cpp cmake-build-apple/mac/libMaoCore.a -o /tmp/maojam-preview
/tmp/maojam-preview | ffmpeg -f f32le -ar 48000 -ac 2 -i pipe:0 -c:a aac -b:a 224k MaoJam-Demo.m4a
```

## 公开分发前仍待确认

- Intel Mac 与物理 iPhone 的实际运行、耳机和音箱路由、来电中断、锁屏、音频延迟、外接 MIDI 控制器、触控、文件提供器及大音源内存占用。
- 检查小屏、横屏与辅助功能。自绘演奏控件未逐个提供 VoiceOver 描述，仍需针对屏幕阅读器完善。
- 本地构建使用暂定组织名称 Maoshen Music 和标识 cn.lbiya.maojam，发布时确认主体、权属、支持渠道与商标。尚未上传商店，也未执行 Developer ID 公证或真机分发签名。
