// Runs in a short-lived, deadline-limited copy of VoltPerch. No event taps,
// device grabs or system-wide input callbacks.
#import "Bridge.h"
#import <IOKit/IOKitLib.h>
#import <IOKit/hid/IOHIDLib.h>
#include "../engine/airpods.h"
#include "../engine/prototable.h"
#include <unistd.h>

BOOL VPKnownAirPods(uint16_t model) { return octans_apple_model_name(model) != NULL; }

static id property(io_service_t service, NSString *key) {
    return CFBridgingRelease(IORegistryEntryCreateCFProperty(service, (__bridge CFStringRef)key, NULL, 0));
}

static int number(io_service_t service, NSString *key) {
    id n = property(service, key);
    return [n isKindOfClass:NSNumber.class] ? [n intValue] : -1;
}

static NSString *identity(io_service_t service, int vid, int pid) {
    id address = property(service, @"DeviceAddress") ?: property(service, @"BD_ADDR");
    if ([address isKindOfClass:NSData.class] && [address length] == 6) {
        NSMutableString *s = [NSMutableString string];
        const uint8_t *b = [address bytes];
        for (int i = 0; i < 6; i++) [s appendFormat:@"%02x", b[i]];
        address = s;
    }
    if ([address isKindOfClass:NSString.class]) {
        NSString *hex = [[address lowercaseString] stringByReplacingOccurrencesOfString:@":" withString:@""];
        hex = [hex stringByReplacingOccurrencesOfString:@"-" withString:@""];
        if (hex.length == 12 && ![hex isEqualToString:@"000000000000"])
            return [@"bt:" stringByAppendingString:hex];
    }
    int location = number(service, @"LocationID");
    if (location > 0) return [NSString stringWithFormat:@"usb:%x:%x:%x", vid, pid, location];
    uint64_t key = 0;
    IORegistryEntryGetRegistryEntryID(service, &key);
    return [NSString stringWithFormat:@"io:%llu", key];
}

static void add(NSMutableArray *rows, NSString *key, NSString *name, NSString *source,
                int percent, BOOL charging, BOOL estimated) {
    if (percent < 0 || percent > 100) return;
    [rows addObject:@{@"id":key, @"name":name, @"source":source, @"percent":@(percent),
                      @"charging":@(charging), @"estimated":@(estimated)}];
}

static int standardBattery(IOHIDDeviceRef device) {
    NSDictionary *match = @{@"UsagePage":@6, @"Usage":@32};
    NSArray *elements = CFBridgingRelease(IOHIDDeviceCopyMatchingElements(device,
                                              (__bridge CFDictionaryRef)match, 0));
    for (id object in elements) {
        IOHIDElementRef e = (__bridge IOHIDElementRef)object;
        IOHIDElementType type = IOHIDElementGetType(e);
        if (IOHIDElementGetUsagePage(e) != 6 || IOHIDElementGetUsage(e) != 32 ||
            IOHIDElementIsRelative(e) || (type != kIOHIDElementTypeFeature &&
            type != kIOHIDElementTypeInput_Misc && type != kIOHIDElementTypeInput_Axis)) continue;
        if (IOHIDDeviceOpen(device, kIOHIDOptionsTypeNone) != kIOReturnSuccess) return -1;
        IOHIDValueRef value = NULL;
        int level = -1;
        if (IOHIDDeviceGetValue(device, e, &value) == kIOReturnSuccess && value) {
            unsigned bits = IOHIDElementGetReportSize(e);
            uint32_t raw = (uint32_t)IOHIDValueGetIntegerValue(value);
            if (bits < 32) raw &= (1u << bits) - 1;
            level = hid_percent(raw, bits, (int)IOHIDElementGetLogicalMin(e), (int)IOHIDElementGetLogicalMax(e));
        }
        IOHIDDeviceClose(device, 0);
        if (level >= 0) return level;
    }
    return -1;
}

// Only devices admitted by the shared Razer battery table reach this function.
// macOS omits the zero report-ID prefix of an unnumbered feature report.
static int razerValue(IOHIDDeviceRef device, uint8_t tx, uint8_t command) {
    uint8_t request[91], reply[90];
    octans_proto_build_razer90(tx, command, request);
    if (IOHIDDeviceSetReport(device, kIOHIDReportTypeFeature, 0, request+1, 90)) return -1;
    for (int i = 0; i < 2; i++) {
        usleep(60000);
        CFIndex size = sizeof(reply);
        uint8_t status, value;
        if (IOHIDDeviceGetReport(device, kIOHIDReportTypeFeature, 0, reply, &size) == kIOReturnSuccess &&
            size == 90 && octans_proto_parse_razer90_tx(reply, size, command, tx, &status, &value) &&
            status == 2) return value;
    }
    return -1;
}

static void razer(IOHIDDeviceRef device, octans_hid_info_t *h, NSString *key, NSMutableArray *rows) {
    int index = razer_match(h);
    if (index < 0 || IOHIDDeviceOpen(device, 0)) return;
    BOOL first = octans_razer_charge_first(h);
    BOOL seq = first || octans_razer_dual_receiver(h) || h->pid == 0xe6;
    uint8_t tx = razer_devices[index].keyboard ? 0x80 : 0;
    int charge = first ? razerValue(device, tx++, 0x84) : -1;
    uint8_t candidates[] = {0x1f, 0x3f, 0xff};
    int raw = -1;
    for (int i = 0; i < (seq ? 1 : 3) && raw < 0; i++) {
        uint8_t number = seq ? tx++ : candidates[i];
        raw = razerValue(device, number, 0x80);
        if (raw >= 0 && !first) charge = razerValue(device, seq ? tx : number, 0x84);
    }
    IOHIDDeviceClose(device, 0);
    if (raw < 0) return;
    // wchar_t is UTF-32 on Darwin, while NSString's %ls expects UTF-16.
    const wchar_t *model = razer_devices[index].name;
    NSString *label = [[NSString alloc] initWithBytes:model length:wcslen(model) * sizeof(*model)
                                            encoding:NSUTF32LittleEndianStringEncoding];
    NSString *name = [@"Razer " stringByAppendingString:label ?: @"USB"];
    BOOL charging = h->pid == 0x007b ? octans_razer_viper_charge(charge) == 1 : charge == 1;
    add(rows, key, name, @"Razer", (raw * 100 + 127) / 255, charging, NO);
}

typedef struct {
    IOHIDDeviceRef device;
    uint8_t buffer[64], reply[20], request[20];
    int received;
} Channel;

// This callback is installed only on dedicated Logitech vendor collections.
static void response(void *context, IOReturn result, void *sender, IOHIDReportType type,
                     uint32_t reportID, uint8_t *bytes, CFIndex length) {
    (void)sender;
    Channel *c = context;
    if (result || type != kIOHIDReportTypeInput || c->received ||
        !((reportID == 0x11 && length == 20) || (reportID == 0x10 && length == 7)) ||
        bytes[0] != reportID || bytes[1] != c->request[1]) return;
    if (bytes[2] == 0x8f || bytes[2] == 0xff) {
        if (bytes[3] == c->request[2] && bytes[4] == c->request[3]) c->received = -1;
    } else if (bytes[2] == c->request[2] && bytes[3] == c->request[3]) {
        memcpy(c->reply, bytes, length);
        c->received = (int)length;
    }
}

static BOOL exchange(Channel *c) {
    int size = c->request[0] == 0x10 ? 7 : 20;
    c->received = 0;
    if (IOHIDDeviceSetReport(c->device, kIOHIDReportTypeOutput, c->request[0], c->request, size))
        return NO;
    double deadline = CFAbsoluteTimeGetCurrent() + 0.24;
    while (!c->received && CFAbsoluteTimeGetCurrent() < deadline)
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.015, true);
    return c->received == size;
}

static BOOL battery(Channel *c, int slot, BOOL legacy, octans_proto_reading_t *reading) {
    if (legacy) {
        const uint8_t registers[] = {0x0d, 0x07};
        for (int i = 0; i < 2; i++) {
            octans_hidpp_build_short(slot, 0x81, registers[i], c->request);
            if (!exchange(c)) continue;
            if (i == 0 ? octans_hidpp_parse_v10_reg0d(c->reply+4, 3, reading) :
                         octans_hidpp_parse_v10_reg07(c->reply+4, 3, reading)) return YES;
        }
        return NO;
    }
    const uint16_t features[] = {0x1004, 0x1000, 0x1001, 0x1f20};
    for (int i = 0; i < 4; i++) {
        uint8_t id[] = {(uint8_t)(features[i] >> 8), (uint8_t)features[i]};
        octans_hidpp_build_long(slot, 0, 0, 10+i, id, 2, c->request);
        if (!exchange(c)) return NO;
        uint8_t index = c->reply[4];
        if (!index) continue;
        int soc = 1;
        if (features[i] == 0x1004) {
            octans_hidpp_build_long(slot, index, 0, 14, NULL, 0, c->request);
            if (!exchange(c)) return NO;
            soc = !!(c->reply[5] & 2);
        }
        octans_hidpp_build_long(slot, index, i == 0, 15, NULL, 0, c->request);
        if (!exchange(c)) return NO;
        uint8_t *data = c->reply+4;
        if ((i == 0 && octans_hidpp_parse_unified_battery_ex(data, 16, soc, reading)) ||
            (i == 1 && octans_hidpp_parse_battery_status(data, 16, reading)) ||
            (i == 2 && octans_hidpp_parse_battery_voltage(data, 16, reading)) ||
            (i == 3 && octans_hidpp_parse_adc_battery(data, 16, reading))) return YES;
    }
    return NO;
}

static void logitech(IOHIDDeviceRef device, octans_hid_info_t *h, NSString *key,
                     NSString *name, NSMutableArray *rows) {
    BOOL legacy = h->usage_page == 0xff00 && h->usage == 1 && h->output_len == 7;
    BOOL modern = ((h->usage_page == 0xff00 && h->usage == 2) ||
                   (h->usage_page == 0xff43 && h->usage == 0x202)) && h->output_len == 20;
    BOOL receiver = octans_hidpp_is_receiver_pid(h->pid, NULL);
    if ((!receiver && !octans_hidpp_model_name(h->pid, h->pid)) ||
        (!legacy && !modern) || h->input_len > 64 || IOHIDDeviceOpen(device, 0)) return;
    Channel c = {.device = device};
    IOHIDDeviceRegisterInputReportCallback(device, c.buffer, sizeof(c.buffer), response, &c);
    IOHIDDeviceScheduleWithRunLoop(device, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    for (int slot = receiver ? 1 : 255; slot <= (receiver ? 6 : 255); ++slot) {
        octans_proto_reading_t reading;
        octans_reading_init(&reading);
        if (!battery(&c, slot, legacy, &reading)) continue;
        NSString *idKey = receiver ? [key stringByAppendingFormat:@":%d", slot] : key;
        NSString *label = receiver ? [NSString stringWithFormat:@"Logitech · %d", slot] : name;
        add(rows, idKey, label, legacy ? @"HID++ 1" : @"HID++ 2", reading.battery_percent,
            reading.power_state == OCTANS_PWR_CHARGING, reading.is_estimated);
    }
    IOHIDDeviceUnscheduleFromRunLoop(device, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    IOHIDDeviceClose(device, 0);
}

NSArray<NSDictionary<NSString *, id> *> *VPReadHID(BOOL active) {
    NSMutableArray *rows = [NSMutableArray array];
    const char *classes[] = {"AppleDeviceManagementHIDEventService", "IOHIDDevice"};
    for (int i = 0; i < 2; i++) {
        io_iterator_t iterator = 0;
        if (IOServiceGetMatchingServices(kIOMainPortDefault, IOServiceMatching(classes[i]), &iterator)) continue;
        io_service_t service;
        while ((service = IOIteratorNext(iterator))) {
            int vid = number(service, @"VendorID"), pid = number(service, @"ProductID");
            NSString *key = identity(service, vid, pid);
            NSString *name = property(service, @"Product");
            if (![name isKindOfClass:NSString.class] || !name.length) name = @"HID";
            int level = number(service, @"BatteryPercent");
            if (level >= 0 && level <= 100) {
                add(rows, key, name, @"IOKit", level, number(service, @"IsCharging") == 1, NO);
            } else if (active && i == 1) {
                IOHIDDeviceRef device = IOHIDDeviceCreate(NULL, service);
                if (device) {
                    octans_hid_info_t h = {0};
                    h.vid = vid; h.pid = pid;
                    h.usage_page = number(service, @"PrimaryUsagePage");
                    h.usage = number(service, @"PrimaryUsage");
                    h.input_len = MAX(0, number(service, @"MaxInputReportSize"));
                    h.output_len = MAX(0, number(service, @"MaxOutputReportSize"));
                    h.feature_len = MAX(0, number(service, @"MaxFeatureReportSize"));
                    h.interface_num = number(service, @"bInterfaceNumber");
                    if (h.interface_num < 0 && vid == 0x1532) {
                        NSNumber *mi = CFBridgingRelease(IORegistryEntrySearchCFProperty(service,
                            kIOServicePlane, CFSTR("bInterfaceNumber"), NULL,
                            kIORegistryIterateRecursively | kIORegistryIterateParents));
                        if ([mi isKindOfClass:NSNumber.class]) h.interface_num = mi.intValue;
                    }
                    BOOL usb = [@"USB" isEqual:property(service, @"Transport")];
                    NSUInteger before = rows.count;
                    if (usb && vid == 0x046d) logitech(device, &h, key, name, rows);
                    if (usb && vid == 0x1532 && h.feature_len == 90) {
                        h.feature_len = 91; // shared table includes Windows' zero prefix
                        razer(device, &h, key, rows);
                    }
                    if (before == rows.count)
                        add(rows, key, name, @"HID", standardBattery(device), NO, NO);
                    CFRelease(device);
                }
            }
            IOObjectRelease(service);
        }
        IOObjectRelease(iterator);
    }
    return rows;
}
