import AppKit
import SwiftUI

final class AppDelegate: NSObject, NSApplicationDelegate {
    private let smoke = CommandLine.arguments.contains("--smoke")
    let monitor = Monitor(testing: CommandLine.arguments.contains("--smoke"))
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
        if smoke {
            print("Status item created")
            fflush(stdout)
            // The signed bundle exercises its real status item and popover without TCC prompts.
            DispatchQueue.main.async {
                self.toggle()
                print("Popover requested")
                fflush(stdout)
            }
            DispatchQueue.main.asyncAfter(deadline: .now() + 1) {
                guard self.item.button != nil, self.popover.isShown else { exit(1) }
                self.popover.performClose(nil)
                print("Menu bar launch, show and close passed")
                NSApp.terminate(nil)
            }
            return
        }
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
            if #available(macOS 14, *) { NSApp.activate() }
            else { NSApp.activate(ignoringOtherApps: true) }
            popover.show(relativeTo: button.bounds, of: button, preferredEdge: .minY)
            popover.contentViewController?.view.window?.makeKey()
        }
    }

    func applicationWillTerminate(_ notification: Notification) {
        monitor.sleep()
    }
}

@main
@MainActor
struct VoltPerch {
    static func main() throws {
        if CommandLine.arguments.count == 2, ["--hid", "--cached-hid"].contains(CommandLine.arguments[1]) {
            let rows = VPReadHID(CommandLine.arguments[1] == "--hid")
            let data = try JSONSerialization.data(withJSONObject: rows)
            FileHandle.standardOutput.write(data)
            return
        }

        #if TESTING
        if CommandLine.arguments.contains("--verify-hid") {
            let raw = FileHandle.standardInput.readDataToEndOfFile()
            let rows = try JSONDecoder().decode([Reading].self, from: raw)
            guard rows.allSatisfy({ (0...100).contains($0.percent) }) else { exit(1) }
            print("Passive HID JSON passed")
            return
        }
        #endif
        if CommandLine.arguments.contains("--smoke") { alarm(20) }
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        #if TESTING
        app.applicationIconImage = NSImage(contentsOfFile: "build/mac/VoltPerch.app/Contents/Resources/VoltPerch.icns")
        try runTests()
        #else
        let delegate = AppDelegate()
        app.delegate = delegate
        withExtendedLifetime(delegate) { app.run() }
        #endif
    }
}
