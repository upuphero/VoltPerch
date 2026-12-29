import SwiftUI
import AppKit

private let brandIcon: NSImage = {
    #if TESTING
    let file = "build/mac/VoltPerch.app/Contents/Resources/VoltPerch.icns"
    #else
    let file = Bundle.main.path(forResource: "VoltPerch", ofType: "icns") ?? ""
    #endif
    return NSImage(contentsOfFile: file) ?? NSImage(size: NSSize(width: 64, height: 64))
}()

private let icons = ["computermouse", "keyboard", "headphones", "airpodspro",
                     "gamecontroller", "rectangle.and.hand.point.up.left", "speaker.wave.2", "battery.75"]

private func icon(for row: Reading) -> String {
    let name = row.name.lowercased()
    if row.hasParts || name.contains("airpods") { return "airpodspro" }
    if name.contains("keyboard") || name.contains("keys") { return "keyboard" }
    if name.contains("mouse") || name.contains("master") || name.contains("viper") { return "computermouse" }
    if name.contains("trackpad") { return "rectangle.and.hand.point.up.left" }
    if row.source == "GameController" { return "gamecontroller" }
    if name.contains("head") { return "headphones" }
    return "battery.75"
}

private struct DeviceCard: View {
    @ObservedObject var model: Monitor
    let row: Reading
    let edit: () -> Void
    private var pinned: Bool { model.pins.contains(row.id) }
    private var color: Color {
        if row.charging { return .green }
        if row.percent <= model.threshold { return .red }
        return .accentColor
    }
    private var details: String {
        var parts = [String]()
        func add(_ label: String, _ value: Int?, _ bit: Int) {
            if let value {
                parts.append(label + " \(value)%" + (((row.chargingParts ?? 0) & bit) != 0 ? "+" : ""))
            }
        }
        add(model.text("L", "左"), row.left, 1)
        add(model.text("R", "右"), row.right, 2)
        add(model.text("Case", "盒"), row.box, 4)
        if parts.isEmpty { parts.append(row.source) }
        if row.charging { parts.append(model.text("Charging", "充电中")) }
        return parts.joined(separator: "  ·  ")
    }
    var body: some View {
        HStack(spacing: 12) {
            Image(systemName: model.symbols[row.id] ?? icon(for: row))
                .font(.system(size: 21, weight: .medium)).foregroundColor(color)
                .frame(width: 42, height: 42).background(color.opacity(0.11), in: RoundedRectangle(cornerRadius: 12))
            VStack(alignment: .leading, spacing: 6) {
                HStack(spacing: 5) {
                    Text(model.displayName(row)).font(.system(size: 13, weight: .semibold))
                        .lineLimit(1).truncationMode(.middle).help(row.name)
                    Spacer(minLength: 1)
                    Text(row.label).monospacedDigit().fontWeight(.semibold).foregroundColor(color)
                }
                GeometryReader { geo in
                    ZStack(alignment: .leading) {
                        Capsule().fill(Color.secondary.opacity(0.16))
                        Capsule().fill(color).frame(width: geo.size.width * CGFloat(row.percent) / 100)
                    }
                }.frame(height: 5)
                Text(details).font(.caption).foregroundColor(.secondary).lineLimit(1).minimumScaleFactor(0.8)
            }
            VStack(spacing: 9) {
                Button { model.pin(row.id) } label: {
                    Image(systemName: pinned ? "pin.fill" : "pin").foregroundColor(pinned ? .accentColor : .secondary)
                }.help(pinned ? model.text("Unpin", "取消固定") : model.text("Pin to menu bar", "固定到菜单栏"))
                Button(action: edit) { Image(systemName: "ellipsis").frame(width: 20, height: 13) }
                    .help(model.text("Customize", "自定义"))
            }.buttonStyle(.plain)
        }
        .padding(13).background(Color(nsColor: .controlBackgroundColor), in: RoundedRectangle(cornerRadius: 14))
        .overlay(RoundedRectangle(cornerRadius: 14).stroke(Color.secondary.opacity(0.12)))
    }
}

private struct Editor: View {
    @ObservedObject var model: Monitor
    let row: Reading
    let done: () -> Void
    @State private var name = ""
    @State private var symbol = ""
    var body: some View {
        VStack(alignment: .leading, spacing: 18) {
            Text(model.text("Device name", "设备名称")).font(.headline)
            TextField(row.name, text: $name).textFieldStyle(.roundedBorder)
            Text(model.text("Icon", "图标")).font(.headline)
            LazyVGrid(columns: Array(repeating: GridItem(.flexible()), count: 4)) {
                ForEach(icons, id: \.self) { item in
                    Button { symbol = item } label: {
                        Image(systemName: item).font(.title2).frame(width: 60, height: 44)
                            .background(symbol == item ? Color.accentColor.opacity(0.2) : .clear,
                                        in: RoundedRectangle(cornerRadius: 10))
                    }.buttonStyle(.plain)
                }
            }
            HStack {
                Button(model.text("Reset","还原")) { name = ""; symbol = icon(for: row) }
                Spacer()
                Button(model.text("Save","保存")) {
                    let title = String(name.trimmingCharacters(in: .whitespacesAndNewlines).prefix(64))
                    model.aliases[row.id] = title.isEmpty ? nil : title
                    model.symbols[row.id] = symbol
                    done()
                }.keyboardShortcut(.defaultAction)
            }
            Spacer()
        }.padding(20).onAppear {
            name = model.aliases[row.id] ?? ""
            symbol = model.symbols[row.id] ?? icon(for: row)
        }
    }
}

private struct ChoiceStrip<Value: Hashable>: View {
    let name: String
    let entries: [(Value, String)]
    @Binding var selection: Value
    var body: some View {
        HStack(spacing: 8) {
            Text(name).frame(width: 86, alignment: .leading)
            HStack(spacing: 2) {
                ForEach(entries.indices, id: \.self) { i in
                    let item = entries[i]
                    let selected = selection == item.0
                    Button { selection = item.0 } label: {
                        Text(item.1).font(.system(size: 12, weight: selected ? .semibold : .regular))
                            .lineLimit(1).minimumScaleFactor(0.8)
                            .frame(maxWidth: .infinity, minHeight: 24)
                            .foregroundColor(selected ? .white : .primary)
                            .background(selected ? Color.accentColor : .clear, in: RoundedRectangle(cornerRadius: 6))
                    }.buttonStyle(.plain).accessibilityAddTraits(selected ? .isSelected : [])
                }
            }.padding(3).background(Color.secondary.opacity(0.12), in: RoundedRectangle(cornerRadius: 8))
        }
    }
}

private struct SwitchRow: View {
    let title: String
    @Binding var value: Bool
    var body: some View {
        Button { value.toggle() } label: {
            HStack {
                Text(title)
                Spacer()
                Capsule().fill(value ? Color.accentColor : Color.secondary.opacity(0.35))
                    .frame(width: 34, height: 20)
                    .overlay(alignment: value ? .trailing : .leading) {
                        Circle().fill(.white).frame(width: 16, height: 16).padding(2)
                    }
            }.contentShape(Rectangle())
        }.buttonStyle(.plain).accessibilityValue(value ? "On" : "Off")
    }
}

private struct Preferences: View {
    @ObservedObject var model: Monitor
    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            ChoiceStrip(name: model.text("Language","语言"),
                        entries: [("system",model.text("System","系统")),("en","English"),("zh","简体中文")],
                        selection: $model.language)
            ChoiceStrip(name: model.text("Appearance","外观"),
                        entries: [("system",model.text("System","系统")),("light",model.text("Light","浅色")),
                                  ("dark",model.text("Dark","深色"))], selection: $model.theme)
            ChoiceStrip(name: model.text("Interval (s)","间隔（秒）"),
                        entries: [15,30,60,120,300].map { ($0, String($0)) }, selection: $model.seconds)
            Divider()
            SwitchRow(title: model.text("Passive only","仅被动读取"), value: $model.passive)
            Text(model.text("Skip direct BLE and USB queries for wake-sensitive devices.",
                            "适合容易被唤醒的设备，跳过 BLE 和 USB 主动查询。"))
                .font(.caption).foregroundColor(.secondary).fixedSize(horizontal: false, vertical: true)
            SwitchRow(title: model.text("Open at login","登录时启动"), value: Binding(
                get: { model.startup }, set: model.toggleLogin))
            SwitchRow(title: model.text("Low battery alerts","低电量提醒"), value: Binding(
                get: { model.alertsOn }, set: model.toggleAlerts))
            if model.alertsOn {
                Stepper(model.text("Threshold ", "提醒阈值 ") + "\(model.threshold)%",
                        value: $model.threshold, in: 5...50, step: 5)
            }
            if !model.problem.isEmpty { Text(model.problem).font(.caption).foregroundColor(.orange) }
            Spacer(minLength: 0)
        }.padding(18)
    }
}

struct Panel: View {
    @ObservedObject var model: Monitor
    @State var settings = false
    @State private var editing: Reading?
    @State private var about = false
    init(model: Monitor, settings: Bool = false) {
        self.model = model
        self._settings = State(initialValue: settings)
    }

    var home: Bool { !settings && editing == nil && !about }

    var body: some View {
        VStack(spacing: 0) {
            HStack(spacing: 10) {
                if home {
                    Image(nsImage: brandIcon).resizable().frame(width: 34, height: 34)
                } else {
                    Button { editing = nil; settings = false; about = false } label: {
                        Image(systemName: "chevron.left").frame(width: 26, height: 30)
                    }.keyboardShortcut(.cancelAction).help(model.text("Back", "返回"))
                }
                Text(home ? "VoltPerch" : about ? model.text("About", "关于") :
                     settings ? model.text("Settings","设置") : model.text("Customize","自定义"))
                    .font(.system(size: 18, weight: .bold, design: .rounded))
                Spacer()
                if home {
                    if model.busy { ProgressView().controlSize(.small).frame(width: 25) }
                    else {
                        Button(action: model.refresh) { Image(systemName: "arrow.clockwise").frame(width: 25, height: 28) }
                            .keyboardShortcut("r").help(model.text("Refresh","刷新"))
                    }
                    Button { settings = true } label: { Image(systemName: "gearshape").frame(width: 25, height: 28) }
                        .keyboardShortcut(",").help(model.text("Settings","设置"))
                }
            }.buttonStyle(.plain).padding(.horizontal, 16).frame(height: 62)
            Divider()
            Group {
                if let row = editing {
                    Editor(model: model, row: row) { editing = nil }
                } else if about {
                    VStack(spacing: 12) {
                        Image(nsImage: brandIcon).resizable().frame(width: 76, height: 76)
                        Text("VoltPerch 0.1.0").font(.title2.bold())
                        Text(model.text("Offline peripheral battery monitor", "离线外设电量监控"))
                        Text("GPL-3.0-only").foregroundColor(.secondary)
                        Text(model.text("Independent fork of Octans by s0ng1v.\nNo telemetry or online updates.",
                                        "独立衍生自 s0ng1v 的 Octans。\n无遥测和联网更新。"))
                            .font(.callout).multilineTextAlignment(.center)
                    }
                } else if settings { Preferences(model: model) }
                else { devices }
            }.frame(maxWidth: .infinity, maxHeight: .infinity)
            Divider()
            HStack {
                if !about {
                    Button { editing = nil; settings = false; about = true } label: {
                        Label(model.text("About", "关于"), systemImage: "info.circle")
                    }
                }
                Spacer()
                Button(model.text("Quit VoltPerch", "退出 VoltPerch")) { NSApp.terminate(nil) }
                    .keyboardShortcut("q")
            }.foregroundColor(.secondary).font(.callout).buttonStyle(.plain)
                .padding(.horizontal, 18).frame(height: 43)
        }
        .frame(width: 372, height: 486)
        .background(Color(nsColor: .windowBackgroundColor))
        .accentColor(Color(red: 0.15, green: 0.39, blue: 0.92))
    }

    private var devices: some View {
        VStack(spacing: 10) {
            HStack {
                Text(model.text("Devices", "设备")).font(.headline)
                Text("\(model.rows.count)").font(.caption.bold()).padding(.horizontal, 7)
                    .padding(.vertical, 2).background(Color.secondary.opacity(0.14), in: Capsule())
                Spacer()
                if let date = model.updated {
                    Text(date, style: .time).font(.caption).foregroundColor(.secondary)
                }
            }.padding(.horizontal, 17).padding(.top, 15)
            if model.denied || model.unavailable {
                Text(model.denied ? model.text("Allow Bluetooth in System Settings → Privacy & Security.",
                                                "请在系统设置 → 隐私与安全性中允许蓝牙访问。") :
                                    model.text("Some device data is unavailable.", "部分设备数据暂不可用。"))
                    .font(.caption).foregroundColor(.orange).padding(.horizontal)
            }
            if model.rows.isEmpty {
                Spacer()
                Image(systemName: "battery.50").font(.system(size: 42)).foregroundColor(.secondary)
                Text(model.busy ? model.text("Reading batteries…","正在读取电量…") :
                     model.text("No battery readings","暂无电量读数")).font(.headline)
                Text(model.text("Connect a supported accessory and refresh.\nSome devices do not publish battery levels.",
                                "连接支持的外设后刷新。\n部分设备不提供电量信息。"))
                    .font(.callout).multilineTextAlignment(.center).foregroundColor(.secondary)
                Spacer()
            } else {
                if model.rows.count <= 3 {
                    cards
                    Spacer(minLength: 0)
                } else {
                    ScrollView { cards }
                }
            }
        }
    }

    private var cards: some View {
        VStack(spacing: 9) {
            ForEach(model.rows) { row in
                DeviceCard(model: model, row: row) { editing = row }
            }
            Text(model.text("Pin up to three readings to the menu bar. ~ means estimated.",
                            "最多可将三个读数固定到菜单栏。~ 表示估算值。"))
                .font(.caption).foregroundColor(.secondary).padding(.vertical, 4)
        }.padding(.horizontal, 14).padding(.bottom, 9)
    }
}
