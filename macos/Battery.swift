import Foundation

struct Reading: Identifiable, Codable, Equatable {
    let id: String
    let name: String
    let source: String
    let percent: Int
    let charging: Bool
    let estimated: Bool
    var left: Int?
    var right: Int?
    var box: Int?
    var chargingParts: Int?
    var hasParts: Bool { left != nil || right != nil || box != nil }
    var label: String { (estimated ? "~" : "") + String(percent) + "%" }

    var priority: Int {
        if hasParts { return 6 }
        switch source {
        case "HID++ 2", "Razer": return 5
        case "HID++ 1", "BLE": return 4
        case "IOKit", "HID": return 3
        case "Bluetooth": return 2
        default: return 1
        }
    }

    static func merge(_ readings: [Reading]) -> [Reading] {
        var result = [String: Reading]()
        for row in readings where (0...100).contains(row.percent) && !row.id.isEmpty {
            if let old = result[row.id], old.priority > row.priority ||
                (old.priority == row.priority && old.percent <= row.percent) { continue }
            result[row.id] = row
        }
        return result.values.sorted {
            $0.name == $1.name ? $0.id < $1.id :
                $0.name.localizedStandardCompare($1.name) == .orderedAscending
        }
    }

    static func bluetooth(_ json: Data) -> [Reading] {
        guard let root = try? JSONSerialization.jsonObject(with: json) as? [String: Any],
              let adapters = root["SPBluetoothDataType"] as? [[String: Any]] else { return [] }
        var rows = [Reading]()
        for adapter in adapters {
            guard let connected = adapter["device_connected"] as? [[String: [String: Any]]] else { continue }
            for entry in connected {
                for (name, fields) in entry {
                    guard let address = fields["device_address"] as? String else { continue }
                    let mac = address.lowercased().filter { $0 != ":" && $0 != "-" }
                    guard mac.count == 12, mac.allSatisfy(\.isHexDigit), mac != "000000000000" else { continue }
                    func pct(_ part: String) -> Int? {
                        guard let value = fields["device_batteryLevel" + part] else { return nil }
                        let digits = String(describing: value).trimmingCharacters(in:
                            CharacterSet.whitespaces.union(CharacterSet(charactersIn: "%")))
                        guard let n = Int(digits), (0...100).contains(n) else { return nil }
                        return n
                    }
                    let l = pct("Left"), r = pct("Right"), c = pct("Case")
                    guard let battery = [l,r].compactMap({ $0 }).min() ?? pct("Main") ?? c else { continue }
                    rows.append(Reading(id: "bt:" + mac, name: name, source: "Bluetooth",
                        percent: battery, charging: false, estimated: false, left: l, right: r, box: c))
                }
            }
        }
        return rows
    }

    static func airPods(_ data: Data, connected: Set<UUID>, identifier: UUID, name: String) -> Reading? {
        guard connected.contains(identifier), data.starts(with: [0x4c, 0x00]) else { return nil }
        var adv = octans_ble_apple_adv_t()
        let bytes = Array(data.dropFirst(2))
        guard octans_ble_parse_apple(bytes, bytes.count, &adv) == 1, VPKnownAirPods(adv.model) else { return nil }
        func part(_ value: Int8) -> Int? { value < 0 ? nil : Int(value) }
        let l = part(adv.left), r = part(adv.right), c = part(adv.box)
        let active = [adv.left_charging == 0 ? l : nil, adv.right_charging == 0 ? r : nil]
            .compactMap { $0 }.min()
        let charges = Int(adv.left_charging) | Int(adv.right_charging) << 1 | Int(adv.box_charging) << 2
        guard let battery = active ?? [l,r].compactMap({ $0 }).min() ?? c else { return nil }
        return Reading(id: "ble:" + identifier.uuidString, name: name, source: "AirPods",
            percent: battery, charging: active == nil && charges != 0, estimated: true,
            left: adv.single == 1 ? nil : l, right: r, box: c, chargingParts: charges)
    }
}

struct AlertState {
    private var sent = Set<String>()

    mutating func evaluate(_ rows: [Reading], threshold: Int) -> [Reading] {
        var warnings = [Reading]()
        for row in rows {
            if row.charging || row.percent >= threshold + 5 { sent.remove(row.id) }
            else if row.percent <= threshold && sent.insert(row.id).inserted { warnings.append(row) }
        }
        return warnings
    }
}

enum LocalSources {
    // These fixed, local readers are the only subprocesses. Do not pass device
    // names to a shell, create diagnostic files or preserve the profiler dump.
    private static func run(_ url: URL, _ args: [String], timeout: Double) -> Data? {
        let job = Process()
        let output = Pipe()
        job.executableURL = url
        job.arguments = args
        job.standardOutput = output
        job.standardError = FileHandle.nullDevice
        do { try job.run() } catch { return nil }
        let deadline = DispatchWorkItem {
            guard job.isRunning else { return }
            job.terminate()
        }
        DispatchQueue.global().asyncAfter(deadline: .now() + timeout, execute: deadline)
        defer { deadline.cancel() }
        let data = output.fileHandleForReading.readDataToEndOfFile()
        job.waitUntilExit()
        return job.terminationStatus == 0 ? data : nil
    }

    static func read(active: Bool) -> (rows: [Reading], failed: Bool) {
        let profiler = URL(fileURLWithPath: "/usr/sbin/system_profiler")
        let info = run(profiler, ["SPBluetoothDataType", "-json", "-timeout", "5"], timeout: 8)
        let bt = info.map(Reading.bluetooth) ?? []
        guard let own = Bundle.main.executableURL,
              let data = run(own, [active ? "--hid" : "--cached-hid"], timeout: 7),
              let hid = try? JSONDecoder().decode([Reading].self, from: data) else { return (bt, true) }
        return (bt + hid, info == nil)
    }
}
