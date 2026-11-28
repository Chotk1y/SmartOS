import SwiftUI
import UniformTypeIdentifiers

struct MusicView: View {
    @EnvironmentObject private var music: MusicPlayer
    @EnvironmentObject private var ble: SmartOSBluetooth
    @State private var importer = false
    @State private var brightnessLocal: Double = 200

    var body: some View {
        NavigationStack {
            List {
                Section {
                    VStack(alignment: .leading, spacing: 14) {
                        HStack(alignment: .top) {
                            RoundedRectangle(cornerRadius: 12, style: .continuous)
                                .fill(Color.primary.opacity(0.08))
                                .frame(width: 72, height: 72)
                                .overlay {
                                    Image(systemName: "music.note")
                                        .font(.title)
                                        .foregroundStyle(.secondary)
                                }

                            VStack(alignment: .leading, spacing: 4) {
                                Text(music.current?.title ?? "Nothing playing")
                                    .font(.headline)
                                    .lineLimit(2)
                                Text(music.current?.artist ?? "Import audio to your library")
                                    .font(.subheadline)
                                    .foregroundStyle(.secondary)
                                Label(music.routeLabel, systemImage: routeIcon)
                                    .font(.caption)
                                    .foregroundStyle(.secondary)
                                    .padding(.top, 2)
                            }
                            Spacer(minLength: 0)
                        }

                        Slider(
                            value: Binding(
                                get: { music.elapsed },
                                set: { music.seek($0) }
                            ),
                            in: 0...(max(music.duration, 0.1))
                        )

                        HStack {
                            Text(format(music.elapsed)).font(.caption.monospacedDigit()).foregroundStyle(.secondary)
                            Spacer()
                            Text(format(music.duration)).font(.caption.monospacedDigit()).foregroundStyle(.secondary)
                        }

                        HStack {
                            Spacer()
                            Button { music.prev(); ble.send(SOSCommand.prev()) } label: {
                                Image(systemName: "backward.fill").font(.title2)
                            }
                            .buttonStyle(.plain)
                            Button { music.toggle() } label: {
                                Image(systemName: music.isPlaying ? "pause.circle.fill" : "play.circle.fill")
                                    .font(.system(size: 54))
                            }
                            .buttonStyle(.plain)
                            .padding(.horizontal, 18)
                            Button { music.next() } label: {
                                Image(systemName: "forward.fill").font(.title2)
                            }
                            .buttonStyle(.plain)
                            Spacer()
                        }
                        .padding(.top, 4)

                        Text("Audio plays on this iPhone — including AirPods when connected in Control Center. The CYD mirrors now‑playing over BLE.")
                            .font(.footnote)
                            .foregroundStyle(.secondary)
                    }
                    .padding(.vertical, 6)
                }

                Section("Library") {
                    if music.library.isEmpty {
                        Text("No files yet. Import MP3 / M4A / WAV from Files.")
                            .foregroundStyle(.secondary)
                    } else {
                        ForEach(music.library) { track in
                            Button {
                                music.play(track)
                            } label: {
                                HStack {
                                    VStack(alignment: .leading, spacing: 2) {
                                        Text(track.title).foregroundStyle(.primary)
                                        Text(track.artist).font(.caption).foregroundStyle(.secondary)
                                    }
                                    Spacer()
                                    if music.current?.id == track.id {
                                        Image(systemName: "speaker.wave.2.fill")
                                            .foregroundStyle(.secondary)
                                    }
                                }
                            }
                        }
                        .onDelete { idx in
                            // Files remain; simple UI remove
                            music.library.remove(atOffsets: idx)
                        }
                    }
                }
            }
            .navigationTitle("Music")
            .toolbar {
                ToolbarItem(placement: .topBarTrailing) {
                    Button { importer = true } label: {
                        Image(systemName: "plus")
                    }
                }
            }
            .fileImporter(
                isPresented: $importer,
                allowedContentTypes: [
                    .audio,
                    .mpeg4Audio,
                    .wav,
                    UTType(filenameExtension: "mp3") ?? .audio,
                    UTType(filenameExtension: "m4a") ?? .audio,
                    UTType(filenameExtension: "aac") ?? .audio
                ],
                allowsMultipleSelection: true
            ) { result in
                if case .success(let urls) = result {
                    urls.forEach { music.importFile(url: $0) }
                }
            }
        }
    }

    private var routeIcon: String {
        let r = music.routeLabel.lowercased()
        if r.contains("airpod") { return "airpodspro" }
        if r.contains("bluetooth") || r.contains("head") { return "headphones" }
        return "speaker.wave.2"
    }

    private func format(_ t: Double) -> String {
        let s = Int(t)
        return String(format: "%d:%02d", s / 60, s % 60)
    }
}
