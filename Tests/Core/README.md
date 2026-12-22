# 音频内核回归测试

在仓库根目录执行。需要 C99、C++17 编译器及项目自带的音源与风格，无需音频设备、JUCE 或网络。每次运行都在临时目录编译并清理测试程序。

```sh
Tests/Core/run.sh
LONG_TEST=1 Tests/Core/run.sh
SANITIZE=1 Tests/Core/run.sh
SANITIZE=thread Tests/Core/run.sh
```

常规测试覆盖双声道离线渲染、44.1 与 48 kHz 采样率、全部内置风格、音源并发加载与释放、损坏文件回退、和弦及转位、分键、爵士和弦识别、同步起奏、加花、手动与定长循环、混音、换风格和急停。模拟 MIDI 输出检查重击、延音踏板和关闭声部时的音符释放。测试不替代真机延迟和外接 MIDI 设备验收。

长测以 120 BPM 离线渲染 10 分钟，穿插和弦变化、清和弦、加花与 Break。每秒检查一次时钟，结束时应精确收到 28,800 个 MIDI 时钟事件。停止 50 毫秒后检查干声为零。

`SANITIZE=1` 启用 AddressSanitizer 和 UndefinedBehaviorSanitizer，`SANITIZE=thread` 单独检查数据竞争。需要编译器提供相应运行库。可使用 `CC`、`CXX` 切换编译器。

## 检查选配的 SRA 风格库

先生成 macOS 构建，在 zsh 中指定本机旧库的 assets 目录。以下程序仅读取原文件，按每个文件最初的 2 秒检查合成结果，遇到不支持、开头无声或非有限采样会报告错误。曲子有休止时需要人工复听。

```zsh
c++ -std=c++17 -O2 -ICore Tests/Core/CheckLibrary.cpp cmake-build-apple/mac/libMaoCore.a -o /tmp/check-maojam
/tmp/check-maojam Resources/Sounds/*.sf3 "$ASSETS"/{genos2,gm}/**/*.(fps|prs|sst|mid)
```
