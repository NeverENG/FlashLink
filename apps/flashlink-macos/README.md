# FlashLink macOS 控制端

## 局域网试用

打开 `.artifacts/FlashLink.app`，允许访问本地网络，从设备列表点击「连接」。首次连接时，对照 Mac 和 Windows 上的验证码，在 Windows 批准。配对成功后，内置 Moonlight 会打开 `Desktop` 窗口。关闭播放器即可结束本次连接，再次点击「连接」可复用配对。

## 串流声音

每次打开客户端时默认使用「兼容模式」。串流使用立体声，切换窗口后继续播放。切换采集模式需要断开并重新连接。

- **兼容模式**沿用 Moonlight 的默认采集请求。
- **仅 Mac** 在启动或恢复桌面前，使用已配对的客户端证书，通过 TCP B−8 向 Windows 请求桌面混音。客户端核对主机证书指纹，收到静音确认后才启动串流。若主机拒绝，请检查其他会话或切回兼容模式。**正常结束后 Windows 播放设备仍会保持静音**，需要在 Windows 手动解除。
- **允许两端播放**请求保留主机播放，不主动解除 Windows 静音。主机可能外放。

验收时先在 Windows 连续播放一段人声，再用「仅 Mac」连接。检查 Mac 能否听到、Windows 是否静音、切换窗口时声音是否继续。关闭播放器后查看主窗口提示，区分无音频包、已收包但未检测到明显信号、解码信号超过 −60 dBFS 三种情况。检测只记录首次超过阈值的事件，无法确认扬声器实际发声。再连接一次检查恢复会话。

## 开发与打包

SwiftUI 和核心测试需要 macOS 13+ 与 Swift 5.9+。完整的 `.app` 随 Qt 构建环境确定最低系统版本。本机用 Homebrew Qt 6.12.1 生成的 Apple Silicon 构建要求 macOS 14.4+。

```sh
brew install qtbase qtdeclarative qtshadertools qtsvg qttools
swift run FlashLinkMacCoreTests
./package-app.sh
# 需要 Python 3、pkg-config、OpenSSL 和上述构建下载的源码
python3 Tests/audio-control.py
open .artifacts/FlashLink.app
```

`package-app.sh` 按需调用 `build-moonlight.sh`，从固定的 Moonlight Qt 提交构建播放器，校验预编译依赖的 SHA-256，并应用局域网适配补丁。下载和构建缓存位于 `.moonlight/`。应用和内置播放器使用本地 ad-hoc 签名。

Swift 经 TCP `B−8` 核对主机 TLS 证书并提交 `FLASHLINK_PAIR/1` 授权请求。Moonlight 使用相同 token 作为 GameStream 配对名的一部分，并核对 GameStream 主机证书的 SHA-256 指纹。客户端证书与配对记录保存在 `~/Library/Application Support/FlashLink/Moonlight/`，供配对与后续串流共用。

## 验收状态

本机验证已覆盖 UDP 发现、TLS 授权与指纹不匹配、内置播放器 GameStream 配对、认证后的 `Desktop` 启动请求，以及主机撤销后重新发起配对。真实 Windows 与 Mac 之间的画面、声音、键鼠和断线后的连接仍待验收。
