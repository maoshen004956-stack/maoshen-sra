# MaoJam 1.0 本地完整曲库版

完整版包含 10 套原创伴奏、GM 182 套、Genos2 791 套。构建号 8 包含 GeneralUser GS 和 FluidR3 GM。自动伴奏在「素材库 → 音源」选择，MIDI 文件播放在「歌曲 → 音色库」单独选择。原风格里专有的硬件音色可能与原设备有差别。原版素材来自本地 SRA-Web 目录，仅用于本机及个人手机试奏，未核实对外分发许可。

[在线 MIDI 曲库](../Online/README.md)按需缓存，独立于安装包内的伴奏风格。

## 试奏

打开「素材库」后用搜索框右侧的「全部风格」选择 GM、Genos2 或原分类。可搜索名称或分类关键词。选中风格后点「载入演奏」，再按「播放」。星标收藏会置顶。曲库不依赖旧版程序运行。

## 准备本地曲库

```sh
./Scripts/build.sh mac
python3 Scripts/add-styles.py "/path/to/SRA-Web/site/assets"
./Scripts/build.sh mac
Tests/Library/run-mac.sh "$PWD/cmake-build-apple/deps/JUCE-9.0.7" "$PWD/cmake-build-apple/mac/MaoJam_artefacts/Release/MaoJam.app/Contents/Resources"
```

脚本用本项目的编曲内核检查每个文件，将资源及元数据复制到 cmake-build-apple/Private/SRA。重新生成后再次执行构建命令。曲库文件不会进入源码备份或 Git，提供源码包时须另行准备本人有权使用的风格文件。Products 目录里带 Full 的安装包才包含新增曲库。

## iPhone 安装与续签

开发签名有期限，到期可用原账号重新签名安装，保留相同 Bundle ID 和 Team。先在 Xcode 中确认开发团队与已配对设备的标识，保持手机解锁，使用以下命令更新本机开发版。脚本通过 Xcode 自动签名并安装到指定设备。不要先卸载，以免丢失收藏、设置和自行导入的素材。

```sh
xcrun devicectl list devices
./Scripts/install-iphone.sh "$DEVICE_UDID" "$TEAM_ID"
```

开发包包含面向已登记设备的签名资料，不能作为公开安装包。若手机提示开发者未受信任，在「设置 → 通用 → VPN 与设备管理」中核对开发者账号及应用名，只对自己的开发账号确认。保留手机网络连接以完成验证。

## 基础版

若需构建只含原有 10 套风格的版本，使用干净的新构建目录，避免旧资源残留。例如 `MAOJAM_OUT="$PWD/cmake-build-apple-base" MAOJAM_BASE_ONLY=1 ./Scripts/build.sh mac`。对外分发前仍需完成[发布检查](Release.md)。
