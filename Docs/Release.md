# MaoJam 1.0 发布检查

适用于 macOS 和 iPhone。以下是构建交付前的核对项。签名、公证、授权和商店审核均以实际发行记录为准。

## 1　授权和分发渠道

- [ ] 本版选择 AGPL-3.0-only。[SRA Web 与 libsracore](https://github.com/imzzdenis/sra_web) 采用 AGPLv3，[JUCE 9.0.7](https://github.com/juce-framework/JUCE/blob/9.0.7/LICENSE.md) 采用其 AGPLv3 选项。收费分发本身不会免除许可义务。闭源发行须先解决全部相关代码权利，单独购买 JUCE 商业授权只涉及 JUCE。
- [ ] 按 [AGPL 第 4–6、10、13 条](https://opensource.org/license/agpl-v3)核对署名、修改说明、许可、对应源码和再分发条件。若采用网络下载分发，建议在二进制下载处同时提供可免费取得、与该构建一致的完整对应源码包，包含修改的核心、构建脚本、资源生成工具及所需 JUCE 依赖源码。从空目录重建一次。保留版本标签、下载地址和校验值。不得把私有仓库路径当作公众下载地址。将来新增可远程交互的网络服务时，另核实第 13 条。
- [ ] 在 TestFlight、App Store 或 Mac App Store 对外分发前，逐项复核 [Apple 标准许可](https://www.apple.com/legal/internet-services/itunes/dev/stdeula/)中的再分发限制、实际适用的开发者协议、签名及渠道限制与 AGPL 的兼容性。无法同时遵守时暂停该渠道分发，先取得所需授权或专项法律意见。
- [ ] 核对 [GeneralUser GS 许可](https://github.com/mrbumpy409/GeneralUser-GS/blob/main/documentation/LICENSE.txt)及本地 GeneralUser-GS.txt。许可允许在软件中使用该音源，作者同时披露了部分采样来源的不确定性。随包 SF3 的文件头显示 2.0.3 BETA。发布方应复核采样来源并留档，无法接受风险时替换。内置风格仅打包 Tools/Styles 生成的 10 首，排除本机第三方曲库和测试素材。
- [ ] 检查 Legal 下的 AGPL.txt、JUCE.txt、GeneralUser-GS.txt、Notices.txt 和 Privacy.md 能从应用内打开。更新依赖时，核对 [JUCE 第三方物料清单](https://github.com/juce-framework/JUCE/blob/9.0.7/JUCE.spdx.json)、TinySoundFont 与 stb_vorbis 的随附许可，更新所用版本与修改日期。

## 2　隐私、权限和商店资料

- [ ] 将[隐私说明](Privacy.md)连同真实的发布主体、有效的支持联系方式，发布到公开可访问的 HTTPS 页面。在 App Store Connect 填写隐私政策和支持网址，应用内提供便捷的政策链接，核对 [Apple 审核指南 5.1.1](https://developer.apple.com/app-store/review/guidelines/#privacy)。
- [ ] 按 [App Privacy 规则](https://developer.apple.com/app-store/app-privacy-details/)复核归档二进制、第三方依赖与运行时流量。核对可选在线曲库的授权凭据、检索内容、限流和反向代理日志，逐项复核收集、关联、用途和保存期限。用户自行配置的 MIDI 目的端、系统备份及文件提供方应与客户端自身的数据处理区分。发布前依据实际服务配置更新隐私清单和商店声明。
- [ ] 从 Xcode Organizer 生成归档隐私报告。确认 iPhone 包根目录和 Mac 的 Contents/Resources 中实际包含 PrivacyInfo.xcprivacy。执行 `plutil -lint Resources/PrivacyInfo.xcprivacy` 只检查属性列表语法。对照 [Apple 允许的理由](https://developer.apple.com/documentation/bundleresources/app-privacy-configuration/nsprivacyaccessedapitypes/nsprivacyaccessedapitypereasons)检查最终调用与下表一致。

| API 类别 | 理由 | 代码对应的功能 |
|---|---|---|
| FileTimestamp | C617.1、3B52.1 | 检查应用内资源及用户选中文件或目录的大小和元数据 |
| DiskSpace | E174.1 | 导入前检查空间，空间不足时拒绝写入并提示用户 |
| SystemBootTime | 35F9.1、8FFB.1 | JUCE 的计时、触控和 Core MIDI 时间戳转换 |

应用设置使用本地 JSON。JUCE 9.0.7 的 macOS 专用代码还会读取系统外观和辅助功能偏好，见 juce_Windowing_mac.mm 与 juce_Accessibility_mac.mm。Mac 归档前检查这些调用实际是否保留。若适用，应通过支持的系统外观和辅助功能 API 替换，再重新审计。CA92.1 仅适用于本应用自己的用户默认值，不能用来说明读取系统设置。MIDI 键盘也不属于系统输入法。

- [ ] 检查音频输入通道为零，系统不弹出麦克风授权。实测 iPhone 锁屏、切出、暂停、电话打断、耳机拔插、设备切换以及重新进入后的播放行为。后台音频只用于用户需要的播放，停止后检查能耗。同步更新商店说明和审核备注。

## 3　构建和验收

- [ ] 确认产品名与图标使用权、发布主体、开发团队、Bundle ID、版本号和递增的构建号。Release 中关闭 MAOJAM_QA 等测试选项，排除私钥、临时文件、开发路径及测试数据。
- [ ] 从项目根运行 `Tests/Core/run.sh`、`SANITIZE=1 Tests/Core/run.sh`、`Tests/Library/run-mac.sh "$JUCE_DIR"` 及 [10 套风格验证](../Tools/Styles/README.md)。检查丢失或损坏资源、磁盘空间不足、同名更新与回滚、批量导入、重启保留及旧版本升级。
- [ ] 在实际支持的 Mac 与 iPhone 上断网冷启动。测试小屏和横竖屏布局、多点触控、长按、移调、变速、切段与循环，外接 MIDI 端口热插拔和紧急停音。长时间演奏检查爆音、挂音、内存峰值和异常耗电。验证隐私和许可入口可读。
- [ ] Mac 站外发行使用 Developer ID Application 签名和 Hardened Runtime。按 [Apple 公证流程](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution)完成公证并附加票据，验证最终容器、签名和 Gatekeeper，在无开发环境的 Mac 上试装。Mac App Store 版本另行配置 App Sandbox、用户选择文件访问权限及商店签名，验证沙箱路径和升级迁移。
- [ ] iPhone 使用真实开发团队和相应描述文件，选择通用 iOS 设备归档并在 Organizer 验证。核实分发授权后再经 [TestFlight](https://developer.apple.com/testflight/) 进行真机内测。模拟器构建不能直接装到 iPhone 上。
- [ ] 保留归档、调试符号和上个稳定版本的源码及安装产物。准备截图、演奏与导入步骤、支持页、年龄分级、出口合规和各销售地区所需资料。记录实际验收设备、系统版本、失败案例及修复结论。
