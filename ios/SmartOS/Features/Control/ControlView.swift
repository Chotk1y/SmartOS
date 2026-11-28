import SwiftUI

struct ControlView: View {
    @EnvironmentObject private var ble: SmartOSBluetooth
    @State private var brightness: Double = 200

    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(spacing: 16) {
                    statusCard
                    remoteCard
                    brightnessCard
                    disconnectCard
                }
                .padding(16)
            }
            .background(SOSTheme.grouped)
            .navigationTitle("Control")
            .toolbar {
                ToolbarItem(placement: .topBarTrailing) {
                    Button("Refresh") { ble.requestStatus() }
                }
            }
            .onAppear { ble.requestStatus() }
        }
    }

    private var statusCard: some View {
        SOSCard {
            HStack {
                VStack(alignment: .leading, spacing: 6) {
                    Text(ble.peripheralName.isEmpty ? SOSUUID.deviceName : ble.peripheralName)
                        .font(.title3.weight(.semibold))
                    Text(ble.status.clockText)
                        .font(.system(.largeTitle, design: .rounded).weight(.medium).monospacedDigit())
                    HStack(spacing: 12) {
                        Label(ble.status.wifi ? ble.status.ssid : "Wi‑Fi off", systemImage: "wifi")
                        Label(ble.status.ble ? "Linked" : "—", systemImage: "antenna.radiowaves.left.and.right")
                    }
                    .font(.footnote)
                    .foregroundStyle(.secondary)
                    .lineLimit(1)
                }
                Spacer()
                Image(systemName: "rectangle.bottomthird.inset.filled")
                    .font(.largeTitle)
                    .foregroundStyle(.secondary)
            }
        }
    }

    private var remoteCard: some View {
        SOSCard {
            Text("Open on device")
                .font(.subheadline.weight(.semibold))
                .foregroundStyle(.secondary)
            LazyVGrid(columns: [GridItem(.flexible()), GridItem(.flexible()), GridItem(.flexible())], spacing: 10) {
                remoteButton("Home", "house.fill", "home")
                remoteButton("Music", "music.note", "music")
                remoteButton("Messages", "bubble.left.fill", "messages")
                remoteButton("Wi‑Fi", "wifi", "wifi")
                remoteButton("Phone", "phone.fill", "phone")
                remoteButton("Clock", "clock.fill", "clock")
            }
            .padding(.top, 8)
        }
    }

    private func remoteButton(_ title: String, _ icon: String, _ scr: String) -> some View {
        Button {
            ble.send(SOSCommand.screen(scr))
        } label: {
            VStack(spacing: 8) {
                Image(systemName: icon)
                    .font(.title3)
                Text(title)
                    .font(.caption)
            }
            .frame(maxWidth: .infinity)
            .padding(.vertical, 14)
            .background(Color.primary.opacity(0.06), in: RoundedRectangle(cornerRadius: 12, style: .continuous))
        }
        .buttonStyle(.plain)
    }

    private var brightnessCard: some View {
        SOSCard {
            Text("Brightness")
                .font(.subheadline.weight(.semibold))
                .foregroundStyle(.secondary)
            HStack {
                Image(systemName: "sun.min")
                Slider(value: $brightness, in: 40...255, step: 5) { editing in
                    if !editing {
                        ble.send(SOSCommand.bright(Int(brightness)))
                    }
                }
                Image(systemName: "sun.max")
            }
        }
    }

    private var disconnectCard: some View {
        Button(role: .destructive) {
            ble.disconnect()
        } label: {
            Text("Disconnect")
                .frame(maxWidth: .infinity)
                .padding(.vertical, 14)
        }
        .background(SOSTheme.card, in: RoundedRectangle(cornerRadius: SOSTheme.corner, style: .continuous))
    }
}
