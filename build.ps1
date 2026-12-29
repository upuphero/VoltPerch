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

$coreSources = @("core\hid_enum.c", "core\hid_dev.c", "core\hid_parse.c", "core\hid_percent.c", "core\hotplug.c",
                 "core\bluetooth.c", "core\ble_adverts.c", "core\gatt.c", "core\xinput.c")
$engineSources = @("engine\frame.c", "engine\hidpp_packets.c", "engine\apple_packets.c",
                   "engine\razer_packets.c", "engine\hidpp.c", "engine\airpods.c",
                   "engine\family_request.c", "engine\merge.c", "engine\engine.c")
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

$backendLibs = @("-lhid", "-lbluetoothapis", "-lsetupapi", "-lcfgmgr32", "-ladvapi32", "-luser32", "-lole32", "-luuid")
$uiLibs      = @("-ld2d1", "-ldwrite", "-ldwmapi", "-lshell32", "-luser32", "-lgdi32", "-lole32", "-ladvapi32", "-lwinmm", "-luuid")

Write-Host "`n[1/7] Checking include/octans_ui_api.h C++ compatibility..."
& clang++ -std=c++17 -fsyntax-only -Wall -Wextra -Werror -x c++ -Iinclude include\octans_ui_api.h
if ($LASTEXITCODE -ne 0) { throw "octans_ui_api.h C++ syntax check failed." }

Write-Host "[2/7] Building build\voltperch-cli.exe (Headless Release -Os)..."
& windres -DVOLTPERCH_CLI -I app app\voltperch.rc -O coff -o build\obj_app\cli_res.o
if ($LASTEXITCODE) { throw 'CLI version resource failed' }
$cliArgs = @("-municode", "-std=c11", "-Os", "-Wall", "-Wextra", "-Werror", "-ffunction-sections", "-fdata-sections", "-Iinclude") +
           $coreSources + $engineSources + @("cli\main.c", "build\obj_app\cli_res.o", "-o", "build\voltperch-cli.exe", "-Wl,--gc-sections", "-s") + $backendLibs
& clang @cliArgs
if ($LASTEXITCODE -ne 0) { throw "Failed to build build\voltperch-cli.exe." }

Write-Host "[3/7] Building & running build\test_engine.exe..."
$testArgs = @("-std=c11", "-O1", "-g", "-Wall", "-Wextra", "-Werror", "-Iinclude") +
            $coreSources + $engineSources + @("tests\test_engine.c", "tests\test_device_scan.c", "-o", "build\test_engine.exe") + $backendLibs
$mockIO = @('octans_hid_enumerate', 'octans_hid_open', 'octans_hid_close', 'hid_has_strength',
            'hid_strength', 'octans_bt_enumerate', 'octans_airpods_poll', 'gatt_poll', 'octans_xinput_enumerate')
$testArgs += @($mockIO | ForEach-Object { "-Wl,--wrap=$_" })
& clang @testArgs
if ($LASTEXITCODE -ne 0) { throw "Failed to build build\test_engine.exe." }

& .\build\test_engine.exe
if ($LASTEXITCODE -ne 0) { throw "Unit tests failed." }

Write-Host "`n[4/7] Building build\libvoltperch_ui.a (Native Direct2D/DComp UI)..."
$uiFlags = @(
    "-std=c++17", "-fno-exceptions", "-fno-rtti", "-fno-threadsafe-statics",
    "-Wall", "-Wextra", "-Wshadow", "-Werror",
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
$errors = @()
foreach ($src in $uiSources) {
    $name = [System.IO.Path]::GetFileNameWithoutExtension($src)
    $objPath = "build\obj_ui\$name.o"
    & clang++ @uiFlags -c $src -o $objPath
    if ($LASTEXITCODE -ne 0) { $errors += $src }
    $uiObjs += $objPath
}

if ($errors.Count) { throw "Compilation failed for $errors" }
$libOut = "build\libvoltperch_ui.a"
if (Test-Path $libOut) { Remove-Item -Force $libOut }
& llvm-ar rcs $libOut @uiObjs
if ($LASTEXITCODE -ne 0) { throw "Archive failed for $libOut" }

& clang++ @uiFlags -nostdlib++ "-Wl,--gc-sections" tests\test_settings_layout.cpp $libOut -lhid @uiLibs -o build\test_settings_layout.exe
if ($LASTEXITCODE -ne 0) { throw "Settings layout test compile failed" }
& .\build\test_settings_layout.exe
if ($LASTEXITCODE -ne 0) { throw "Settings layout test failed" }

& clang++ @uiFlags -nostdlib++ "-Wl,--gc-sections" tests\test_ui.cpp $libOut -lhid @uiLibs -o build\test_ui.exe
if ($LASTEXITCODE) { throw "UI smoke compilation failed" }

Write-Host "[5/7] Building build\VoltPerch.exe (Combined Tray App)..."
$resObj = "build\obj_app\voltperch_res.o"
& windres -I app -I assets app\voltperch.rc -O coff -o $resObj
if ($LASTEXITCODE -ne 0) { throw "Resource compilation failed for app\voltperch.rc" }

$cFlags = @("-std=c11", "-Wall", "-Wextra", "-Werror", "-Iinclude")
if ($DebugBuild) {
    $cFlags += @("-O0", "-g")
} else {
    $cFlags += @("-Oz", "-ffunction-sections", "-fdata-sections")
}

$appObjs = @($resObj)
foreach ($src in ($coreSources + $engineSources + @("app\app_main.c"))) {
    $name = [System.IO.Path]::GetFileNameWithoutExtension($src)
    $objPath = "build\obj_app\$name.o"
    & clang @cFlags -c $src -o $objPath
    if ($LASTEXITCODE -ne 0) { throw "Compilation failed for $src" }
    $appObjs += $objPath
}

$linkFlags = @("-mwindows", "-municode", "-nostdlib++", "-Wl,--gc-sections")
if (-not $DebugBuild) {
    $linkFlags += @("-Wl,--icf=safe", "-Wl,-s")
}
$allLibs = ($backendLibs + $uiLibs) | Select-Object -Unique
& clang++ @linkFlags @appObjs $libOut @allLibs -o "build\VoltPerch.exe"
if ($LASTEXITCODE -ne 0) { throw "Link failed for build\VoltPerch.exe" }
Write-Host "`n[6/7] Checking binary footprints..."
$cliItem = Get-Item "build\voltperch-cli.exe"
$appItem = Get-Item "build\VoltPerch.exe"
Write-Host ("  build\voltperch-cli.exe : {0} bytes ({1} KB)" -f $cliItem.Length, [math]::Round($cliItem.Length / 1024.0, 1))
Write-Host ("  build\VoltPerch.exe     : {0} bytes ({1} KB)" -f $appItem.Length, [math]::Round($appItem.Length / 1024.0, 1))

Write-Host "[7/7] Checking DLL imports (offline & zero non-system dependencies)..."
foreach ($bin in @("build\voltperch-cli.exe", "build\VoltPerch.exe")) {
    Write-Host "  $bin imports:"
    $imports = & llvm-objdump -p $bin | Select-String "DLL Name:"
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to inspect PE imports for $bin!"
    }
    $imports | ForEach-Object { Write-Host ("    " + $_.Line.Trim()) }
    if ($bin -like '*voltperch-cli.exe' -and $imports -match 'shell32\.dll') {
        throw "Unexpected SHELL32.dll dependency in the headless CLI."
    }
    if ($imports -match "ws2_32|winhttp|wininet|d3d11|dxgi|dcomp|oleacc|libstdc\+\+|libgcc|tdh\.dll") {
        throw "Forbidden network, ETW, COM, or C++ runtime DLL imported by $bin!"
    }
}

& .\tests\check_offline.ps1
Write-Host "`nALL BUILD & VERIFICATION CHECKS PASSED." -ForegroundColor Green
