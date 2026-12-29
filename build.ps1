param(
    [switch]$DebugBuild
)

$ErrorActionPreference = "Stop"

function Find-ToolchainBin {
    $cmd = Get-Command clang.exe -ErrorAction SilentlyContinue
    if ($cmd) {
        return Split-Path $cmd.Source -Parent
    }
    $pkgRoot = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\MartinStorsjo.LLVM-MinGW.UCRT*" -Directory -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($pkgRoot) {
        $clangExe = Get-ChildItem $pkgRoot.FullName -Filter "clang.exe" -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($clangExe) {
            return $clangExe.DirectoryName
        }
    }
    throw "LLVM-MinGW clang.exe not found in PATH or WinGet packages."
}

$binDir = Find-ToolchainBin
if (-not ($env:PATH -split ";" | Where-Object { $_ -eq $binDir })) {
    $env:PATH = "$binDir;$env:PATH"
}
Write-Host "Using toolchain: $binDir"

New-Item -ItemType Directory -Force -Path "build" | Out-Null
New-Item -ItemType Directory -Force -Path "build\obj_ui" | Out-Null
New-Item -ItemType Directory -Force -Path "build\obj_app" | Out-Null
$coreSources = @(
    "core\hid_enum.c",
    "core\hid_dev.c",
    "core\hid_parse.c",
    "core\hotplug.c",
    "core\bluetooth.c",
    "core\rose.c",
    "core\ble_adverts.c",
    "core\xinput.c"
)
$engineSources = @(
    "engine\frame.c",
    "engine\sony_h9.c",
    "engine\misiom.c",
    "engine\hidpp.c",
    "engine\airpods.c",
    "engine\family_request.c",
    "engine\user_rules.c",
    "engine\broad_scan.c",
    "engine\device_history.c",
    "engine\merge.c",
    "engine\keyboard_activity.c",
    "engine\diag.c",
    "engine\engine.c"
)
$uiSources = @(
    "ui\ui_theme.cpp",
    "ui\ui_fonts.cpp",
    "ui\ui_i18n.cpp",
    "ui\ui_brand.cpp",
    "ui\ui_glyphs.cpp",
    "ui\ui_tray.cpp",
    "ui\ui_taskbar.cpp",
    "ui\ui_rename_dlg.cpp",
    "ui\ui_about_dlg.cpp",
    "ui\ui_settings_dlg.cpp",
    "ui\ui_menu.cpp",
    "ui\ui_panel.cpp",
    "ui\ui_api.cpp"
)

$backendLibs = @("-lhid", "-lsetupapi", "-lcfgmgr32", "-ladvapi32", "-luser32", "-lole32", "-luuid")
$uiLibs      = @("-ld2d1", "-ldwrite", "-ldwmapi", "-lshell32", "-luser32", "-lgdi32", "-lole32", "-ladvapi32", "-lwinmm", "-luuid")

Write-Host "`n[1/7] Checking include/octans_ui_api.h C++ compatibility..."
& clang++ -std=c++17 -fsyntax-only -Wall -Wextra -Werror -x c++ -Iinclude include\octans_ui_api.h
if ($LASTEXITCODE -ne 0) { throw "octans_ui_api.h C++ syntax check failed." }

Write-Host "[2/7] Building build\octans-cli.exe (Headless Release -Os)..."
$cliArgs = @("-municode", "-std=c11", "-Os", "-Wall", "-Wextra", "-Werror", "-ffunction-sections", "-fdata-sections", "-Iinclude") +
           $coreSources + $engineSources + @("cli\main.c", "-o", "build\octans-cli.exe", "-Wl,--gc-sections", "-s") + $backendLibs
& clang @cliArgs
if ($LASTEXITCODE -ne 0) { throw "Failed to build build\octans-cli.exe." }

Write-Host "[3/7] Building & running build\test_engine.exe..."
& clang -std=c11 -O1 -Wall -Wextra -Werror tests\test_cli_rules.c -luser32 -o build\test_cli_rules.exe
if ($LASTEXITCODE -ne 0) { throw "CLI rule test compilation failed." }
& .\build\test_cli_rules.exe
if ($LASTEXITCODE -ne 0) { throw "CLI rule tests failed." }

& .\tests\check_protocol_compat.ps1
$testArgs = @("-std=c11", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-Iinclude", "-DOCTANS_DIAG_OBSERVER") +
            $coreSources + $engineSources + @("app\capture.c", "tests\test_engine.c", "-o", "build\test_engine.exe") + $backendLibs
& clang @testArgs
if ($LASTEXITCODE -ne 0) { throw "Failed to build build\test_engine.exe." }

& .\build\test_engine.exe
if ($LASTEXITCODE -ne 0) { throw "Unit tests failed." }

# Exercise audio-control and standard HID fallbacks without opening hardware.
& clang -std=c11 -O1 -Wall -Wextra -Werror -Iinclude tests\test_misiom_io.c `
    engine\merge.c engine\frame.c -lcfgmgr32 -o build\test_misiom_io.exe
if ($LASTEXITCODE -ne 0) { throw "Misiom test compilation failed." }
& .\build\test_misiom_io.exe
if ($LASTEXITCODE -ne 0) { throw "Misiom tests failed." }

Write-Host "`n[4/7] Building build\liboctans_ui.a (Native Direct2D/DComp UI)..."
$uiFlags = @(
    "-std=c++17", "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics",
    "-Wall", "-Wextra", "-Wshadow",
    "-DUNICODE", "-D_UNICODE", "-DWIN32_LEAN_AND_MEAN", "-DNOMINMAX",
    "-Iinclude", "-Iui"
)
if ($DebugBuild) {
    $uiFlags += @("-O0", "-g")
} else {
    $uiFlags += @("-Oz", "-ffunction-sections", "-fdata-sections")
}

& clang++ @uiFlags -nostdlib++ tests\test_alert.cpp -o build\test_alert.exe
if ($LASTEXITCODE -ne 0) { throw "Alert test compilation failed" }
& .\build\test_alert.exe
if ($LASTEXITCODE -ne 0) { throw "Alert tests failed" }

$uiObjs = @()
foreach ($src in $uiSources) {
    $name = [System.IO.Path]::GetFileNameWithoutExtension($src)
    $objPath = "build\obj_ui\$name.o"
    & clang++ @uiFlags -c $src -o $objPath
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed for $src" }
    $uiObjs += $objPath
}

$libOut = "build\liboctans_ui.a"
if (Test-Path $libOut) { Remove-Item -Force $libOut }
& llvm-ar rcs $libOut @uiObjs
if ($LASTEXITCODE -ne 0) { throw "Archive failed for $libOut" }

& clang++ @uiFlags -nostdlib++ "-Wl,--gc-sections" tests\test_settings_layout.cpp $libOut -lhid @uiLibs -o build\test_settings_layout.exe
if ($LASTEXITCODE -ne 0) { throw "Settings layout test compile failed" }
& .\build\test_settings_layout.exe
if ($LASTEXITCODE -ne 0) { throw "Settings layout test failed" }

Write-Host "[5/7] Building build\Octans.exe (Combined Tray App)..."
$resObj = "build\obj_app\octans_res.o"
& windres -I app -I assets app\octans.rc -O coff -o $resObj
if ($LASTEXITCODE -ne 0) { throw "Resource compilation failed for app\octans.rc" }

$cFlags = @("-std=c11", "-Wall", "-Wextra", "-Werror", "-Iinclude", "-DOCTANS_DIAG_OBSERVER")
if ($DebugBuild) {
    $cFlags += @("-O0", "-g")
} else {
    $cFlags += @("-Oz", "-ffunction-sections", "-fdata-sections")
}

$appObjs = @($resObj)
foreach ($src in ($coreSources + $engineSources + @("app\capture.c", "app\app_main.c"))) {
    $name = [System.IO.Path]::GetFileNameWithoutExtension($src)
    $objPath = "build\obj_app\$name.o"
    & clang @cFlags -c $src -o $objPath
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed for $src" }
    $appObjs += $objPath
}

# Exercise the real worker scan with simulated hardware, isolated from the
# parser tests and from the user's profile. Only this test binary wraps I/O.
$scanMocks = @("merge_apply", "usb_battery", "hid_enumerate_checked", "hotplug_changed", "proto_query_iface_ex", "bt_enumerate", "rose_query", "airpods_poll",
               "xinput_enumerate_except", "broad_scan_unknowns",
               "hid_open", "hid_get_feature", "hid_write_output", "hid_close", "hid_set_input_buffers", "hid_drain", "hid_write_output_intr", "hid_write_output_intr_only",
               "hid_write_output_intr_timed", "hid_set_output_timed", "hid_read_input")
# Keep the real Misiom inventory and fallbacks, substituting only the Win32 transport.
$scanArgs = $cFlags + @("-DOCTANS_SCAN_TEST", "tests\test_device_scan.c", "tests\scan_engine.c",
                       "tests\test_misiom_io.c", "-o", "build\test_device_scan.exe") +
            @($appObjs | Where-Object { $_ -ne $resObj -and $_ -notlike "*\app_main.o" -and $_ -notlike "*\engine.o" -and $_ -notlike "*\misiom.o" }) +
            @($scanMocks | ForEach-Object { "-Wl,--wrap=octans_$_" }) + $backendLibs
& clang @scanArgs
if ($LASTEXITCODE -ne 0) { throw "Device scan test compilation failed." }
& .\build\test_device_scan.exe
if ($LASTEXITCODE -ne 0) { throw "Device scan tests failed." }

$linkFlags = @("-mwindows", "-municode", "-nostdlib++", "-Wl,--gc-sections")
if (-not $DebugBuild) {
    $linkFlags += @("-Wl,--icf=safe", "-Wl,-s")
}
$allLibs = ($backendLibs + $uiLibs) | Select-Object -Unique
& clang++ @linkFlags @appObjs $libOut @allLibs -o "build\Octans.exe"
if ($LASTEXITCODE -ne 0) { throw "Link failed for build\Octans.exe" }
Write-Host "`n[6/7] Checking binary footprints..."
$cliItem = Get-Item "build\octans-cli.exe"
$appItem = Get-Item "build\Octans.exe"
Write-Host ("  build\octans-cli.exe : {0} bytes ({1} KB)" -f $cliItem.Length, [math]::Round($cliItem.Length / 1024.0, 1))
Write-Host ("  build\Octans.exe     : {0} bytes ({1} KB)" -f $appItem.Length, [math]::Round($appItem.Length / 1024.0, 1))

Write-Host "[7/7] Checking DLL imports (offline & zero non-system dependencies)..."
foreach ($bin in @("build\octans-cli.exe", "build\Octans.exe")) {
    Write-Host "  $bin imports:"
    $imports = & llvm-objdump -p $bin | Select-String "DLL Name:"
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to inspect PE imports for $bin!"
    }
    $imports | ForEach-Object { Write-Host ("    " + $_.Line.Trim()) }
    if ($bin -like '*octans-cli.exe' -and $imports -match 'shell32\.dll') {
        throw "Unexpected SHELL32.dll dependency in the headless CLI."
    }
    if ($imports -match "ws2_32|winhttp|wininet|d3d11|dxgi|dcomp|oleacc|libstdc\+\+|libgcc|tdh\.dll") {
        throw "Forbidden network, ETW, COM, or C++ runtime DLL imported by $bin!"
    }
}

Write-Host "`nALL BUILD & VERIFICATION CHECKS PASSED." -ForegroundColor Green
