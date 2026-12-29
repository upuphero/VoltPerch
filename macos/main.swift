import AppKit
import SwiftUI

final class AppDelegate: NSObject, NSApplicationDelegate {
    let monitor = Monitor()
    let popover = NSPopover()
    private var item: NSStatusItem!

    func applicationDidFinishLaunching(_ notification: Notification) {
        item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
        item.button?.target = self
        item.button?.action = #selector(toggle)
        item.button?.toolTip = "VoltPerch"
        popover.behavior = .transient
        popover.contentViewController = NSHostingController(rootView: Panel(model: monitor))
        monitor.statusChanged = { [weak self] in self?.update() }
        update()
        monitor.start()
        if !UserDefaults.standard.bool(forKey: "welcomed") {
            UserDefaults.standard.set(true, forKey: "welcomed")
            toggle()
        }
    }

    private func update() {
        let status = monitor.status
        item.button?.title = status.isEmpty ? "" : " " + status
        item.button?.font = NSFont.monospacedDigitSystemFont(ofSize: 12, weight: .medium)
        item.button?.image = NSImage(systemSymbolName: "bolt.batteryblock", accessibilityDescription: "VoltPerch")
            ?? NSImage(systemSymbolName: "battery.75", accessibilityDescription: "VoltPerch")
        item.button?.imagePosition = .imageLeading
        NSApp.appearance = monitor.theme == "dark" ? NSAppearance(named: .darkAqua) :
            monitor.theme == "light" ? NSAppearance(named: .aqua) : nil
    }

    @objc private func toggle() {
        guard let button = item.button else { return }
        if popover.isShown { popover.performClose(nil) }
        else {
            NSApp.activate(ignoringOtherApps: true)
            popover.show(relativeTo: button.bounds, of: button, preferredEdge: .minY)
            popover.contentViewController?.view.window?.makeKey()
        }
    }

    func applicationWillTerminate(_ notification: Notification) {
        monitor.sleep()
    }
}

if CommandLine.arguments.count == 2, ["--hid", "--cached-hid"].contains(CommandLine.arguments[1]) {
    let rows = VPReadHID(CommandLine.arguments[1] == "--hid")
    let data = try JSONSerialization.data(withJSONObject: rows)
    FileHandle.standardOutput.write(data)
    exit(0)
}

let app = NSApplication.shared
app.setActivationPolicy(.accessory)
#if TESTING
try runTests()
#else
let delegate = AppDelegate()
app.delegate = delegate
app.run()
#endif
