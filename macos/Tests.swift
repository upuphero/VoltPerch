import AppKit
import SwiftUI

private var checks = 0
private func check(_ value: @autoclosure () -> Bool, line: Int = #line) {
    guard value() else { fatalError("Mac assertion failed at \(line)") }
    checks += 1
}

@MainActor
private func snapshot(_ panel: Panel, _ file: String, dark: Bool) throws {
    print("Rendering " + file)
    fflush(stdout)
    let content = panel.environment(\.colorScheme, dark ? .dark : .light)
    let renderer = ImageRenderer(content: content)
    renderer.scale = 2
    guard let cg = renderer.cgImage else { fatalError("No preview image") }
    check(cg.width == 744 && cg.height == 972)
    let bitmap = NSBitmapImageRep(cgImage: cg)
    // Regression check: lazy containers can render a header and a blank body.
    var ink = 0
    let backdrop = bitmap.colorAt(x: 4, y: 400)!.usingColorSpace(.deviceRGB)!
    for y in stride(from: 220, to: 825, by: 6) {
        for x in stride(from: 40, to: 700, by: 6) {
            let color = bitmap.colorAt(x: x, y: y)!.usingColorSpace(.deviceRGB)!
            if abs(color.redComponent - backdrop.redComponent) > 0.15 { ink += 1 }
        }
    }
    check(ink > 40)
    let png = bitmap.representation(using: .png, properties: [:])!
    check(png.count > 2500)
    try png.write(to: URL(fileURLWithPath: "build/mac/\(file).png"))
}

@MainActor
func runTests() throws {
    alarm(45)
    print("Testing local battery readers")
    fflush(stdout)
    let json = Data(#"""
    {"SPBluetoothDataType":[{"device_connected":[
      {"AirPods Pro":{"device_address":"00:00:00:00:00:01","device_batteryLevelLeft":"80 %",
        "device_batteryLevelRight":"70%","device_batteryLevelCase":"40%"}},
      {"Magic Mouse":{"device_address":"00:00:00:00:00:02","device_batteryLevelMain":"51%"}},
      {"Magic Mouse":{"device_address":"00:00:00:00:00:03","device_batteryLevelMain":"0%"}},
      {"Bad":{"device_address":"00:00:00:00:00:04","device_batteryLevelMain":"101%"}}
    ],"device_not_connected":[{"Offline":{"device_batteryLevelMain":"99%"}}]}]}
    """#.utf8)
    let rows = Reading.bluetooth(json)
    check(rows.count == 3)
    check(rows[0].percent == 70 && rows[0].box == 40 && rows[0].right == 70)
    check(rows[2].percent == 0)
    check(Reading.merge(rows + rows).count == 3)
    check(Reading.bluetooth(Data()).isEmpty)
    let id = UUID()
    let adv = Data([0x4c, 0, 7, 25, 1, 0x19, 0x20, 0x20, 0x8a, 0x45] + [UInt8](repeating: 0, count: 19))
    check(Reading.airPods(adv, connected: [], identifier: id, name: "AirPods") == nil)
    check(Reading.airPods(adv.dropLast(), connected: [id], identifier: id, name: "AirPods") == nil)
    let buds = Reading.airPods(adv, connected: [id], identifier: id, name: "AirPods Pro")!
    check(buds.box == 50 && buds.percent == 80 && buds.chargingParts == 4)
    check(buds.label == "~80%")
    check(hid_percent(55, 8, 10, 100) == 50)
    check(hid_percent(101, 8, 0, 100) == -1)
    var logi = octans_proto_reading_t()
    check(octans_hidpp_parse_unified_battery([66, 0, 1], 3, &logi) == 1 && logi.battery_percent == 66)
    check(octans_hidpp_parse_v10_reg07([3, 0x20], 2, &logi) == 1 && logi.is_estimated == 1)
    check(octans_hidpp_is_receiver_pid(0xc548, nil) == 1)
    check(octans_hidpp_is_receiver_pid(0xffff, nil) == 0)
    var packet = [UInt8](repeating: 0, count: 91)
    octans_proto_build_razer90(31, 128, &packet)
    packet[1] = 2
    packet[10] = 200
    packet[89] = packet[3...88].reduce(0, ^)
    var status: UInt8 = 0, value: UInt8 = 0
    check(octans_proto_parse_razer90_tx(packet, 91, 128, 31, &status, &value) == 1 && value == 200)
    check(octans_proto_parse_razer90_tx(packet, 91, 128, 32, &status, &value) == 0)
    packet[89] ^= 1
    check(octans_proto_parse_razer90_tx(packet, 91, 128, 31, &status, &value) == 0)
    var alerts = AlertState()
    check(alerts.evaluate(rows, threshold: 20).count == 1)
    check(alerts.evaluate(rows, threshold: 20).isEmpty)
    let charged = Reading(id: rows[2].id, name: "Mouse", source: "IOKit", percent: 60,
                          charging: true, estimated: false)
    check(alerts.evaluate([charged], threshold: 20).isEmpty)
    check(alerts.evaluate(rows, threshold: 20).count == 1)
    check(Reading.merge([charged,rows[2]]).first?.percent == 60)
    let model = Monitor(testing: true)
    check(!model.startup && !model.alertsOn && model.seconds == 60)
    model.language = "en"
    try snapshot(Panel(model: model), "empty", dark: false)
    let mouse = Reading(id: "fixture", name: "MX Master", source: "HID++ 2", percent: 16,
                        charging: false, estimated: false)
    model.simulate([buds, mouse, charged])
    check(model.status == "16%")
    model.pin(buds.id)
    check(model.status == "~80%")
    model.aliases[charged.id] = "Magic Keyboard"
    model.symbols[charged.id] = "keyboard"
    check(model.displayName(charged) == "Magic Keyboard")
    try snapshot(Panel(model: model), "devices", dark: false)
    model.language = "zh"
    try snapshot(Panel(model: model), "devices-zh", dark: true)
    try snapshot(Panel(model: model, settings: true), "settings-zh", dark: false)
    model.simulate([])
    check(model.status.isEmpty)
    print("VoltPerch macOS: \(checks) checks passed")
}
