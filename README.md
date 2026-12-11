# Fate Injector
The Fate Client themed UWP app DLL Injector.

Latest Injector [Download](https://github.com/fligger/FateInjector/releases/latest/download/FateInjector.exe)

Get Fate Client DLL on the Fate Client [Repository](https://github.com/fligger/FateClient)

#### Because PC viruses may use simular code to infect computers this might get reconized as a virus. 
#### BUT this injector does not contain any viruses! Feel free to check the source!

## Features:
- Auto Inject
- Automaticly adds the "All Applications Packages" Permission to the dll so UWP apps can load the dll.
- For manual **Inject**, enter the process ID in **PID** to override the EXE name. Clear **PID** to select by name and enable **Auto Inject**.

Scuffed Youtube Devlog (Version 0.9) [here](https://www.youtube.com/watch?v=_50QBD4pKEs&list=PLVRYtYhvPXj5J6IwIFAAFO8CrpgmsLFki&index=4)

## Build locally

Install **CMake 3.20 or later**, **Ninja**, and **LLVM-MinGW**. CMake and Ninja
must be on `PATH`; wxWidgets is included in the source tree. From the project
directory in a Windows command prompt:

```bat
scripts\Build.bat all
scripts\Build.bat ARM32 "C:\llvm-mingw" 4
scripts\Clean-Cache.bat ARM32
```

`Build.bat` accepts `x64`, `x86`, `ARM32`, `ARM64`, or `all` (the default).
The optional second and third arguments select the LLVM-MinGW installation
and the number of build jobs. The compiler path defaults to `LLVM_MINGW_ROOT`,
then `scripts\llvm-path.txt` (or the older root `llvm-path.txt`), then
`C:\llvm-mingw`. Two build jobs are used by default.
From PowerShell, use `.\scripts\Build.ps1` and `.\scripts\Clean-Cache.ps1`,
with `-Target`, `-LlvmRoot`, and `-Jobs` as applicable.

| Target | Release executable |
| --- | --- |
| `x64` | `bin\fateInjector_x64.exe` |
| `x86` | `bin\fateInjector_x86.exe` |
| `ARM32` (ARMv7) | `bin\fateInjector_ARM32.exe` |
| `ARM64` (AArch64) | `bin\fateInjector_ARM64.exe` |

Each executable links wxWidgets and the LLVM C++ runtime statically. The build
checks the PE machine type before copying the EXE into `bin`. Intermediate
files are kept in `build\<target>` for incremental builds. `Clean-Cache.bat`
accepts the same targets and removes the selected intermediate directories
without deleting the Release EXEs. Pass `-WhatIf` to see which caches it would
remove.

### Windows 7 (x86)

The x86 target compiles both Fate Injector and wxWidgets with
`WINVER=0x0601` and `_WIN32_WINNT=0x0601`. `bin\fateInjector_x86.exe` uses
PE console subsystem version 6.1. The current LLVM-MinGW toolchain still
imports the Windows Universal CRT, so this build targets **Windows 7 SP1
with the [Universal CRT update](https://support.microsoft.com/help/2999226)**.
The UCRT imports were checked against the SDK 10.0.10240 x86 redistributable.
Startup on Windows 7 itself has not been tested.

## Troubleshooting:
VCRUNTIME140_1.dll not found:
1. Go to https://support.microsoft.com/en-us/help/2977003
2. Scroll down and download the x64: vc_redist.x64.exe
3. Run the exe and install it
4. Fate Injector should open now

#### This project uses [wxWidgets](https://wxwidgets.org).
