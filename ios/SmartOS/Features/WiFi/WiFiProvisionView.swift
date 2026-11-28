import SwiftUI

struct WiFiProvisionView: View {
    @EnvironmentObject private var ble: SmartOSBluetooth
    @State private var ssid = ""
    @State private var password = ""
    @State private var showPass = false
    @State private var busy = false

    var body: some View {
        NavigationStack {
            Form {
                Section {
                    LabeledContent("Device") {
                        Text(ble.status.wifi ? "Connected" : "Not connected")
                            .foregroundStyle(ble.status.wifi ? .green : .secondary)
                    }
                    if !ble.status.ssid.isEmpty {
                        LabeledContent("SSID") { Text(ble.status.ssid) }
                    }
                } header: {
                    Text("Status")
                }

                Section {
                    TextField("Network name", text: $ssid)
                        .textInputAutocapitalization(.never)
                        .autocorrectionDisabled()
                    HStack {
                        Group {
                            if showPass {
                                TextField("Password", text: $password)
                            } else {
                                SecureField("Password", text: $password)
                            }
                        }
                        .textInputAutocapitalization(.never)
                        .autocorrectionDisabled()
                        Button {
                            showPass.toggle()
                        } label: {
                            Image(systemName: showPass ? "eye.slash" : "eye")
                        }
                        .buttonStyle(.borderless)
                    }
                    Button {
                        busy = true
                        ble.provisionWiFi(ssid: ssid, password: password)
                        DispatchQueue.main.asyncAfter(deadline: .now() + 1.2) {
                            busy = false
                            ble.requestStatus()
                        }
                    } label: {
                        HStack {
                            Text("Send to CYD over Bluetooth")
                            if busy { Spacer(); ProgressView() }
                        }
                    }
                    .disabled(ssid.isEmpty || busy)
                } header: {
                    Text("Provision")
                } footer: {
                    Text("Credentials are written over BLE, stored in CYD flash, then used for Wi‑Fi + NTP time sync.")
                }

                Section {
                    Button("Scan near device") {
                        ble.wifiScan()
                    }
                    ForEach(ble.networks) { net in
                        Button {
                            ssid = net.ssid
                        } label: {
                            HStack {
                                Text(net.ssid).foregroundStyle(.primary)
                                Spacer()
                                signal(net.bars)
                                Text("\(net.rssi)")
                                    .font(.caption.monospacedDigit())
                                    .foregroundStyle(.secondary)
                            }
                        }
                    }
                } header: {
                    Text("Networks from CYD")
                }

                Section {
                    Button("Forget saved Wi‑Fi", role: .destructive) {
                        ble.send(SOSCommand.wifiClear())
                        ble.requestStatus()
                    }
                }
            }
            .navigationTitle("Wi‑Fi")
            .onAppear {
                if ssid.isEmpty, !ble.status.ssid.isEmpty {
                    ssid = ble.status.ssid
                }
            }
        }
    }

    private func signal(_ bars: Int) -> some View {
        HStack(spacing: 2) {
            ForEach(0..<3, id: \.self) { i in
                Capsule()
                    .fill(i < bars ? Color.primary : Color.secondary.opacity(0.25))
                    .frame(width: 3, height: CGFloat(6 + i * 4))
            }
        }
        .frame(width: 16)
    }
}
