import Foundation
import CoreBluetooth
import Combine

@MainActor
final class SmartOSBluetooth: NSObject, ObservableObject {
    @Published var bluetoothOn = false
    @Published var isScanning = false
    @Published var isConnecting = false
    @Published var isConnected = false
    @Published var peripheralName: String = ""
    @Published var discovered: [CBPeripheral] = []
    @Published var status = DeviceStatus()
    @Published var messages: [ChatMessage] = []
    @Published var networks: [WiFiNetwork] = []
    @Published var lastEvent: String = ""
    @Published var log: [String] = []

    private var central: CBCentralManager!
    private var peripheral: CBPeripheral?
    private var rx: CBCharacteristic?
    private var tx: CBCharacteristic?
    private var info: CBCharacteristic?

    override init() {
        super.init()
        central = CBCentralManager(delegate: self, queue: .main)
    }

    func startScan() {
        discovered.removeAll()
        guard bluetoothOn else { return }
        isScanning = true
        central.scanForPeripherals(withServices: [SOSUUID.service], options: [
            CBCentralManagerScanOptionAllowDuplicatesKey: false
        ])
        // Also broad scan — some firmwares omit service in advertising
        DispatchQueue.main.asyncAfter(deadline: .now() + 1.2) { [weak self] in
            guard let self, self.isScanning else { return }
            self.central.scanForPeripherals(withServices: nil, options: nil)
        }
        append("Scanning for \(SOSUUID.deviceName)")
    }

    func stopScan() {
        isScanning = false
        central.stopScan()
    }

    func connect(_ p: CBPeripheral) {
        stopScan()
        isConnecting = true
        peripheral = p
        peripheralName = p.name ?? SOSUUID.deviceName
        central.connect(p, options: nil)
        append("Connecting \(peripheralName)")
    }

    func connectPreferred() {
        if let match = discovered.first(where: { ($0.name ?? "").contains("SmartOS") }) {
            connect(match)
        } else {
            startScan()
        }
    }

    func disconnect() {
        if let p = peripheral {
            central.cancelPeripheralConnection(p)
        }
        clearSession()
    }

    func send(_ text: String) {
        guard isConnected, let p = peripheral, let rx else {
            append("Send failed — not ready")
            return
        }
        guard let data = text.data(using: .utf8) else { return }
        let writeType: CBCharacteristicWriteType = rx.properties.contains(.writeWithoutResponse) ? .withoutResponse : .withResponse
        // Chunk to ~160 bytes for ESP32 BLE
        var offset = 0
        while offset < data.count {
            let end = min(offset + 160, data.count)
            p.writeValue(data.subdata(in: offset..<end), for: rx, type: writeType)
            offset = end
        }
        append("→ \(text)")
    }

    func sendMessage(_ text: String) {
        let trimmed = text.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !trimmed.isEmpty else { return }
        messages.append(ChatMessage(text: trimmed, fromDevice: false, date: .now))
        send(trimmed)
    }

    func requestStatus() { send(SOSCommand.status()) }
    func wifiScan() { send(SOSCommand.wifiScan()) }
    func provisionWiFi(ssid: String, password: String) {
        send(SOSCommand.wifi(ssid: ssid, password: password))
    }

    private func clearSession() {
        isConnected = false
        isConnecting = false
        rx = nil
        tx = nil
        info = nil
        peripheral = nil
        peripheralName = ""
    }

    private func append(_ line: String) {
        log.append(line)
        if log.count > 200 { log.removeFirst(log.count - 200) }
        lastEvent = line
    }

    private func handleNotify(_ raw: String) {
        append("← \(raw)")
        if raw.hasPrefix("STATUS:") {
            let json = String(raw.dropFirst(7))
            if let s = DeviceStatus.parse(json) {
                status = s
                status.ble = true
            }
        } else if raw.hasPrefix("MSG:") {
            messages.append(ChatMessage(text: String(raw.dropFirst(4)), fromDevice: true, date: .now))
        } else if raw.hasPrefix("WIFI_LIST:") {
            networks = parseWifiList(String(raw.dropFirst(10)))
        } else if raw.hasPrefix("EVT:WIFI_OK") {
            status.wifi = true
            requestStatus()
        } else if raw.hasPrefix("EVT:WIFI_FAIL") {
            status.wifi = false
        } else if raw.hasPrefix("ACK:Got") {
            // device received chat
        }
    }

    private func parseWifiList(_ body: String) -> [WiFiNetwork] {
        body.split(separator: ";").compactMap { part in
            let bits = part.split(separator: "|", maxSplits: 1).map(String.init)
            guard bits.count == 2, let rssi = Int(bits[1]), !bits[0].isEmpty else { return nil }
            return WiFiNetwork(ssid: bits[0], rssi: rssi)
        }
        .sorted { $0.rssi > $1.rssi }
    }
}

extension SmartOSBluetooth: CBCentralManagerDelegate {
    nonisolated func centralManagerDidUpdateState(_ central: CBCentralManager) {
        Task { @MainActor in
            bluetoothOn = central.state == .poweredOn
            if bluetoothOn {
                append("Bluetooth ready")
            } else {
                append("Bluetooth unavailable (\(central.state.rawValue))")
                stopScan()
                clearSession()
            }
        }
    }

    nonisolated func centralManager(_ central: CBCentralManager, didDiscover peripheral: CBPeripheral,
                                    advertisementData: [String: Any], rssi RSSI: NSNumber) {
        Task { @MainActor in
            let name = peripheral.name ?? (advertisementData[CBAdvertisementDataLocalNameKey] as? String)
            guard let name, name.contains("SmartOS") || name.contains("CYD") else {
                // Keep unnamed only if service uuid advertised
                if let services = advertisementData[CBAdvertisementDataServiceUUIDsKey] as? [CBUUID],
                   services.contains(SOSUUID.service) {
                    // ok
                } else {
                    return
                }
            }
            if !discovered.contains(where: { $0.identifier == peripheral.identifier }) {
                discovered.append(peripheral)
                append("Found \(name ?? peripheral.identifier.uuidString)")
            }
        }
    }

    nonisolated func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        Task { @MainActor in
            isConnecting = false
            isConnected = true
            status.ble = true
            peripheral.delegate = self
            peripheral.discoverServices([SOSUUID.service])
            append("Connected")
        }
    }

    nonisolated func centralManager(_ central: CBCentralManager, didFailToConnect peripheral: CBPeripheral, error: Error?) {
        Task { @MainActor in
            isConnecting = false
            append("Connect failed: \(error?.localizedDescription ?? "unknown")")
            clearSession()
        }
    }

    nonisolated func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral, error: Error?) {
        Task { @MainActor in
            append("Disconnected")
            status.ble = false
            clearSession()
        }
    }
}

extension SmartOSBluetooth: CBPeripheralDelegate {
    nonisolated func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        Task { @MainActor in
            guard let services = peripheral.services else { return }
            for service in services where service.uuid == SOSUUID.service {
                peripheral.discoverCharacteristics([SOSUUID.rx, SOSUUID.tx, SOSUUID.info], for: service)
            }
        }
    }

    nonisolated func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
        Task { @MainActor in
            guard let chars = service.characteristics else { return }
            for c in chars {
                if c.uuid == SOSUUID.rx { rx = c }
                if c.uuid == SOSUUID.tx {
                    tx = c
                    peripheral.setNotifyValue(true, for: c)
                }
                if c.uuid == SOSUUID.info {
                    info = c
                    peripheral.readValue(for: c)
                }
            }
            requestStatus()
            append("GATT ready")
        }
    }

    nonisolated func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic, error: Error?) {
        Task { @MainActor in
            guard let data = characteristic.value, let text = String(data: data, encoding: .utf8) else { return }
            if characteristic.uuid == SOSUUID.info {
                if let s = DeviceStatus.parse(text) {
                    status = s
                    status.ble = true
                }
            } else {
                handleNotify(text)
            }
        }
    }
}
