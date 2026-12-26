import Foundation

public enum AudioDiagnostic: Equatable, Sendable {
    case noPackets, belowThreshold, signal, controlLost, preparationFailed

    public var message: String {
        switch self {
        case .noPackets: return "未收到音频包。请在 Windows 播放持续音频，并检查主机采集和网络。"
        case .belowThreshold: return "已收到音频包，未检测到明显声音。请检查 Windows 播放源或切换串流声音模式。"
        case .signal: return "Mac 已解码出声音信号。若仍无声，请检查 Mac 输出设备和音量。"
        case .controlLost: return "音频控制通信异常，请检查 Windows 静音状态。"
        case .preparationFailed: return "未确认 Windows 静音。请检查其他会话或改用兼容模式。"
        }
    }

    public static func parse(_ log: String) -> Self? {
        if log.contains("FlashLink audio heartbeat failed") || log.contains("FlashLink audio cleanup failed")
            || log.contains("FlashLink audio preparation expired") { return .controlLost }
        if log.contains("无法确认 Windows 静音") { return .preparationFailed }
        if log.contains("FlashLink decoded audio above -60 dBFS") { return .signal }
        if log.contains("Received first audio packet after") { return .belowThreshold }
        if log.contains("Audio stream has ") { return .noPackets }
        return nil
    }
}

extension MoonlightRuntime {
    // Moonlight names its portable logs by launch time, rounded down to seconds.
    // Keep raw logs (including launch URLs) out of the UI and saved preferences.
    public func audioDiagnostic(since start: Date) -> AudioDiagnostic? {
        let files = try? FileManager.default.contentsOfDirectory(atPath: configurationDirectory.path)
        let latest = files?.compactMap { name -> Int64? in
            guard name.hasPrefix("Moonlight-"), name.hasSuffix(".log"),
                  let timestamp = Int64(name.dropFirst(10).dropLast(4)),
                  timestamp >= Int64(start.timeIntervalSince1970) else { return nil }
            return timestamp
        }.max()
        guard let latest else { return nil }
        let url = configurationDirectory.appendingPathComponent("Moonlight-\(latest).log")
        guard let file = try? FileHandle(forReadingFrom: url) else { return nil }
        defer { try? file.close() }
        var result: AudioDiagnostic?
        var remainder = ""
        while let chunk = try? file.read(upToCount: 65536), !chunk.isEmpty {
            let text = remainder + String(decoding: chunk, as: UTF8.self)
            if let observed = AudioDiagnostic.parse(text) {
                if observed == .controlLost || observed == .preparationFailed { return observed }
                if observed == .signal || result == nil || result == .noPackets { result = observed }
            }
            remainder = String(text.suffix(80))
        }
        return result
    }
}
