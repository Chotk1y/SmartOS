import SwiftUI

struct PhoneView: View {
    @EnvironmentObject private var ble: SmartOSBluetooth
    @State private var number = ""
    @State private var onCall = false

    private let keys = ["1","2","3","4","5","6","7","8","9","*","0","#"]

    var body: some View {
        NavigationStack {
            VStack(spacing: 20) {
                Text(number.isEmpty ? "Enter number" : number)
                    .font(.system(size: 34, weight: .light, design: .rounded))
                    .monospacedDigit()
                    .frame(maxWidth: .infinity)
                    .padding(.top, 12)
                    .minimumScaleFactor(0.5)
                    .lineLimit(1)

                LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 18), count: 3), spacing: 18) {
                    ForEach(keys, id: \.self) { key in
                        Button {
                            if number.count < 18 { number.append(key) }
                        } label: {
                            Text(key)
                                .font(.title)
                                .frame(width: 76, height: 76)
                                .background(Color.primary.opacity(0.06), in: Circle())
                        }
                        .buttonStyle(.plain)
                    }
                }
                .padding(.horizontal, 28)

                HStack(spacing: 36) {
                    Button {
                        if !number.isEmpty { number.removeLast() }
                    } label: {
                        Image(systemName: "delete.left")
                            .font(.title2)
                            .frame(width: 64, height: 64)
                    }
                    .buttonStyle(.plain)
                    .disabled(number.isEmpty)

                    Button {
                        toggleCall()
                    } label: {
                        Image(systemName: onCall ? "phone.down.fill" : "phone.fill")
                            .font(.title)
                            .foregroundStyle(.white)
                            .frame(width: 72, height: 72)
                            .background(onCall ? Color.red : Color.green, in: Circle())
                    }
                    .buttonStyle(.plain)
                    .disabled(number.isEmpty && !onCall)

                    Color.clear.frame(width: 64, height: 64)
                }

                Text(onCall ? "Ringing on CYD — linked over BLE" : "Places a call event on the CYD and notifies your app session.")
                    .font(.footnote)
                    .foregroundStyle(.secondary)
                    .multilineTextAlignment(.center)
                    .padding(.horizontal, 24)

                Spacer()
            }
            .navigationTitle("Phone")
            .background(SOSTheme.grouped)
        }
    }

    private func toggleCall() {
        if onCall {
            ble.send(SOSCommand.hangup())
            onCall = false
        } else {
            ble.send(SOSCommand.call(number))
            ble.send(SOSCommand.screen("phone"))
            onCall = true
        }
    }
}
