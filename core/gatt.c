#define _WIN32_WINNT 0x0A00
#define NTDDI_VERSION 0x0A000000
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <setupapi.h>
#include <cfgmgr32.h>
#include <bluetoothleapis.h>
#include <stdio.h>
#include <stdlib.h>
#include "gatt.h"
#include "bluetooth.h"
#include "hid_dev.h"

/* Service interfaces, not the entire radio. Only read Battery Level.
 * Leave the peripheral configuration untouched, including the CCC descriptor. */
static const GUID battery_service = {0x180f,0,0x1000,{0x80,0,0,0x80,0x5f,0x9b,0x34,0xfb}};
typedef struct {
    HANDLE file;
    BLUETOOTH_GATT_EVENT_HANDLE event;
    wchar_t path[512];
    BTH_LE_GATT_CHARACTERISTIC ch;
    volatile LONG64 sample;
    uint64_t retry;
    int seen, failures;
} service_t;

static service_t services[16];

int gatt_level(const uint8_t *data, size_t len) {
    return data && len == 1 && *data <= 100 ? *data : -1;
}

static void CALLBACK changed(BTH_LE_GATT_EVENT_TYPE type, void *data, void *context) {
    PBLUETOOTH_GATT_VALUE_CHANGED_EVENT e = data;
    service_t *s = context;
    if (type != CharacteristicValueChangedEvent || !e || !e->CharacteristicValue ||
        e->CharacteristicValueDataSize < offsetof(BTH_LE_GATT_CHARACTERISTIC_VALUE, Data) + 1) return;
    int pct = gatt_level(e->CharacteristicValue->Data, e->CharacteristicValue->DataSize);
    if (pct >= 0) InterlockedExchange64(&s->sample, (LONG64)((GetTickCount64() << 8) | (unsigned)pct));
}

static void release(service_t *s) {
    if (s->event) BluetoothGATTUnregisterEvent(s->event, 0);
    if (s->file) CloseHandle(s->file);
    memset(s, 0, sizeof(*s));
}

/* BluetoothGATTGetCharacteristicValue is synchronous. Limit the caller's wait
 * and keep its handle and storage alive if a driver delays cancellation. */
typedef struct {
    HANDLE file;
    BTH_LE_GATT_CHARACTERISTIC ch;
    int level;
    volatile LONG refs;
} request_t;

static void drop(request_t *r) {
    if (!InterlockedDecrement(&r->refs)) {
        CloseHandle(r->file);
        free(r);
    }
}

static DWORD WINAPI read_level(void *ctx) {
    request_t *r = ctx;
    BTH_LE_GATT_CHARACTERISTIC_VALUE value = {0};
    USHORT bytes = 0;
    if (SUCCEEDED(BluetoothGATTGetCharacteristicValue(r->file, &r->ch, sizeof(value),
        &value, &bytes, BLUETOOTH_GATT_FLAG_FORCE_READ_FROM_DEVICE)) &&
        bytes >= offsetof(BTH_LE_GATT_CHARACTERISTIC_VALUE, Data) + 1)
        r->level = gatt_level(value.Data, value.DataSize);
    drop(r);
    return 0;
}

static HANDLE pending;
static int read_timed(service_t *s) {
    if (pending) {
        if (WaitForSingleObject(pending, 0) != WAIT_OBJECT_0) return -1;
        CloseHandle(pending);
        pending = NULL;
    }
    request_t *r = calloc(1, sizeof(*r));
    if (!r) return -1;
    HANDLE self = GetCurrentProcess();
    if (!DuplicateHandle(self, s->file, self, &r->file, 0, FALSE, DUPLICATE_SAME_ACCESS)) {
        free(r);
        return -1;
    }
    r->refs = 2;
    r->level = -1;
    r->ch = s->ch;
    pending = CreateThread(NULL, 0, read_level, r, 0, NULL);
    int level = -1;
    if (!pending) drop(r);
    else if (octans_hid_wait(pending, 1200) == WAIT_OBJECT_0) {
        level = r->level;
        CloseHandle(pending);
        pending = NULL;
    } else CancelSynchronousIo(pending);
    drop(r);
    return level;
}

void gatt_stop(void) {
    for (size_t i = 0; i < ARRAYSIZE(services); ++i) release(&services[i]);
    if (pending && WaitForSingleObject(pending, 0) == WAIT_OBJECT_0) {
        CloseHandle(pending);
        pending = NULL;
    }
}

static service_t *attach(const wchar_t *path, int mode) {
    service_t *slot = NULL;
    for (size_t i = 0; i < ARRAYSIZE(services); ++i) {
        if (!_wcsicmp(services[i].path, path)) return &services[i];
        if (!services[i].file) slot = &services[i];
    }
    if (!slot || wcslen(path) >= ARRAYSIZE(slot->path)) return NULL;
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    BTH_LE_GATT_CHARACTERISTIC ch[32];
    USHORT n = 0;
    if (SUCCEEDED(BluetoothGATTGetCharacteristics(h, NULL, ARRAYSIZE(ch), ch, &n, 0))) {
        for (USHORT i = 0; i < n && i < ARRAYSIZE(ch); ++i) {
            BTH_LE_UUID id = ch[i].CharacteristicUuid;
            GUID level = battery_service;
            level.Data1 = 0x2a19;
            if (id.IsShortUuid ? id.Value.ShortUuid != 0x2a19 :
                !IsEqualGUID(&id.Value.LongUuid, &level)) continue;
            slot->ch = ch[i];
            slot->file = h;
            wcscpy(slot->path, path);
            if (mode != ACTIVE && (ch[i].IsNotifiable || ch[i].IsIndicatable)) {
                BLUETOOTH_GATT_VALUE_CHANGED_EVENT_REGISTRATION reg = {0};
                reg.NumCharacteristics = 1;
                reg.Characteristics[0] = ch[i];
                BluetoothGATTRegisterEvent(h, CharacteristicValueChangedEvent, &reg,
                                           changed, slot, &slot->event, 0);
            }
            return slot;
        }
    }
    CloseHandle(h);
    return NULL;
}

size_t gatt_poll(octans_proto_reading_t *out, size_t cap, int mode, const octans_merge_state_t *schedule) {
    HDEVINFO set = SetupDiGetClassDevsW(&battery_service, NULL, NULL,
                                        DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (set == INVALID_HANDLE_VALUE) return 0;
    for (size_t i = 0; i < ARRAYSIZE(services); ++i) services[i].seen = 0;
    size_t count = 0;
    for (DWORD i = 0; count < cap && !octans_hid_paused(); ++i) {
        SP_DEVICE_INTERFACE_DATA iface = {0};
        iface.cbSize = sizeof(iface);
        if (!SetupDiEnumDeviceInterfaces(set, NULL, &battery_service, i, &iface)) break;
        union { SP_DEVICE_INTERFACE_DETAIL_DATA_W detail; BYTE buffer[2048]; } buf;
        buf.detail.cbSize = sizeof(buf.detail);
        SP_DEVINFO_DATA dev = {0};
        dev.cbSize = sizeof(dev);
        if (!SetupDiGetDeviceInterfaceDetailW(set, &iface, &buf.detail, sizeof(buf), NULL, &dev)) continue;
        wchar_t instance[512];
        char mac[16] = {0};
        DEVINST node = dev.DevInst;
        for (int depth = 0; depth < 4; ++depth) {
            if (CM_Get_Device_IDW(node, instance, ARRAYSIZE(instance), 0) == CR_SUCCESS &&
                octans_bt_extract_mac(instance, mac)) break;
            DEVINST parent;
            if (CM_Get_Parent(&parent, node, 0) != CR_SUCCESS) break;
            node = parent;
        }
        if (!mac[0] || !octans_bt_query_addr_connected(strtoull(mac, NULL, 16), -1)) continue;
        service_t *s = attach(buf.detail.DevicePath, mode);
        if (!s) continue;
        s->seen = 1;
        char id[64];
        snprintf(id, sizeof(id), "bt:%s", mac);
        if (octans_merge_deferred(schedule, id, 0)) continue;
        uint64_t now = GetTickCount64();
        uint64_t sample = (uint64_t)InterlockedCompareExchange64(&s->sample, 0, 0);
        uint64_t stamp = sample >> 8;
        int pct = stamp && now - stamp <= 60000 ? (int)(sample & 255) : -1;
        if (pct < 0 && mode != PASSIVE && s->ch.IsReadable && now >= s->retry) {
            pct = read_timed(s);
            if (pct < 0) {
                if (s->failures < 4) ++s->failures;
                s->retry = now + (15000ULL << s->failures);
            } else {
                s->failures = 0;
                stamp = GetTickCount64();
            }
        }
        if (pct < 0) continue;
        octans_proto_reading_t *r = &out[count++];
        octans_reading_init(r);
        r->valid = 1;
        r->sample_ms = stamp;
        r->battery_percent = (int8_t)pct;
        r->conn = OCTANS_CONN_BLUETOOTH;
        strcpy(r->source_tag, "ble_gatt");
        snprintf(r->stable_id, sizeof(r->stable_id), "bt:%s", mac);
        wcscpy(r->name, L"Bluetooth LE");
        SetupDiGetDeviceRegistryPropertyW(set, &dev, SPDRP_FRIENDLYNAME, NULL,
                                           (BYTE *)r->name, sizeof(r->name), NULL);
        r->name[63] = 0;
    }
    SetupDiDestroyDeviceInfoList(set);
    for (size_t i = 0; i < ARRAYSIZE(services); ++i)
        if (!services[i].seen) release(&services[i]);
    return count;
}
