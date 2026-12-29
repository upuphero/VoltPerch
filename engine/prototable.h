#pragma once
/* Only verified Razer battery command collections. No VID-wide wildcard.
 * MI -1 means the mouse collection is selected by usage and report length. */
static const struct {
    uint16_t pid, page, usage;
    int mi, keyboard, wired;
    const wchar_t *name;
} razer_devices[] = {
    {0x00B6, 1, 2, -1, 0, 1, L"DeathAdder V3 Pro"},
    {0x00B7, 1, 2, -1, 0, 0, L"DeathAdder V3 Pro"},
    {0x00E6, 12, 1, 3, 0, 0, L"Viper V4 Pro"},
    {0x007B, 1, 2, 0, 0, 0, L"Viper Ultimate"},
    {0x0271, 12, 1, 3, 1, 0, L"BlackWidow V3 Mini HyperSpeed"},
    {0x00AB, 1, 2, 0, 0, 0, L"Basilisk V3 Pro"},
    {0x00D7, 1, 2, 0, 0, 0, L"Basilisk V3 Pro 35K"},
    {0x0290, 1, 2, 2, 1, 0, L"DeathStalker V2 Pro"},
    {0x0296, 1, 2, 2, 1, 0, L"DeathStalker V2 Pro TKL"},
};
