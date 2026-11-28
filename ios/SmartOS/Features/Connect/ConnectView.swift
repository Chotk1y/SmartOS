import SwiftUI
import CoreBluetooth

struct ConnectView: View {
    @EnvironmentObject private var ble: SmartOSBluetooth

    var body: some View {
        NavigationStack {
            List {
                Section {
                    HStack(spacing: 14) {
                        Image(systemName: "dot.radiowaves.left.and.right")
                            .font(.title2)
                            .frame(width: 44, height: 44)
                            .background(Color.accentColor.opacity(0.12), in: RoundedRectangle(cornerRadius: 10, style: .continuous))
                        VStack(alignment: .leading, spacing: 2) {
                            Text("SmartOS")
                                .font(.headline)
                            Text(ble.bluetoothOn ? "Ready to pair with your CYD" : "Turn on Bluetooth")
                                .font(.subheadline)
                                .foregroundStyle(.secondary)
                        }
                    }
                    .padding(.vertical, 4)
                }

                Section("Nearby") {
                    if ble.discovered.isEmpty {
                        Text(ble.isScanning ? "Searching…" : "No devices yet")
                            .foregroundStyle(.secondary)
                    } else {
                        ForEach(ble.discovered, id: \.identifier) { p in
                            Button {
                                ble.connect(p)
                            } label: {
                                HStack {
                                    VStack(alignment: .leading, spacing: 2) {
                                        Text(p.name ?? "ESP32")
                                            .foregroundStyle(.primary)
                                        Text(p.identifier.uuidString.prefix(8) + "…")
                                            .font(.caption.monospaced())
                                            .foregroundStyle(.secondary)
                                    }
                                    Spacer()
                                    if ble.isConnecting && ble.peripheralName == (p.name ?? "") {
                                        ProgressView()
                                    } else {
                                        Image(systemName: "chevron.right")
                                            .font(.footnote.weight(.semibold))
                                            .foregroundStyle(.tertiary)
                                    }
                                }
                            }
                        }
                    }
                }

                Section {
                    Button {
                        ble.startScan()
                    } label: {
                        Label(ble.isScanning ? "Scanning…" : "Scan for SmartOS‑CYD", systemImage: "arrow.clockwise")
                    }
                    .disabled(!ble.bluetoothOn || ble.isScanning)
                } footer: {
                    Text("Keep the CYD powered. Advertising name is SmartOS‑CYD.")
                }
            }
            .navigationTitle("Connect")
            .toolbar {
                ToolbarItem(placement: .topBarTrailing) {
                    Circle()
                        .fill(ble.bluetoothOn ? Color.green : Color.secondary)
                        .frame(width: 8, height: 8)
                }
            }
            .onAppear {
                if ble.bluetoothOn && ble.discovered.isEmpty {
                    ble.startScan()
                }
            }
        }
    }
}
