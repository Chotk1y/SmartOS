import SwiftUI

struct RootView: View {
    @EnvironmentObject private var ble: SmartOSBluetooth

    var body: some View {
        Group {
            if ble.isConnected {
                MainTabView()
            } else {
                ConnectView()
            }
        }
        .animation(.easeInOut(duration: 0.25), value: ble.isConnected)
    }
}

struct MainTabView: View {
    var body: some View {
        TabView {
            ControlView()
                .tabItem { Label("Control", systemImage: "slider.horizontal.3") }
            MessagesView()
                .tabItem { Label("Messages", systemImage: "bubble.left.and.bubble.right") }
            MusicView()
                .tabItem { Label("Music", systemImage: "music.note.list") }
            PhoneView()
                .tabItem { Label("Phone", systemImage: "phone") }
            WiFiProvisionView()
                .tabItem { Label("Wi‑Fi", systemImage: "wifi") }
        }
        .tint(.primary)
    }
}
