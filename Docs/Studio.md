# MaoJam 录音室音色试听

在「演奏」里选内置风格 **Copper Blues**，速度设为 100，选择 Main B。用 C7、F7、G7 轮流伴奏。打开「混音 → 音源设置」。在 Mac 上，音源设置与音量滑杆并排显示。在手机上，点「音源设置」或「音量与效果」切换面板。

1. 从「基础音色库」选择 GeneralUser-GS、FluidR3 GM 或已导入的音色库。切换基础库会重新载入伴奏，建议先选好，再点播放。
2. 点「全关」听基础库。播放中点任一乐器行，从下一个音符起，匹配的伴奏音符改用该行的专业采样。已经发出的音符自然结束。关掉该行后，乐器继续用基础库发声。要静音请用音量滑杆。
3. 点「全开」启用八种专业音源。选择会随会话和场景保存。旧版的专业模式对应全开，标准模式对应全关。
4. 「演奏」底部的「主奏音色」控制手弹旋律。第 4 项酒吧钢琴（Honky Tonk）来自基础音色库，与伴奏钢琴的开关互相独立。

## MIDI 歌曲

在「歌曲」页点「试听爵士吉他 · Jazz Café」。若已经打开其他歌曲，在「我的歌曲」菜单末尾点「试听 · 爵士吉他」。试听曲会作为本地 MIDI 副本保存。可以在播放中点「音源设置」，先点「全关」，再单独打开「爵士吉他」，对比同一段旋律。点「完成」回到音轨。要给其他 MIDI 换爵士吉他，请点对应轨道的「音色」，选择吉他组里的「027 爵士吉他」。切换后从下一个音符开始生效。

![歌曲专业音源](Images/SongSources.png)

歌曲与编曲分别保存八个开关。「歌曲」的开关适用于该页所有曲目。每首歌曲的手动音色、音轨音量和静音仍保存在各自的混音文件里。专业采样由 [sfizz](https://github.com/sfztools/sfizz/tree/8f58bd979305f454989c9c783c6ec0a21fe8dc41) 播放。一个音符只使用一个音源。程序按轨道和 MIDI 通道分配采样器，每种专业音源预留两个歌曲声部、一个伴奏声部。额外声部、音域之外的音符、未匹配的音色与特殊音色库变体使用基础音色库。主奏键盘和外接 MIDI 输出保持原有行为。

| 乐器 | 适配范围 | 采样来源 |
| --- | --- | --- |
| 原声鼓 | 底鼓、军鼓、踩镲、通鼓、吊镲、叮叮镲等，按力度分层，每层轮换三次录音，闭镲截断开镲。部分电子、刷奏及民族鼓组保留原库 | [Lars Muldjord 与 FreePats 的 MuldjordKit](https://freepats.zenvoid.org/Percussion/acoustic-drum-kit.html)，CC BY 4.0 |
| 三角钢琴 | 原声钢琴类，21–108，六层力度 | [Alexander Holm 的 Salamander Grand Piano V3](https://freepats.zenvoid.org/Piano/acoustic-grand-piano.html)，CC BY 3.0 |
| 爵士吉他 | GM 027，35–86，低中音分轻重两层，同音四次轮换 | [FreePats FSBS Jazz Bridge](https://freepats.zenvoid.org/ElectricGuitar/clean-electric-guitar.html#FSBS_Jazz)，CC0 |
| 清音电吉他 | GM 028，35–86 | [FreePats FSBS Clean Bridge Small](https://freepats.zenvoid.org/ElectricGuitar/clean-electric-guitar.html)，CC0 |
| 尼龙弦吉他 | GM 025，29–88 | [FreePats Spanish Classical Guitar](https://freepats.zenvoid.org/Guitar/acoustic-guitar.html)，CC0 |
| 过载、失真吉他 | GM 030、031，35–86，分别映射到两种效果处理，双采样轮换 | [FreePats FSBS Distorted #2 和 #1](https://freepats.zenvoid.org/ElectricGuitar/distorted-electric-guitar.html)，CC0 |
| 指弹电贝斯 | 指弹音色，23–55，保留原库拨片、击弦和合成贝斯 | [Andrea Biasior 与 FreePats 的 Finger Bass YR](https://freepats.zenvoid.org/ElectricGuitar/clean-electric-bass.html)，CC0 |

鼓组转换参考 [Yamaha Genos Data List 的 Drum/SFX Kit List](https://data.yamaha.com/files/download/other_assets/3/1131013/genos_en_dl_f0.pdf)。按 Bank、Program 和键位区分部分 Revo 踩镲、刷奏、拉丁打击乐及电子音色。部分 Genos2 扩展键位采用近似音色。未确认的音效、循环触发键等仍可能不发声。两种模式共用鼓组映射。

以上 GM 音色编号从 1 开始。

## 重新构建

在 Mac 上安装 Xcode、CMake、Ninja、7zz 和 Python 3。运行以下命令，首次下载原始采样约 1.11 GB。依赖和生成的采样放在本地构建目录内。开发 IPA 需要有效的本机签名配置。

```bash
python3 -m venv cmake-build-apple/studio-env
source cmake-build-apple/studio-env/bin/activate
python3 -m pip install numpy soundfile
./Scripts/prepare-studio.sh
./Scripts/build.sh mac
./Scripts/build.sh xcode
./Tests/Core/studio.sh
```

默认目录为 `cmake-build-apple/Private`。其中 `Sfizz` 保存 macOS 通用静态库、iOS 真机静态库和头文件，`Pro` 保存八套 SFZ、681 个 FLAC 及署名与许可。预处理包括裁短、尾部淡出、力度分层、键位调整和重新封装。已有该目录时可直接构建。若使用模拟器，请使用单独的构建目录并在配置时传入空的 `-DMAOJAM_STUDIO_DIR=`。未准备音源包的默认构建仍提供鼓组映射与双 SoundFont。

`Tests/Core/studio.sh` 检查采样器发声、重复鼓击、通道隔离、回退和两种采样率，随后运行编曲和 MIDI 歌曲测试。在脚本输出的临时目录中，`standard.raw` 与 `studio.raw` 为同一首十二小节伴奏，48 kHz 双声道交错浮点格式。试听从第 5 小节 Main B 开始可同时听到四件乐器。可用以下命令转成 WAV。

```bash
ffmpeg -f f32le -ar 48000 -ac 2 -i studio.raw studio.wav
```
