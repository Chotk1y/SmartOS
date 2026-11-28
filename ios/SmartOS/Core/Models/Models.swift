import Foundation

struct DeviceStatus: Equatable {
    var name: String = SOSUUID.deviceName
    var wifi: Bool = false
    var ssid: String = ""
    var ble: Bool = false
    var battery: Int = 100
    var hour: Int = 0
    var minute: Int = 0
    var screen: Int = 0

    static func parse(_ json: String) -> DeviceStatus? {
        guard let data = json.data(using: .utf8),
              let obj = try? JSONSerialization.jsonObject(with: data) as? [String: Any] else { return nil }
        var s = DeviceStatus()
        s.name = obj["name"] as? String ?? s.name
        s.wifi = obj["wifi"] as? Bool ?? false
        s.ssid = obj["ssid"] as? String ?? ""
        s.ble = obj["ble"] as? Bool ?? false
        s.battery = obj["bat"] as? Int ?? 100
        s.hour = obj["h"] as? Int ?? 0
        s.minute = obj["m"] as? Int ?? 0
        s.screen = obj["scr"] as? Int ?? 0
        return s
    }

    var clockText: String {
        String(format: "%02d:%02d", hour, minute)
    }
}

struct ChatMessage: Identifiable, Equatable {
    let id = UUID()
    let text: String
    let fromDevice: Bool
    let date: Date
}

struct WiFiNetwork: Identifiable, Equatable {
    var id: String { ssid }
    let ssid: String
    let rssi: Int

    var bars: Int {
        if rssi >= -55 { return 3 }
        if rssi >= -70 { return 2 }
        return 1
    }
}

struct TrackItem: Identifiable, Equatable {
    let id: UUID
    var title: String
    var artist: String
    var url: URL
}
