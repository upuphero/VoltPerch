# Removal boundaries

1. Remove update, feedback, prompt, capture and diagnostic entry points together
   with the CLI rule writer, credentials, timers, language rows and build inputs.
2. Retain the worker, HID transport, PnP, passive BLE watcher, HID++ battery
   exchange, Razer mouse/keyboard commands, XInput and snapshot UI contract.
   Replace the wildcard table with explicit matches. Discard audio transports,
   broad scans, input activity, raw report capture and arbitrary user packets.
3. Replace model-name matching with physical keys. Keep slot-specific identities.
   Add standard GATT and descriptor-based HID. Test parser errors and stale data.
4. Retarget installation, IPC, settings and art. Replace updater tests with
   offline checks. Replace historical full-table comparisons and scan fixtures
   that depend on removed vendors with tests for the retained allowlist.
