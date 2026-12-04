param(
    [string]$WebView2Sdk,
    [string]$BuildDirectory,
    [string]$TestWorkspace,
    [switch]$RunTests
)
$ErrorActionPreference = 'Stop'
$projectRoot = $PSScriptRoot
if (!$BuildDirectory) { $BuildDirectory = Join-Path $projectRoot '.build' }
$BuildDirectory = [IO.Path]::GetFullPath($BuildDirectory)
$binaryDir = Join-Path $projectRoot 'bin'
$sourceDir = Join-Path $projectRoot 'src'
$version = '1.0.4370.26'
$expectedHash = '1C0DACAC84B70109B3FD42F90C53A0BA942ABC3A87590D7A4E0CCD86E4A06CF4'
New-Item -ItemType Directory -Force -Path $BuildDirectory,$binaryDir | Out-Null
if (!$WebView2Sdk) {
    $WebView2Sdk = Join-Path $BuildDirectory ('webview2-' + $version)
    $archivePath = Join-Path $BuildDirectory ('webview2-' + $version + '.zip')
    if (!(Test-Path -LiteralPath $archivePath)) {
        Invoke-WebRequest -Uri "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$version/microsoft.web.webview2.$version.nupkg" -OutFile $archivePath
    }
    if ((Get-FileHash -LiteralPath $archivePath -Algorithm SHA256).Hash -ne $expectedHash) { throw 'WebView2 package hash mismatch.' }
    if (!(Test-Path -LiteralPath (Join-Path $WebView2Sdk 'build\native\include\WebView2.h'))) {
        Expand-Archive -LiteralPath $archivePath -DestinationPath $WebView2Sdk -Force
    }
}
$WebView2Sdk = [IO.Path]::GetFullPath($WebView2Sdk)
$headerDir = Join-Path $WebView2Sdk 'build\native\include'
$loader = Join-Path $WebView2Sdk 'build\native\x64\WebView2LoaderStatic.lib'
if (!(Test-Path -LiteralPath (Join-Path $headerDir 'WebView2.h')) -or !(Test-Path -LiteralPath $loader)) { throw 'Invalid WebView2 SDK path.' }
$vswherePath = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (!(Test-Path -LiteralPath $vswherePath)) { throw 'Install Visual Studio 2022 Build Tools with Desktop development with C++ and Windows SDK.' }
$vsRoot = & $vswherePath -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vsRoot) { throw 'MSVC x64 toolchain not found.' }
$devCmd = Join-Path $vsRoot 'Common7\Tools\VsDevCmd.bat'
$batchPath = Join-Path $BuildDirectory 'compile.cmd'
$batch = @"
@echo off
call "$devCmd" -arch=x64 -host_arch=x64 >nul
if errorlevel 1 exit /b 1
cd /d "$BuildDirectory"
rc /nologo /c65001 /I"$sourceDir" /fo app.res "$sourceDir\app.rc"
if errorlevel 1 exit /b 1
rc /nologo /c65001 /I"$sourceDir" /fo launcher.res "$sourceDir\launcher.rc"
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /W4 /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN "$sourceDir\launcher.cpp" "$sourceDir\updater.cpp" launcher.res /Fe:"$projectRoot\BatHoangLauncher.exe" /link /SUBSYSTEM:WINDOWS /MANIFEST:NO /DYNAMICBASE /NXCOMPAT winhttp.lib bcrypt.lib user32.lib gdi32.lib shell32.lib ole32.lib comctl32.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /W4 /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I"$headerDir" "$sourceDir\main.cpp" "$sourceDir\core.cpp" "$sourceDir\ocr.cpp" "$sourceDir\area.cpp" updater.obj app.res /Fe:"$binaryDir\BatHoangManager.exe" /link /SUBSYSTEM:WINDOWS /MANIFEST:NO /DYNAMICBASE /NXCOMPAT "$loader" user32.lib gdi32.lib ole32.lib oleaut32.lib shell32.lib shlwapi.lib comctl32.lib crypt32.lib advapi32.lib version.lib windowsapp.lib normaliz.lib winhttp.lib bcrypt.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /W4 /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN "$projectRoot\tests\core_test.cpp" core.obj ocr.obj /Fe:"$binaryDir\ManagerTests.exe" /link crypt32.lib windowsapp.lib normaliz.lib shell32.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /W4 /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN "$projectRoot\tests\area_test.cpp" area.obj ocr.obj /Fe:"$binaryDir\AreaTests.exe" /link windowsapp.lib normaliz.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /W4 /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN "$projectRoot\tests\updater_test.cpp" updater.obj launcher.res /Fe:"$binaryDir\UpdaterTests.exe" /link /MANIFEST:NO winhttp.lib bcrypt.lib user32.lib shell32.lib ole32.lib
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /W4 /utf-8 /O2 /MT /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN "$projectRoot\tests\updater_fixture.cpp" /Fe:"$binaryDir\UpdaterFixture.exe" /link shell32.lib
if errorlevel 1 exit /b 1
exit /b 0
"@
Set-Content -LiteralPath $batchPath -Value $batch -Encoding oem
& $env:ComSpec /d /c "`"$batchPath`""
if ($LASTEXITCODE -ne 0) { throw "Build failed with exit code $LASTEXITCODE" }
if ($RunTests) {
    if (!$TestWorkspace) { $TestWorkspace = Join-Path $BuildDirectory 'test-data' }
    & (Join-Path $binaryDir 'ManagerTests.exe') ([IO.Path]::GetFullPath($TestWorkspace))
    if ($LASTEXITCODE -ne 0) { throw 'Native tests failed.' }
    & (Join-Path $binaryDir 'AreaTests.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Area tests failed.' }
    & (Join-Path $binaryDir 'UpdaterTests.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Updater unit tests failed.' }
}
Write-Host "Built: $(Join-Path $binaryDir 'BatHoangManager.exe')"
