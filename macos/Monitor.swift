import AppKit
import Combine
import GameController
import ServiceManagement
import UserNotifications

final class Monitor: ObservableObject {
    private let defaults: UserDefaults
    private let bluetooth = BluetoothReader()
    private var timer: Timer?
    private var alerts = AlertState()
    private var accessories = [Reading]()
    private var nearby = [Reading]()
    private var controllers = [Reading]()
    private var suspended = false
    private var generation = 0
    private var pending = false
    private var retry = 0
    private(set) var testing: Bool
    @Published private(set) var rows = [Reading]()
    @Published private(set) var busy = false
    @Published private(set) var updated: Date?
    @Published private(set) var unavailable = false
    @Published private(set) var denied = false
    @Published var startup = false
    @Published var problem = ""
    @Published var pins: [String] { didSet { save(pins, "pins"); statusChanged() } }
    @Published var aliases: [String: String] { didSet { save(aliases, "aliases") } }
    @Published var symbols: [String: String] { didSet { save(symbols, "symbols") } }
    @Published var language: String { didSet { save(language, "language") } }
    @Published var theme: String { didSet { save(theme, "theme"); statusChanged() } }
    @Published var alertsOn: Bool { didSet { save(alertsOn, "alerts") } }
    @Published var threshold: Int { didSet { save(threshold, "threshold"); alerts = AlertState() } }
    @Published var seconds: Int { didSet { save(seconds, "seconds"); schedule() } }
    @Published var passive: Bool {
        didSet {
            save(passive, "passive")
            generation += 1
            retry = 0
            if passive {
                bluetooth.refresh(active: false, seconds: seconds)
                accessories.removeAll { $0.source != "Bluetooth" && $0.source != "IOKit" }
                publish()
            }
            refresh()
        }
    }
    var statusChanged: () -> Void = {}

    init(testing: Bool = false) {
        self.testing = testing
        let d = testing ? UserDefaults(suiteName: "VoltPerch.tests." + UUID().uuidString)! : .standard
        defaults = d
        pins = d.stringArray(forKey: "pins") ?? []
        aliases = d.dictionary(forKey: "aliases") as? [String: String] ?? [:]
        symbols = d.dictionary(forKey: "symbols") as? [String: String] ?? [:]
        language = d.string(forKey: "language") ?? "system"
        theme = d.string(forKey: "theme") ?? "system"
        alertsOn = d.bool(forKey: "alerts")
        threshold = d.object(forKey: "threshold") as? Int ?? 20
        let interval = d.integer(forKey: "seconds")
        seconds = [15,30,60,120,300].contains(interval) ? interval : 60
        passive = d.bool(forKey: "passive")
    }

    func text(_ english: String, _ chinese: String) -> String {
        let zh = Locale.preferredLanguages.first?.hasPrefix("zh") == true
        return language == "zh" || (language == "system" && zh) ? chinese : english
    }

    private func save(_ value: Any, _ key: String) {
        if !testing { defaults.set(value, forKey: key) }
    }

    func displayName(_ row: Reading) -> String { aliases[row.id] ?? row.name }

    var status: String {
        let pinned = pins.compactMap { id in rows.first { $0.id == id } }
        let items = pinned.isEmpty ? rows.sorted { $0.percent < $1.percent }.prefix(1) : pinned.prefix(3)
        return items.map { $0.label + ($0.charging ? "⚡" : "") }.joined(separator: " · ")
    }

    func pin(_ id: String) {
        if pins.contains(id) { pins.removeAll { $0 == id } }
        else { pins = Array((pins + [id]).suffix(3)) }
    }

    func toggleAlerts(_ enabled: Bool) {
        if !enabled { alertsOn = false; return }
        guard !testing else { return }
        UNUserNotificationCenter.current().requestAuthorization(options: [.alert, .sound]) { ok, _ in
            DispatchQueue.main.async {
                self.alertsOn = ok
                self.problem = ok ? "" : self.text("Allow notifications in System Settings.", "请在系统设置中允许通知。")
                if ok { self.publish() }
            }
        }
    }

    func toggleLogin(_ enabled: Bool) {
        guard !testing else { return }
        do {
            if enabled { try SMAppService.mainApp.register() }
            else { try SMAppService.mainApp.unregister() }
            problem = SMAppService.mainApp.status == .requiresApproval ?
                text("Approve the login item in System Settings.", "请在系统设置中批准登录项。") : ""
        } catch {
            problem = text("Move VoltPerch to Applications and check Login Items.", "请将应用移到“应用程序”后检查登录项。")
        }
        startup = SMAppService.mainApp.status == .enabled
    }

    func start() {
        guard !testing else { return }
        startup = SMAppService.mainApp.status == .enabled
        bluetooth.update = { [weak self] rows, denied in
            self?.nearby = rows
            self?.denied = denied
            self?.publish()
        }
        let center = NSWorkspace.shared.notificationCenter
        center.addObserver(self, selector: #selector(sleep), name: NSWorkspace.willSleepNotification, object: nil)
        center.addObserver(self, selector: #selector(wake), name: NSWorkspace.didWakeNotification, object: nil)
        for name in [Notification.Name.GCControllerDidConnect, .GCControllerDidDisconnect] {
            NotificationCenter.default.addObserver(self, selector: #selector(controllerChanged), name: name, object: nil)
        }
        refresh()
    }

    @objc func sleep() {
        generation += 1
        suspended = true
        timer?.invalidate()
        bluetooth.refresh(active: false, seconds: seconds)
    }

    @objc private func wake() {
        suspended = false
        retry = 0
        refresh()
    }

    @objc private func controllerChanged() {
        DispatchQueue.main.async { [weak self] in self?.readControllers() }
    }

    private func readControllers() {
        guard !suspended else { return }
        controllers = GCController.controllers().compactMap { pad in
            guard let battery = pad.battery, (0...1).contains(battery.batteryLevel) else { return nil }
            // GameController does not expose a reliable cross-session hardware ID.
            let id = "pad:" + String(ObjectIdentifier(pad).hashValue)
            return Reading(id: id, name: pad.vendorName ?? text("Controller","手柄"), source: "GameController",
                percent: Int((battery.batteryLevel * 100).rounded()), charging: battery.batteryState == .charging,
                estimated: true)
        }
        publish()
    }

    private func schedule() {
        timer?.invalidate()
        guard !testing, !suspended else { return }
        let delay = min(300, max(15, seconds) * (1 << retry))
        timer = .scheduledTimer(withTimeInterval: Double(delay), repeats: false) { [weak self] _ in
            self?.refresh()
        }
        timer?.tolerance = min(3, Double(delay) / 10)
    }

    func refresh() {
        guard !testing, !suspended else { return }
        guard !busy else { pending = true; return }
        busy = true
        timer?.invalidate()
        readControllers()
        let active = !passive
        let scanGeneration = generation
        bluetooth.refresh(active: active, seconds: seconds)
        DispatchQueue.global(qos: .utility).async {
            let result = LocalSources.read(active: active)
            DispatchQueue.main.async {
                self.busy = false
                if self.generation == scanGeneration && !self.suspended {
                    self.accessories = result.rows
                    self.unavailable = result.failed
                    self.retry = result.failed ? min(3, self.retry + 1) : 0
                    self.updated = Date()
                    self.publish()
                }
                if self.pending { self.pending = false; self.refresh() }
                else { self.schedule() }
            }
        }
    }

    private func publish() {
        guard !suspended else { return }
        rows = Reading.merge(accessories + nearby + controllers)
        statusChanged()
        guard alertsOn && !testing else { return }
        for row in alerts.evaluate(rows, threshold: threshold) {
            let note = UNMutableNotificationContent()
            note.title = text("Low battery", "电量偏低")
            note.body = displayName(row) + " · " + row.label
            note.sound = .default
            UNUserNotificationCenter.current().add(UNNotificationRequest(
                identifier: UUID().uuidString, content: note, trigger: nil))
        }
    }

    #if TESTING
    func simulate(_ input: [Reading]) {
        accessories = input
        updated = Date()
        publish()
    }
    #endif
}
