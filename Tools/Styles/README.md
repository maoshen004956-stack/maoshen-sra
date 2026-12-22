# MaoJam 内置伴奏

这十套伴奏在 `generate.py` 中以节奏、和弦编配、乐器、力度和时间偏移的形式编写。生成只需 Python 标准库，无需网络、用户曲库或外部 MIDI 文件。成品位于 `Resources/Styles`。音源授权随应用另附。

| 风格 | BPM | 拍号 | 编配 |
| --- | ---: | --- | --- |
| 01 Velvet Pop | 98 | 4/4 | 电钢琴切分，木吉他回应，副歌叠弦乐 |
| 02 Moonlit Swing | 132 | 4/4 | 行进贝斯，三连音摇摆，叮叮镲 |
| 03 Coral Bossa | 114 | 4/4 | 尼龙弦吉他交替切分，边鼓和康加 |
| 04 Pocket Funk | 106 | 4/4 | 击弦古钢琴短奏，闷音吉他和十六分贝斯 |
| 05 Paper Ballad | 74 | 4/4 | 钢琴长和弦，民谣吉他分解，弦乐衬底 |
| 06 Skyline Rock | 122 | 4/4 | 过载吉他五度和弦，拨片贝斯 |
| 07 Amber Waltz | 102 | 3/4 | 三拍钢琴、原声贝斯、长笛尾句 |
| 08 Neon Disco | 120 | 4/4 | 四拍底鼓，八度合成贝斯，反拍吉他 |
| 09 Island Skank | 82 | 4/4 | 第三拍重音，反拍电吉他，风琴回应 |
| 10 Copper Blues | 92 | 4/4 | Shuffle 贝斯，钢琴短句和吉他应答 |

## 文件与段落

文件采用单轨 SMF 0、480 PPQ 和 SRA 格式 B。首拍前的专有元数据包含速度、拍号和 18 个段落的长度。大调、小调和属七三组素材在相同节拍位置对齐，运行时由引擎根据当前和弦移调并调整延伸音。

每个风格提供四个四小节主段。Main A 留出演奏空间，B 增加回应，C 加厚和声，D 在句尾增加高声部。Intro A–D 长度分别为 1、2、2、4 小节，Ending A–D 长度分别为 1、2、2、2 小节。另含 Fill A–E 和 Break，每个一小节。当前引擎的公开命令只直接触发 Fill A–D。

## 从项目根目录重建与测试

```sh
python3 Tools/Styles/generate.py
work=$(mktemp -d)
cc -std=gnu99 -O2 -IVendor/libsracore Tools/Styles/verify.c Vendor/libsracore/*.c -lm -o "$work/verify"
"$work/verify" Resources/Styles/*.mid
```

运行 `generate.py` 会替换同名内置文件。验证程序使用本项目的 C 编曲器，采用 120 BPM 模拟时钟逐个切换四组前奏、主段、过门、Break 和尾奏。在大、小、属七三种和弦下复核段落时长、鼓、低音、伴奏事件以及播放结束后非打击乐音符是否全部释放。十种风格共运行 120 次。该测试不启动音频设备。
