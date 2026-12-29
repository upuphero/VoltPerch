import Foundation
import CoreBluetooth

// Only use system-connected peers. No discovery of unpaired GATT targets.
// Keep all CoreBluetooth state on the main queue.
final class BluetoothReader: NSObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    private let service = CBUUID(string: "180F")
    private let level = CBUUID(string: "2A19")
    private var manager: CBCentralManager?
    private var peers = [UUID: CBPeripheral]()
    private var values = [UUID: [ObjectIdentifier: (Int, Date)]]()
    private var reports = [UUID: (Reading, Date)]()
    private var candidates = [UUID: String]()
    private var timeouts = [UUID: DispatchWorkItem]()
    private var retryAfter = [UUID: Date]()
    private var scanEnd: DispatchWorkItem?
    private var enabled = false
    private var interval: TimeInterval = 60
    var update: ([Reading], Bool) -> Void = { _,_ in }

    func refresh(active: Bool, seconds: Int) {
        enabled = active
        interval = Double(seconds)
        guard active else { stop(); return }
        if manager == nil {
            manager = CBCentralManager(delegate: self, queue: .main,
                options: [CBCentralManagerOptionShowPowerAlertKey: false])
        } else if manager?.state == .poweredOn { poll() }
        else { publish() }
    }

    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        if central.state == .poweredOn && enabled { poll() }
        else { stop() }
    }

    private func stop() {
        scanEnd?.cancel()
        if manager?.isScanning == true { manager?.stopScan() }
        for peer in Array(peers.values) { discard(peer) }
        reports.removeAll()
        candidates.removeAll()
        publish()
    }

    private func discard(_ p: CBPeripheral) {
        timeouts.removeValue(forKey: p.identifier)?.cancel()
        peers.removeValue(forKey: p.identifier)
        values.removeValue(forKey: p.identifier)
        reports.removeValue(forKey: p.identifier)
        p.delegate = nil
        if manager?.state == .poweredOn && p.state != .disconnected { manager?.cancelPeripheralConnection(p) }
    }

    private func poll() {
        guard let central = manager, enabled else { return }
        let online = central.retrieveConnectedPeripherals(withServices: [service])
        let ids = Set(online.map(\.identifier))
        for peer in Array(peers.values) where !ids.contains(peer.identifier) { discard(peer) }
        retryAfter = retryAfter.filter { $0.value > Date() }
        for peer in online {
            let key = peer.identifier
            guard retryAfter[key] == nil, timeouts[key] == nil else { continue }
            peers[key] = peer
            peer.delegate = self
            let timeout = DispatchWorkItem { [weak self, weak peer] in
                guard let self, let peer, self.peers[key] === peer else { return }
                self.retryAfter[key] = Date().addingTimeInterval(60)
                self.discard(peer)
                self.publish()
            }
            timeouts[key] = timeout
            DispatchQueue.main.asyncAfter(deadline: .now() + 8, execute: timeout)
            if peer.state == .connected { discover(peer) }
            else { central.connect(peer, options: nil) }
        }

        // Require an exact CoreBluetooth identifier, never just proximity or a name.
        candidates.removeAll()
        for p in central.retrieveConnectedPeripherals(withServices: [service, CBUUID(string: "1800")]) {
            if let name = p.name, name.localizedCaseInsensitiveContains("AirPods") {
                candidates[p.identifier] = name
            }
        }
        scanEnd?.cancel()
        if central.isScanning { central.stopScan() }
        if !candidates.isEmpty {
            central.scanForPeripherals(withServices: nil, options: nil)
            let end = DispatchWorkItem { [weak self] in self?.manager?.stopScan() }
            scanEnd = end
            DispatchQueue.main.asyncAfter(deadline: .now() + 4, execute: end)
        }
        publish()
    }

    func centralManager(_ central: CBCentralManager, didDiscover peripheral: CBPeripheral,
                        advertisementData: [String: Any], rssi RSSI: NSNumber) {
        let id = peripheral.identifier
        guard enabled, let name = candidates[id],
              let data = advertisementData[CBAdvertisementDataManufacturerDataKey] as? Data,
              let row = Reading.airPods(data, connected: Set(candidates.keys), identifier: id, name: name)
        else { return }
        reports[id] = (row, Date())
        publish()
    }

    func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        guard enabled, peers[peripheral.identifier] === peripheral else {
            central.cancelPeripheralConnection(peripheral)
            return
        }
        discover(peripheral)
    }

    func centralManager(_ central: CBCentralManager, didFailToConnect peripheral: CBPeripheral,
                        error: Error?) {
        retryAfter[peripheral.identifier] = Date().addingTimeInterval(60)
        discard(peripheral)
        publish()
    }

    func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral,
                        error: Error?) {
        discard(peripheral)
        publish()
    }

    private func discover(_ p: CBPeripheral) {
        if p.services?.contains(where: { $0.uuid == service }) == true {
            peripheral(p, didDiscoverServices: nil)
        } else { p.discoverServices([service]) }
    }

    func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        guard enabled, error == nil else { return }
        for s in peripheral.services ?? [] where s.uuid == service {
            if s.characteristics?.contains(where: { $0.uuid == level }) == true {
                self.peripheral(peripheral, didDiscoverCharacteristicsFor: s, error: nil)
            } else { peripheral.discoverCharacteristics([level], for: s) }
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService,
                    error: Error?) {
        guard enabled, error == nil else { return }
        for c in service.characteristics ?? [] where c.uuid == level {
            if !c.isNotifying && (c.properties.contains(.notify) || c.properties.contains(.indicate)) {
                peripheral.setNotifyValue(true, for: c)
            }
            if c.properties.contains(.read) { peripheral.readValue(for: c) }
            else if c.isNotifying { timeouts.removeValue(forKey: peripheral.identifier)?.cancel() }
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didUpdateNotificationStateFor characteristic: CBCharacteristic,
                    error: Error?) {
        if error == nil && characteristic.isNotifying && !characteristic.properties.contains(.read) {
            timeouts.removeValue(forKey: peripheral.identifier)?.cancel()
        }
    }

    func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor c: CBCharacteristic, error: Error?) {
        let id = peripheral.identifier
        guard enabled, peers[id] === peripheral, error == nil, c.uuid == level,
              let bytes = c.value, bytes.count == 1, let n = bytes.first, n <= 100 else { return }
        timeouts.removeValue(forKey: id)?.cancel()
        values[id, default: [:]][ObjectIdentifier(c)] = (Int(n), Date())
        publish()
    }

    private func publish() {
        var rows = [Reading]()
        let now = Date()
        for (id, peer) in peers where peer.state == .connected {
            let levels = values[id]?.values.filter { now.timeIntervalSince($0.1) < interval * 2 }.map(\.0)
            if let pct = levels?.min() {
                rows.append(Reading(id: "ble:" + id.uuidString, name: peer.name ?? "Bluetooth LE",
                                    source: "BLE", percent: pct, charging: false, estimated: false))
            }
        }
        reports = reports.filter { candidates[$0.key] != nil && now.timeIntervalSince($0.value.1) < interval }
        rows += reports.values.map(\.0)
        update(rows, enabled && manager?.state == .unauthorized)
    }
}
