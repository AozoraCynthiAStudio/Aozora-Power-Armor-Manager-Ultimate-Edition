# Building 1.0.2

Use a short Windows checkout path and PowerShell 7. The source archive includes the CommonLibF4 and CommonLibShared code used to compile the plugin in vendor/CommonLibF4. The project used a local CommonLibF4 base recorded as 6643dae with the OG virtual machine interface headers from [the pinned community snapshot](https://github.com/Dear-Modding-FO4/commonlibf4/tree/0cf3f59b773dc13662f5e823ff57521ed738867d). Use the bundled files to preserve this combination.

## Requirements

- Visual Studio with the MSVC x64 C++ toolchain, Windows SDK, xmake 3 or newer and Node.js. Xmake resolves the dependencies specified in the bundled SDK, including spdlog.
- Java 8, Apache Flex SDK with frameworks/libs/player/11.2/playerglobal.swc, and texconv. Make java, xmake, node and texconv available on PATH.
- Caprica with Caprica.exe, FO4_Source and FO4_Papyrus_Flags.flg in the Caprica directory.
- A local copy of Fallout4.esm in your game Data directory. Keep game files out of the repository.

## Commands

Run the following from the project root after replacing the four example paths. Keep the same shell open for all steps.

```powershell
$env:APAM_FALLOUT_MASTER = 'C:\Games\Fallout 4\Data\Fallout4.esm'
./tools/Build-Foundation.ps1 -VisualStudio 'C:\Tools\VisualStudio' -FlexSdk 'C:\Tools\flex-sdk' -CapricaRoot 'C:\Tools\Caprica' -FalloutData (Split-Path $env:APAM_FALLOUT_MASTER)
./tools/Package-Review.ps1
./tools/Package-CHS.ps1
```

The Visual Studio directory must contain Common7/Tools/VsDevCmd.bat. Build-Foundation compiles the core tests, plugin, menus, textures, scripts and ESP. The packaging scripts write MO2 archives to build/releases. The Review archive contains local diagnostics and paths. Keep it private. Publish the EN and CHS packages separately. The test executable and build reports are under build/tests and build/logs.
