import Foundation
import AVFoundation
import Combine
import MediaPlayer
import UniformTypeIdentifiers

@MainActor
final class MusicPlayer: NSObject, ObservableObject {
    @Published var library: [TrackItem] = []
    @Published var current: TrackItem?
    @Published var isPlaying = false
    @Published var elapsed: Double = 0
    @Published var duration: Double = 0
    @Published var routeLabel: String = "Speaker"

    private var player: AVAudioPlayer?
    private var tick: Timer?
    private weak var ble: SmartOSBluetooth?

    func attach(ble: SmartOSBluetooth) {
        self.ble = ble
    }

    func configureSession() throws {
        let session = AVAudioSession.sharedInstance()
        try session.setCategory(.playback, mode: .default, options: [.allowBluetoothA2DP, .allowAirPlay])
        try session.setActive(true)
        refreshRoute()
        NotificationCenter.default.addObserver(
            self,
            selector: #selector(routeChanged),
            name: AVAudioSession.routeChangeNotification,
            object: nil
        )
    }

    @objc private func routeChanged() {
        Task { @MainActor in refreshRoute() }
    }

    func refreshRoute() {
        let outputs = AVAudioSession.sharedInstance().currentRoute.outputs
        if let o = outputs.first {
            routeLabel = o.portName
        } else {
            routeLabel = "Speaker"
        }
    }

    func importFile(url: URL) {
        let accessed = url.startAccessingSecurityScopedResource()
        defer { if accessed { url.stopAccessingSecurityScopedResource() } }

        let docs = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
        let dest = docs.appendingPathComponent(url.lastPathComponent)
        try? FileManager.default.removeItem(at: dest)
        do {
            try FileManager.default.copyItem(at: url, to: dest)
            let title = dest.deletingPathExtension().lastPathComponent
            let track = TrackItem(id: UUID(), title: title, artist: "Library", url: dest)
            library.append(track)
            persistLibrary()
        } catch {
            // ignore duplicate/copy errors after remove
        }
    }

    func loadPersisted() {
        let docs = FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)[0]
        let files = (try? FileManager.default.contentsOfDirectory(at: docs, includingPropertiesForKeys: nil)) ?? []
        let audioExt = Set(["mp3", "m4a", "aac", "wav", "aiff", "caf", "flac"])
        library = files.compactMap { url in
            guard audioExt.contains(url.pathExtension.lowercased()) else { return nil }
            return TrackItem(id: UUID(), title: url.deletingPathExtension().lastPathComponent, artist: "Library", url: url)
        }
    }

    private func persistLibrary() {
        // Files already live in Documents; reload rebuilds list.
    }

    func play(_ track: TrackItem) {
        do {
            try configureSession()
            player = try AVAudioPlayer(contentsOf: track.url)
            player?.delegate = self
            player?.prepareToPlay()
            duration = player?.duration ?? 0
            elapsed = 0
            player?.play()
            current = track
            isPlaying = true
            startTick()
            updateNowPlayingInfo()
            syncDevice()
        } catch {
            isPlaying = false
        }
    }

    func toggle() {
        guard let player else { return }
        if player.isPlaying {
            player.pause()
            isPlaying = false
        } else {
            try? configureSession()
            player.play()
            isPlaying = true
            startTick()
        }
        updateNowPlayingInfo()
        syncDevice()
    }

    func stop() {
        player?.stop()
        isPlaying = false
        elapsed = 0
        stopTick()
        syncDevice()
    }

    func next() {
        guard let current, let idx = library.firstIndex(of: current) else { return }
        let next = library[(idx + 1) % max(library.count, 1)]
        play(next)
        ble?.send(SOSCommand.next())
    }

    func prev() {
        guard let current, let idx = library.firstIndex(of: current) else { return }
        let prev = library[(idx - 1 + library.count) % max(library.count, 1)]
        play(prev)
        ble?.send(SOSCommand.prev())
    }

    func seek(_ t: Double) {
        player?.currentTime = t
        elapsed = t
        updateNowPlayingInfo()
    }

    private func startTick() {
        stopTick()
        tick = Timer.scheduledTimer(withTimeInterval: 0.25, repeats: true) { [weak self] _ in
            Task { @MainActor in
                guard let self, let player = self.player else { return }
                self.elapsed = player.currentTime
                self.duration = player.duration
            }
        }
    }

    private func stopTick() {
        tick?.invalidate()
        tick = nil
    }

    private func syncDevice() {
        guard let current else { return }
        ble?.send(SOSCommand.nowPlaying(title: current.title, artist: current.artist, playing: isPlaying))
        ble?.send(isPlaying ? SOSCommand.play() : SOSCommand.pause())
    }

    private func updateNowPlayingInfo() {
        guard let current else { return }
        var info: [String: Any] = [
            MPMediaItemPropertyTitle: current.title,
            MPMediaItemPropertyArtist: current.artist,
            MPNowPlayingInfoPropertyElapsedPlaybackTime: elapsed,
            MPMediaItemPropertyPlaybackDuration: duration,
            MPNowPlayingInfoPropertyPlaybackRate: isPlaying ? 1.0 : 0.0
        ]
        MPNowPlayingInfoCenter.default().nowPlayingInfo = info
        setupRemoteCommands()
        _ = info
    }

    private func setupRemoteCommands() {
        let cc = MPRemoteCommandCenter.shared()
        cc.playCommand.isEnabled = true
        cc.pauseCommand.isEnabled = true
        cc.nextTrackCommand.isEnabled = true
        cc.previousTrackCommand.isEnabled = true
        cc.playCommand.addTarget { [weak self] _ in
            Task { @MainActor in if self?.isPlaying == false { self?.toggle() } }
            return .success
        }
        cc.pauseCommand.addTarget { [weak self] _ in
            Task { @MainActor in if self?.isPlaying == true { self?.toggle() } }
            return .success
        }
        cc.nextTrackCommand.addTarget { [weak self] _ in
            Task { @MainActor in self?.next() }
            return .success
        }
        cc.previousTrackCommand.addTarget { [weak self] _ in
            Task { @MainActor in self?.prev() }
            return .success
        }
    }
}

extension MusicPlayer: AVAudioPlayerDelegate {
    nonisolated func audioPlayerDidFinishPlaying(_ player: AVAudioPlayer, successfully flag: Bool) {
        Task { @MainActor in
            self.next()
        }
    }
}
