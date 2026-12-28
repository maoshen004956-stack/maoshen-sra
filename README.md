# <img src="Resources/Legal/Mark.png" width="42" alt=""> MaoJam

MaoJam 是一款为 **Mac、iPhone 和 iPad** 设计的自动伴奏与 MIDI 播放软件。点和弦垫或接入 MIDI 键盘，鼓、贝斯和伴奏会跟随和弦演奏。可以循环练一段即兴，也可以从前奏、主段、加花一直排练到尾奏。演奏时无需登录或联网。

[演奏手册](Docs/Guide.md) · [完整曲库与真机续签](Docs/Full.md) · [风格清单](Tools/Styles/README.md) · [隐私说明](Docs/Privacy.md) · [发布检查](Docs/Release.md)

<p>
  <img src="Docs/Images/Mac.png" alt="Mac 演奏台，包含和弦垫、循环控制和独奏键盘" width="72%">
  <img src="Docs/Images/iPhone-Max.png" alt="iPhone 竖屏演奏台，Main 和 Fill 分为两排" width="22%">
</p>

## 第一次演奏

1. 打开「演奏」，先调低音量。默认风格是 Velvet Pop，速度为 98 BPM。
2. 点「播放」，每小节依次点一次 **Cmaj7 → Am7 → Dm7 → G7**。第二圈按 **Fill B**，听加花如何带入 B 段。点「尾奏」收尾。
3. 打开「素材库 → 音源」，选 **FluidR3 GM**，点「载入演奏」后重新播放。换回 **GeneralUser-GS** 即可对比同一段伴奏。切换音源保留风格和速度，会停止播放并清除临时循环。
4. 练习独奏时，在「混音」调整各声部音量并保存到四个场景之一。场景会记住音源、风格、和弦垫、速度与混音，和弦循环只保留在本次演奏中。

Mac 用空格启停，Esc 急停，和弦垫左上角显示快捷键。iPhone 竖屏的 Main A–D 与 Fill A–D 上下对应，横屏时两排按钮在左侧。底部可以切换和弦垫和独奏键盘。

[查看 iPhone 横屏](Docs/Images/iPhone-Landscape.png) · [素材库](Docs/Images/Library.png) · [混音台](Docs/Images/Mixer.png)

## 选择输出声卡

点右上角「••• → 设置与帮助」，在「输出声卡」查看当前设备和实际采样率。Mac 可以选择「跟随系统」或指定声卡，四路及以上的声卡还可以选择立体声输出通道。宽屏下也可直接点顶部的采样率切换声卡。iPhone 和 iPad 点右侧的系统输出图标，USB 音频设备由系统管理。[查看输出设置](Docs/Images/AudioOutput.png)

## 浏览与缓存在线歌曲

打开「歌曲 → 在线曲库」即可逐层查看 01 流行歌曲（4,418 首）、02 古典与器乐（3,626 首）和 05 鼓组与节奏（76,194 份）。点目录进入，点「上一级」返回，点当前目录名可直接跳回某一层。每个目录右侧的数字包含它的所有下级曲目。

- 在「全部目录」搜索会查找整个曲库。进入文件夹后，搜索范围只包括当前目录和它的子目录。可用六位编号，或用空格分隔艺人、曲名、素材包、奏法等关键词。可以叠加 BPM 和时长筛选。
- 例如在「01 流行歌曲」搜索「周杰伦 七里香」，或在「05 鼓组与节奏 → 流行摇滚 Pop Rock」搜索「EZD FILLS」。点结果中的曲名打开所在目录并清除关键词，点右侧按钮播放。
- 「全部曲目」平铺当前目录下的所有结果。「浏览目录」切回分层浏览，保留关键词和筛选。「重置」返回全库并清除筛选。

点「缓存播放」后，MaoJam 验证文件并自动开始播放。已缓存曲目显示「本地播放」。断网时直接进入「歌曲 → 我的歌曲」，选择曲目即可。点「移除」只删除本机副本和混音设置。缓存与混音在 Mac 和 iPhone 上各自保存。

首次使用在线功能需要独立的设备授权。出现提示时点「导入设备授权」，选择为本机签发的 .key 文件。授权和在线歌曲不包含在安装包或源码中。参阅[曲库部署、更新与访问限制](Online/README.md)。

## 播放 MIDI 歌曲

打开「歌曲 → 导入 MIDI」，选择一首 `.mid` 或 `.midi`，导入后自动播放。Mac 也可以将文件拖到「歌曲」页。可用[示例曲 MaoJam-Demo.mid](Tests/Fixtures/MaoJam-Demo.mid) 试听四个声部和中途变速。

第一行是默认静音的**木鱼节拍器**，点「已静音」开启，拖动滑杆调整音量。曲名右侧的 − / + 每次调节 1 BPM，点 BPM 数字可选择预设速度或恢复原速。改变播放速度会保留曲中的相对变速，音高不变。

播放中也能单独换乐器。Mac 点轨名右侧的「音色」，iPhone 点轨名下方的「音色 · 跟随原曲」。打开分类菜单，选「吉他 → 钢弦吉他」，从下一个音符开始试听。可以连续换选，点「完成」回到混音，点「跟随原曲」恢复 MIDI 中的乐器变化。[查看音色选择器](Docs/Images/Track-Instruments.png)

在曲名下方找到「钢琴主旋律」，按「静音」就能跟着剩下的贝斯、木吉他和鼓组练习独奏。各轨滑杆显示相对音量，取消静音会恢复原值。设置按歌曲保存在本机。「重置」可恢复整首歌的默认混音。

在下方「音色库」切换 GeneralUser GS、FluidR3 GM 或已导入的音源，切换时保留进度和播放状态。拖动进度条定位，点「循环」反复练习。下次从「我的歌曲」打开已保存的副本。[查看歌曲页竖屏布局](Docs/Images/Song-iPhone.png)

## 自动匹配乐器和鼓组

载入 Genos 伴奏后，MaoJam 会按选库指令和音色编号，把吉他、贝斯、弦乐、铜管、人声等声部匹配到当前 SoundFont。主鼓和副打击乐共用「混音 → 鼓组」音量。副打击乐在本机播放，避免外接 GM 设备把第 9 通道当作旋律弹出。原风格文件不变。

「歌曲」里的普通 GM/GS 文件保留原有音色选择。包含 XG System On 的文件会启用雅马哈旋律音色映射，明确选用 XG 打击乐库的其他通道也能识别为鼓组。手动选音色优先，点「跟随原曲」可恢复自动选择。部分扩展奏法使用相近的 GM 采样，无法还原原琴专属的循环和效果。

映射参考 [Yamaha Genos Data List](https://data.yamaha.com/files/download/other_assets/3/1131013/genos_en_dl_f0.pdf) 和 [Genos2 Data List](https://www.scribd.com/document/909748949/Genos2-Data-List-en-C0) 的 Voice List、MegaVoice Map 与 Drum/SFX Kit List。手册中的音色编号从 1 开始，代码使用从 0 开始的 MIDI 编号。

## 选择曲库

| 本地构建 | 伴奏风格 | 音源 |
| --- | --- | --- |
| 基础版 | 10 套原创风格 | GeneralUser GS、FluidR3 GM |
| 完整版（文件名含 `Full`） | 983 套，含原创 10 套、GM 182 套、Genos2 791 套 | 同上 |

从 Git 新检出后默认构建基础版。完整曲库使用本机的 SRA-Web 素材，生成后可独立运行。原库的 973 个文件、安装包和开发签名资料均不进入 Git。

两版都可以从「素材库」导入自己的 SF2、SF3 和兼容的伴奏风格。Mac 支持拖入文件或递归导入文件夹，iPhone 可从「文件」多选。重新导入同类同名素材会保留上一版，选中条目后可回滚。普通 MIDI 歌曲请使用「歌曲」页播放。支持格式、大小限制和 MIDI 分区设置见[演奏手册](Docs/Guide.md)。

## 从源码运行

在 Mac 上安装完整 Xcode 和目标平台 SDK，并准备 CMake 3.22 以上版本、Ninja、Bash 和 curl。完整曲库的索引脚本还需要 Python 3。以下命令均在仓库根目录运行。

### Mac

```sh
./Scripts/build.sh mac
open cmake-build-apple/mac/MaoJam_artefacts/Release/MaoJam.app
```

首次构建自动下载并校验 JUCE 9.0.7 与 [FluidR3 GM](https://deb.debian.org/debian/pool/main/f/fluid-soundfont/)。约 142 MiB 的 SF2 文件保存在 `Resources/Sounds/`，可用 `./Scripts/prepare-fluid.sh` 单独恢复或校验。直接调用 CMake 前也要先运行该脚本。

默认生成 macOS 13+ 的 Apple Silicon 与 Intel 通用程序，DMG 位于 `cmake-build-apple/Products/`。未设置 `MAC_SIGN_ID` 时使用本机临时签名。对外发行还需完成签名、公证与授权核对。

### 加入原版 973 个风格

先完成一次 Mac 构建，供索引工具链接本项目的编曲内核。将下面的路径换成包含 `gm/catalog.json` 和 `genos2/catalog.json` 的实际目录。

```sh
python3 Scripts/add-styles.py "/path/to/SRA-Web/site/assets"
./Scripts/build.sh mac
```

脚本逐个读取风格的速度和拍号，复制文件并生成 `cmake-build-apple/Private/SRA/catalog.json`。此后同一构建目录下的 Mac 和 iPhone 构建都会包含完整库。要保留完整版并另做基础版，使用独立输出目录，避免残留资源。

```sh
MAOJAM_OUT="$PWD/cmake-build-apple-base" MAOJAM_BASE_ONLY=1 ./Scripts/build.sh mac
```

### iPhone

部署目标为 iOS 16+。运行以下命令生成并打开 Xcode 工程，在 MaoJam 目标的 Signing & Capabilities 选择开发团队和可用的应用标识，再选择设备运行。

```sh
./Scripts/build.sh xcode
open cmake-build-apple/xcode/MaoJam.xcodeproj
```

已有完整曲库、已配对的 iPhone 和开发账号时，可以用脚本自动签名并安装。先用第一条命令查找设备标识，再将第二条命令的两个占位参数替换成设备 UDID 和 Apple Team ID。

```sh
xcrun devicectl list devices
./Scripts/install-iphone.sh "<DEVICE_UDID>" "<TEAM_ID>"
```

开发签名有有效期。续签时使用原团队和 Bundle ID 覆盖安装，避免卸载导致本机素材和场景丢失。详见[真机安装与续签](Docs/Full.md)。

| 其他命令 | 用途 |
| --- | --- |
| `./Scripts/build.sh ios` | 编译真机 ARM64 版本，输出未签名的应用压缩包，不能直接安装 |
| `./Scripts/build.sh sim` | 构建 Apple Silicon 上的 iPhone 模拟器版本 |
| `./Scripts/build.sh qa` | 使用隔离数据运行 Mac 演奏与截图检查，之后重新执行 `mac` 恢复常规构建 |
| `./Scripts/source-bundle.sh` | 使用已校验的 JUCE 缓存打包源码、两套音源、10 套原创风格和文档，选配曲库另备 |

构建脚本默认使用 `cn.lbiya.maojam` 和构建号 `8`，可用 `BUNDLE_ID`、`BUILD_NUMBER` 调整。用 `MAOJAM_OUT` 指定绝对输出路径时，请在构建和生成曲库索引时使用同一路径。`JUCE_DIR` 可指向已解压的 JUCE 9.0.7 源码。

## 回归测试

以下命令使用默认 Mac 构建目录。音频内核测试可以单独运行，无需 JUCE 或音频输出设备。

```sh
Tests/Core/run.sh
Tests/Library/run-mac.sh "$PWD/cmake-build-apple/deps/JUCE-9.0.7" \
  "$PWD/cmake-build-apple/mac/MaoJam_artefacts/Release/MaoJam.app/Contents/Resources"

cc -std=gnu99 -O2 -IVendor/libsracore Tools/Styles/verify.c Vendor/libsracore/*.c \
  -lm -o /tmp/maojam-styles
/tmp/maojam-styles Resources/Styles/*.mid

c++ -std=c++17 -O2 -ICore Tests/Core/BankSwitch.cpp \
  cmake-build-apple/mac/libMaoCore.a -o /tmp/maojam-banks
/tmp/maojam-banks
```

上述检查覆盖和弦识别、播放时钟、循环、素材更新与回滚、120 次风格演奏和双音源往返切换。更多选项见[长测和内存检查](Tests/Core/README.md)。[首版验证记录](Docs/QA.md)记录了构建号 1 的测试范围。

## 项目结构与许可

| 目录 | 内容 |
| --- | --- |
| [Core](Core) · [Vendor](Vendor) | C++17 演奏引擎、libsracore 编曲、TinySoundFont 与 stb_vorbis 合成 |
| [Source](Source) | JUCE 界面、实时音频回调、MIDI 设备与控制映射、本地素材管理 |
| [Art](Art) · [Resources](Resources) | 图标、启动页、音源、风格、许可及隐私清单 |
| [Scripts](Scripts) · [Tools](Tools) · [Tests](Tests) | 构建、曲库索引、风格生成、试听与回归检查 |

项目代码按 [AGPL v3](LICENSE) 提供。第三方代码与素材各自保留原许可，详见[组件声明](Resources/Legal/Notices.txt)、[GeneralUser GS](Resources/Legal/GeneralUser-GS.txt) 和 [FluidR3 GM](Resources/Legal/FluidR3-GM.txt)。GM 与 Genos2 选配库仅用于本地试奏，公开分发前请核实相关权利并完成[发布检查](Docs/Release.md)。
