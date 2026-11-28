import SwiftUI

struct SettingsView: View {
    @EnvironmentObject private var ble: SmartOSBluetooth

    var body: some View {
        NavigationStack {
            List {
                Section("Session") {
                    LabeledContent("Device", value: ble.peripheralName)
                    LabeledContent("Service", value: "SmartOS GATT")
                }
                Section("Event log") {
                    ForEach(ble.log.suffix(40).reversed(), id: \.self) { line in
                        Text(line)
                            .font(.caption.monospaced())
                            .foregroundStyle(.secondary)
                    }
                }
            }
            .navigationTitle("Diagnostics")
        }
    }
}
