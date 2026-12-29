import AppKit
import SwiftUI

final class AppDelegate: NSObject, NSApplicationDelegate, NSPopoverDelegate {
    private let smoke = CommandLine.arguments.contains("--smoke")
    let monitor = Monitor(testing: CommandLine.arguments.contains("--smoke"))
    let popover = NSPopover()
    private var item: NSStatusItem!
    private var fallbackAnchor: NSPanel?
    private var verifiedOpen = false

    func applicationDidFinishLaunching(_ notification: Notification) {
        item = NSStatusBar.system.statusItem(withLength: NSStatusItem.variableLength)
        item.button?.target = self
        item.button?.action = #selector(toggle)
        item.button?.toolTip = "VoltPerch"
        popover.delegate = self
        popover.behavior = .transient
        popover.animates = !smoke
        let host = NSHostingController(rootView: Panel(model: monitor))
        host.sizingOptions = []
        host.view.frame = NSRect(x: 0, y: 0, width: 372, height: 486)
        popover.contentViewController = host
        popover.contentSize = host.view.frame.size
        monitor.statusChanged = { [weak self] in self?.update() }
        update()
        if !smoke { monitor.start() }
        if smoke || !UserDefaults.standard.bool(forKey: "welcomed") {
            // The menu bar may not have attached the button during didFinishLaunching.
            DispatchQueue.main.asyncAfter(deadline: .now() + 0.5) {
                if !self.popover.isShown { self.toggle() }
            }
        }
    }

    func popoverDidShow(_ notification: Notification) {
        if !smoke {
            UserDefaults.standard.set(true, forKey: "welcomed")
            return
        }
        guard item.button != nil, popover.isShown else { exit(2) }
        verifiedOpen = true
        print("Status item and popover opened")
        fflush(stdout)
        DispatchQueue.main.async { self.popover.performClose(nil) }
    }

    func popoverDidClose(_ notification: Notification) {
        fallbackAnchor?.orderOut(nil)
        fallbackAnchor = nil
        if smoke && verifiedOpen {
            DispatchQueue.main.async {
                guard !self.popover.isShown else { exit(3) }
                print("Menu bar launch, show and close passed")
                fflush(stdout)
                NSApp.terminate(nil)
            }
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
        if popover.isShown { popover.performClose(nil); return }
        if #available(macOS 14, *) { NSApp.activate() }
        else { NSApp.activate(ignoringOtherApps: true) }
        if button.window != nil && !button.bounds.isEmpty {
            if smoke { print("Presenting from status button"); fflush(stdout) }
            popover.show(relativeTo: button.bounds, of: button, preferredEdge: .minY)
        }
        // The menu bar can be unavailable at login or on a virtual display.
        // Give the real popover a visible anchor for that first presentation.
        if !popover.isShown, let frame = NSScreen.main?.visibleFrame {
            let rect = NSRect(x: frame.maxX - 235, y: frame.maxY - 3, width: 2, height: 2)
            let anchor = NSPanel(contentRect: rect, styleMask: [.borderless, .nonactivatingPanel],
                                 backing: .buffered, defer: false)
            anchor.isOpaque = false
            anchor.backgroundColor = .clear
            anchor.hasShadow = false
            anchor.ignoresMouseEvents = true
            anchor.level = .statusBar
            fallbackAnchor = anchor
            anchor.orderFrontRegardless()
            if let view = anchor.contentView {
                if smoke { print("Using display anchor") }
                popover.show(relativeTo: view.bounds, of: view, preferredEdge: .minY)
            }
        }
        popover.contentViewController?.view.window?.makeKey()
        if smoke {
            print("Attached status button: \(button.window != nil), visible popover: \(popover.isShown)")
            fflush(stdout)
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
        if CommandLine.arguments.contains("--smoke") {
            alarm(65)
            UserDefaults.standard.register(defaults: ["NSApplicationCrashOnExceptions": true])
        }
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        #if TESTING
        try runTests()
        #else
        let delegate = AppDelegate()
        app.delegate = delegate
        withExtendedLifetime(delegate) { app.run() }
        #endif
    }
}
