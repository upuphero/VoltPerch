#pragma once
#import <Foundation/Foundation.h>
#include "../core/ble_adverts.h"
#include "../core/hid_parse.h"
#include "../engine/hidpp.h"
#include "../engine/family_request.h"

NS_ASSUME_NONNULL_BEGIN
NSArray<NSDictionary<NSString *, id> *> *VPReadHID(BOOL active);
NS_ASSUME_NONNULL_END
BOOL VPKnownAirPods(uint16_t model);
