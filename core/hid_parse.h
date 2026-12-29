#pragma once
#include "hid_dev.h"

int hid_percent(uint32_t raw, unsigned bits, int minimum, int maximum);
int hid_strength(octans_hid_dev_t *dev, int input);
int hid_has_strength(octans_hid_dev_t *dev);
