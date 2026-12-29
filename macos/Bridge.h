#pragma once
#import <Foundation/Foundation.h>
#include "../core/ble_adverts.h"
#include "../core/hid_parse.h"
#include "../engine/hidpp.h"
#include "../engine/family_request.h"

NSArray<NSDictionary<NSString *, id> *> * _Nonnull VPReadHID(BOOL active);
BOOL VPKnownAirPods(uint16_t model);
