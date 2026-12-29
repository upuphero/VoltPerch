# Reviewing upstream changes

Fetch upstream tags and review the changes from the recorded base in UPSTREAM_AUDIT.md. Compare transport, BLE, HID++ parser and UI fixes separately. Port the smallest relevant changes onto a new branch. Preserve credit and update NOTICE and CHANGELOG.

Do not bring over brand artwork, proprietary font references, broad probing, downloads, issue submission or telemetry. Inspect new DLL loading, shell calls and all HID output bytes. Require a replay fixture for each newly admitted interface. Run the Windows workflow and review the source archive before merging within upuphero/VoltPerch.
