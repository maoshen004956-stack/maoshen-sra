# MaoJam 私有 MIDI 曲库

客户端在歌曲页按需请求 HTTPS 接口。服务器只收录 01、02、05，保留外接盘的六位编号。分包文件、SQLite 索引、设备授权和授权摘要均保存在仓库及网站静态目录之外。服务端不提供原始目录、索引、批量下载或公开下载链接。

## 从整理好的索引生成曲库

在 Mac 的 MaoJam 项目根目录执行。第一个参数是含有「查找 MIDI.html」和「曲库索引.csv」的目录。选择一个全新、私有的工作目录，原件只读。

```sh
work="$(mktemp -d)"
index="/Volumes/MSSSD/音乐/40万编曲工程/00 曲库索引"
c++ -O2 -std=c++17 -ICore Online/probe.cpp -o "$work/probe"
c++ -O2 -std=c++17 Online/convert.cpp -framework AudioToolbox -framework CoreFoundation -o "$work/convert"
python3 Online/pack.py "$index" "$work/pilot" --probe "$work/probe" --pilot
python3 Online/compat.py "$work/pilot" "$work/probe" "$work/convert"
python3 Online/verify.py "$work/pilot" 10
python3 Online/treecheck.py "$work/pilot"
```

先上架测试版，使用两个临时授权，运行下方的 HTTPS 检查并用客户端验证离线播放。通过后再发布完整版本。全量校验的预期数量应来自已复核的本地索引。

```sh
python3 Online/pack.py "$index" "$work/full" --probe "$work/probe"
python3 Online/compat.py "$work/full" "$work/probe" "$work/convert"
python3 Online/verify.py "$work/full" 84238
python3 Online/treecheck.py "$work/full"
```

pack 校验源文件散列并调用客户端解析器。compat 只为无法直接读取的文件生成播放副本，先清理封装和尾部数据，必要时再通过 AudioToolbox 转存。无法转换时中止。verify 检查类别、文件清单、SQLite 完整性、分包连续性和每个解压文件的散列。只发布通过检查的目录。

## 服务和更新

- 服务端用 Python 3.10 以上标准库。专用无登录用户及组 maojam 只读 /opt/maojam 下的 service.py、devices.sha256 和数据。安装 maojam.service 后由 systemd 管理，限流状态在 /var/lib/maojam。仅监听回环地址 18737。
- mansionmusic 的 scripts/nginx/mansionmusic.conf 维护 /maojam/ 反向代理。仅接受 HTTPS POST，代理覆盖 X-Real-IP。更新前备份配置并用 nginx -t 校验，保持原网站和 API 可用。
- 只传对应版本目录到新的私有目录，用 verify.py 在服务器复核。将 /opt/maojam/current 通过临时符号链接和同目录的 mv -Tf 切到新版本。保留上一版可回滚。曲库更新无需重启服务。服务代码变更后重启会令未使用的临时票据失效。
- 每个安装分发独立的 32 字节随机值，以 64 位小写十六进制文本保存为 .key，权限 0600。服务端 devices.sha256 每行一个该文本去掉换行后的 SHA-256 十六进制摘要。原子替换后下一次请求生效。遗失时撤销该行并签发新文件。授权文件可复制，应当像密码一样保管，不能随安装包分发。
- Mac 和 iPhone 都可在未授权状态下点「导入设备授权」。设备不联网时，从「我的歌曲」打开已有缓存。撤销授权不会抹除已保存的文件。

## 分层浏览

构建 8 通过 browse 的 `view=tree` 读取当前目录直属的子目录和曲目，`cat` 为 0、1、2 或 5，`folder` 为相对分类根的完整路径，例如 `欧美流行/Enya`。根目录使用空路径。接口把目录名当作数据库字段处理，不读取任意文件路径。目录与直属歌曲共用分页，`total` 表示当前层可浏览的条目数，`matches` 表示筛选后的整个子树歌曲数。默认 `view=songs` 保持旧版的平铺结果。

关键词、六位编号、时长和 BPM 可同时用于两种视图。目录过滤按完整路径段匹配。treecheck.py 在本地逐页遍历全部目录，检查计数、目录归属、混合层级、遗漏与重复。更新曲库时需要根据新索引复核总数和 smoke.py 的样本断言。

## HTTPS 检查

```sh
python3 Online/smoke.py "$work/pilot" "$testKeyA" "$testKeyB"
# 切换后重新检查，若复用测试授权，距上轮下载至少间隔 60 秒
python3 Online/smoke.py "$work/full" "$testKeyA" "$testKeyB"
```

测试覆盖未授权、分类、编号、关键词、速度过滤和分页。首批校验全部 10 份并验证第 13 次下载收到 429。全量版抽查每类首尾文件和兼容副本。使用完成后撤销两个测试授权。

浏览接口 /maojam/v1/browse 每页最多 30 条。下载接口 /maojam/v1/fetch 需要绑定授权和曲目的一次性票据，有效期 10 分钟。每份授权每分钟可下载 12 次，滚动 24 小时 180 次。同一 IP 分别为 36 次和 600 次。列表过期后刷新。以上措施限制自动抓取，无法阻止授权用户复制离线文件。
