import SwiftUI

@main
struct SmartOSApp: App {
    @StateObject private var ble = SmartOSBluetooth()
    @StateObject private var music = MusicPlayer()

    var body: some Scene {
        WindowGroup {
            RootView()
                .environmentObject(ble)
                .environmentObject(music)
                .onAppear {
                    music.attach(ble: ble)
                    music.loadPersisted()
                    try? music.configureSession()
                }
        }
    }
}
