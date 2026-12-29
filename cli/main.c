#include <windows.h>
#include <stdio.h>
#include "octans_core.h"

int wmain(int argc, wchar_t **argv) {
    if (argc > 2 || (argc == 2 && wcscmp(argv[1], L"--json"))) {
        puts("Usage: voltperch-cli [--json]");
        return 2;
    }
    octans_engine_t *engine = octans_engine_create(NULL);
    if (!engine) return 1;
    octans_engine_reload_intervals(engine, GetTickCount64());
    char json[65536];
    int ok = octans_engine_poll(engine, 1) == OCTANS_OK &&
             octans_engine_format_json(engine, json, sizeof(json)) >= 0;
    if (ok) puts(json);
    octans_engine_destroy(engine);
    return ok ? 0 : 1;
}
