# Device support and evidence

For macOS see the [Mac provider matrix](MACOS.md). The table below describes Windows.

**Verified on physical hardware** — no device model has been physically tested for this fork. A model name below identifies a code path or a candidate for testing. Upstream reports are not VoltPerch hardware results.

| Provider | Verified by replay tests | Implemented but unverified on hardware |
| --- | --- | --- |
| Windows Bluetooth | Connection evidence, unknown and invalid levels, duplicate source identity | Connected Classic and LE devices exposing DEVPKEY_Bluetooth_Battery. Windows can cache a property even during a live connection. |
| BLE GATT | Single-byte Battery Level, invalid length, range, multiple sources | Battery Service 180F, characteristic 2A19 via Windows service interfaces. Lowest valid level per identity wins across multiple services. Notification registration depends on Windows and peripheral configuration. |
| Standard HID | Logical range, signed fields, invalid bounds | Generic Device Controls 06 / Battery Strength 20 Feature or Input values. Shared reads only. Unavailable for protected input collections or unexposed descriptors. |
| Xbox | Empty, low, medium, full, wired, unknown and disconnected | XInput-compatible controllers including Xbox One and Series over supported adapters or Bluetooth. Four levels are represented by estimates of 5, 25, 60 and 100 percent. Slot IDs can change. Windows Bluetooth can independently provide a percentage. |
| Logitech | HID++ 1.0 and 2.0 battery parsers, voltage, charging, slot identity | Known LIGHTSPEED, Unifying, Bolt and Nano receivers and compatible direct interfaces. Features 1000, 1001, 1004, 1F20, 0005. PRO X SUPERLIGHT has an explicit name mapping. G PRO, G502, G903, G304/G305, MX Master/Anywhere/Keys and G915 require compatible descriptors and replies. |
| Razer | Battery transaction, checksum and interface selection | See [nine allowlisted rows](../engine/prototable.h) for Viper Ultimate/V4 Pro, DeathAdder V3 Pro, BlackWidow V3 Mini, Basilisk V3 Pro/35K and DeathStalker V2 Pro/TKL. No wildcard. Bluetooth uses generic readers. |
| AirPods | Apple 004C / 07 frames, component levels, charging, truncation, ownership and expiry | AirPods 1–4, Pro, Pro 2, Max and other listed AirPods PIDs. Advertised steps are coarse. A matching connected PnP address and model are required. Randomized addresses commonly prevent component matching. |

**Unsupported** — arbitrary rules, unlisted vendor commands (including unconfirmed Orochi paths), gaming-headset protocols, other proprietary controllers and audio transports. Generic Bluetooth, standard HID and XInput paths remain available across brands.

Global modes apply on the next worker scan. Passive only avoids sending vendor queries. In Auto, a local query can still wake some devices. No coexistence claim is made for G HUB, Options+ or Synapse. Multiple devices with the same name are kept separate. Windows does not always expose an identifier linking XInput slots to Bluetooth nodes, so duplicates can occur across these sources. A receiver slot can be reassigned after re-pairing.
