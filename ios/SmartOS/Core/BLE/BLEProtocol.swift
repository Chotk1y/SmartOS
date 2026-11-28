import Foundation
import CoreBluetooth

enum SOSUUID {
    static let service = CBUUID(string: "A1B20001-C0DE-4F00-9A11-534D4152544F")
    static let rx      = CBUUID(string: "A1B20002-C0DE-4F00-9A11-534D4152544F")
    static let tx      = CBUUID(string: "A1B20003-C0DE-4F00-9A11-534D4152544F")
    static let info    = CBUUID(string: "A1B20004-C0DE-4F00-9A11-534D4152544F")
    static let deviceName = "SmartOS-CYD"
}

enum SOSCommand {
    static func play() -> String { "CMD:PLAY" }
    static func pause() -> String { "CMD:PAUSE" }
    static func stop() -> String { "CMD:STOP" }
    static func next() -> String { "CMD:NEXT" }
    static func prev() -> String { "CMD:PREV" }
    static func home() -> String { "CMD:HOME" }
    static func status() -> String { "CMD:STATUS" }
    static func bright(_ v: Int) -> String { "CMD:BRIGHT:\(v)" }
    static func volume(_ v: Int) -> String { "CMD:VOLUME:\(v)" }
    static func screen(_ name: String) -> String { "CMD:SCR:\(name)" }
    static func nowPlaying(title: String, artist: String, playing: Bool) -> String {
        "CMD:NOWPLAYING:\(title)|\(artist)|\(playing ? 1 : 0)"
    }
    static func wifi(ssid: String, password: String) -> String { "WIFI:\(ssid)|\(password)" }
    static func wifiScan() -> String { "WIFI:SCAN" }
    static func wifiClear() -> String { "WIFI:CLEAR" }
    static func call(_ number: String) -> String { "CALL:\(number)" }
    static func hangup() -> String { "HANGUP" }
}
