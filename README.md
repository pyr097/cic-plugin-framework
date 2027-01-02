# CIC Plugin Framework (CFW)

> **This version** is made and maintained by [pyr097](https://github.com/pyr097), with Claude. It is based on the
> [original](https://github.com/josemalm32/cic-plugin-framework) by josemalm32.

**Run your own apps on the original BMW CIC HIGH screen.** Install them from a USB stick, open them from the BMW menus and
drive them with the iDrive controller. No phone, no laptop, no server.

CFW adds **Settings > CIC Plugins** to the CIC (QNX 6.3, SH4). Each app gets its own entry in the BMW menu it chooses, such as Vehicle
information or Multimedia. Apps can draw native BMW screens, use their own graphics, start with the car and read the car's
control units.

![CFW: boxes for Performance, Diagnostics, Service, xDrive, Plugins and Settings](docs/images/home.png)

> [!TIP]
> **Recommended way to install:** [BMW CIC USB Suite](https://github.com/pyr097/bmw-cic-usb-suite), a Windows app that makes the USB stick for you. [How](#recommended-bmw-cic-usb-suite)

**See what it can run:** Performance, Diagnostics, Service and xDrive, in [apps for CFW](#apps-for-cfw).

## What's new:

This is a **fork of [josemalm32/cic-plugin-framework](https://github.com/josemalm32/cic-plugin-framework)**, based on version
0.12.7; this is **0.12.7 Release 6**. Compared with the original:

**Look**

- **CFW opens with boxes**: one for each of its apps that is installed, and Plugins and Settings. BACK from an app returns to the boxes.
- **Plugins** and **Settings** with a list on the left and a panel on the right, in the same design as the apps.
- The ready-made components for apps with their own graphics, and the progress screen of the USB installer, use the same colours.

**Functions**

- **Settings > CIC Plugins** opens the boxes straight away. BACK from them shows the CFW menu, and BACK again returns to the settings.
- **Plugins** has every installed app and the new ones on the stick, with Open, Update, Install, Turn off, Autostart and Remove.
- **Plugins in the BMW menus** can be switched off: then the apps open from CFW only.
- Removing an app and restarting the CIC ask for a second press.
- **German, French, Italian, Dutch, Portuguese, Polish and Russian** as well as English and Spanish, in the manager and in the BMW lists of CFW.
- New **Language** setting. On Auto, CFW follows the CIC, and uses English when the CIC is in any other language.
- **Autostart** with the CIC can be switched on or off for each app.
- An app can be **turned off** without removing it.
- **Copy logs to USB** from the settings.
- **About** page: version, free space, apps installed and running, and apps closed by an error.
- **Faster drawing**: CFW measures whether the graphics chip of the CIC copies the picture faster than the processor, and uses the faster way.
- **An app that needs the car for itself gets it at once**: CFW closes its shared connection, and the other apps read again when it is done. xDrive uses this to switch.
- **A window while the manager works** on installing, updating, removing or copying logs, which says at the end if it worked.
- The USB installer checks the free space on the hard disk of the CIC first, and changes nothing when it is full.
- **Service functions**: an app may reset service items, register a battery and reset learned values. CFW knows the exact requests and refuses every other write.
- **An app that is slow while the CIC starts stays open**: CFW waits up to 20 seconds for a picture instead of closing it after 8.
- The USB installer is in English only.

The version number is that of the original. Apps made for CFW 0.12.0 need no changes. [Performance](https://github.com/pyr097/cic-live-monitor) (Live Monitor until now) from 0.9.7 Release 11 on, with
Diagnostics and Service, needs **this** CFW: the original one does not have what they use and refuses them. 0.9.7 Release 12 needs **0.12.7 Release 6** or later. This version is tested on a PC and in a car: a **BMW E92 330d from 2010** (N57)
with CIC HIGH. Compatibility with other cars and CIC versions comes from the
original project.

## Highlights

- **One stick installs everything**: CFW and the apps on it, without a PC in the car.
- **Up to sixteen app entries** in the BMW menus, in the section each app asks for.
- **Isolated apps** run in a process of their own: a crash ends the app, not the BMW interface.
- **Shared diagnosis**: one connection to the control units serves every app at the same time.
- **Little in flash**: under 16 KiB. Everything else lives on the HDD and is updated without touching flash.
- **A free compiler** is enough to write an app, with an SDK that includes a template and tools.
- English, Spanish, German, French, Italian, Dutch, Portuguese, Polish and Russian, following the CIC language or set by hand.

## The screen of CFW

Open **Settings > CIC Plugins**: the boxes open. An app has its box as soon as it is installed. Without any app there are only two:

| With Performance and xDrive installed | Without any plugin |
| --- | --- |
| ![Boxes for Performance, Diagnostics, Service, xDrive, Plugins and Settings](docs/images/home.png) | ![Two boxes: Plugins and Settings](docs/images/home-empty.png) |
| **Plugins: one that has an update** | **Plugins: a new one on the USB stick** |
| ![List of the plugins and the page of Performance](docs/images/manager-detail.png) | ![A plugin on the USB stick with its Install button](docs/images/manager-usb.png) |
| **Settings** | **Remove asks again** |
| ![Language, plugins in the BMW menus, logging, logs, restart, about](docs/images/manager-settings.png) | ![Remove: press again](docs/images/manager-remove.png) |

Press a box to open it. BACK from an app returns to the boxes. BACK from the boxes shows the short CFW menu, and BACK again the settings of the CIC.

While an app is installed, updated or removed, or the logs are copied, a window asks you to wait, and then it says if it worked:

| While it works | When it is done |
| --- | --- |
| ![Window with a moving bar: Updating, please wait](docs/images/manager-window.png) | ![Window: Installed, with an OK button](docs/images/manager-window-done.png) |

*Pictures rendered on a PC from the code of CFW, with sample apps.*

On the page of an app:

- **Open.** The same as its box. Apps that have no box of their own open from here or from their BMW menu entry.
- **Turn off / Turn on.** An app that is turned off stays installed but does not open or start.
- **Autostart: on / off.** The app starts in the background when the car does. Performance uses it for its pop-ups, and Diagnostics goes with it to
  record the particulate filter.

In **Settings**:

- **Plugins in the BMW menus: on / off.** Off takes the entries of the apps out of Vehicle information and the other BMW menus. CFW stays in Settings.
- **Copy logs to USB** puts the logs in `CFW_LOGS` on the stick.
- **About CFW** shows the version, the free space and which apps closed because of an error.

**BMW list instead of the full screen:** put an empty file named `cicfw-classic` in the root of the USB stick, and keep the stick
in. Use it too if the full screen does not open.

## Languages

| Italian | German |
| --- | --- |
| ![The boxes in Italian](docs/images/manager-italian.png) | ![Settings in German](docs/images/manager-german.png) |
| **Russian** | **Polish** |
| ![The boxes in Russian](docs/images/manager-russian.png) | ![Installed apps in Polish](docs/images/manager-polish.png) |
| **Portuguese** | **Dutch** |
| ![Settings in Portuguese](docs/images/manager-portuguese.png) | ![Installed apps in Dutch](docs/images/manager-dutch.png) |

Each press on **Settings > Language** changes to the next one: Auto, English, Spanish, German, French, Italian,
Dutch, Portuguese, Polish, Russian. The same row is in the BMW list of **Settings > CIC Plugins**. The choice is remembered.

- It changes the texts of CFW only. Each app has its own language: Performance, for example, has the same setting.
- On the screen of CFW, Spanish, German, French and Italian are written without accents. Dutch, Portuguese, Polish and Russian
  have all their letters.
- The BMW lists are drawn by the CIC with its own font, which may not have every letter. In Polish they are written without the
  Polish accents. In Russian they are in Russian when the CIC itself is in Russian, and in English on any other CIC.
- The entries of apps and CFW in the BMW menus, and the texts of the USB installer (English), do not change.

## Apps for CFW

| App | What it does |
|---|---|
| [Performance](https://github.com/pyr097/cic-live-monitor) | live engine data on the whole screen: boost, power, temperatures, acceleration times, charts |
| Diagnostics, [in the same ZIP](https://github.com/pyr097/cic-live-monitor#diagnostics) | fault codes of every control unit, particulate filter (DPF), engine check, intake and EGR, gearbox |
| Service, [in the same ZIP](https://github.com/pyr097/cic-live-monitor#service) | reset service items, register a new battery, reset learned values of engine, gearbox and transfer case |
| [xDrive](https://github.com/pyr097/cic-xdrive) | switch xDrive off and on, watch the transfer case and clear DSC faults |

| Performance: live engine data | Diagnostics: fault codes |
| --- | --- |
| [![Performance: power and torque gauges](https://raw.githubusercontent.com/pyr097/cic-live-monitor/main/docs/images/drive-gauges.png)](https://github.com/pyr097/cic-live-monitor) | [![Diagnostics: fault codes of the engine](https://raw.githubusercontent.com/pyr097/cic-live-monitor/main/docs/images/faults-list.png)](https://github.com/pyr097/cic-live-monitor#fault-codes) |
| **Diagnostics: particulate filter** | **xDrive: switch it off and on** |
| [![Diagnostics: particulate filter](https://raw.githubusercontent.com/pyr097/cic-live-monitor/main/docs/images/dpf.png)](https://github.com/pyr097/cic-live-monitor#particulate-filter-dpf) | [![xDrive: main page](https://raw.githubusercontent.com/pyr097/cic-xdrive/main/docs/images/main.png)](https://github.com/pyr097/cic-xdrive) |

CFW and each app have a ZIP of their own. Extract them to the root of the same USB stick and it installs everything. The apps can run
at the same time: CFW shares one diagnosis connection between them.

Also for the CIC, without CFW: **[Android Auto](https://github.com/pyr097/bmw-cic-androidauto)** and **[CarPlay](https://github.com/pyr097/bmw-cic-mmi)**, by cable or wireless. Each needs a stick of its
own, apart from CFW.

**[USB Suite](https://github.com/pyr097/bmw-cic-usb-suite)**, a Windows app, makes the stick for any of these projects, always with the latest versions.

## Installation

Needs `REMOTE_HMI=aktiv` coded in the HMI. Without it the CIC shows no plugin menus.

### Recommended: BMW CIC USB Suite

[BMW CIC USB Suite](https://github.com/pyr097/bmw-cic-usb-suite) is a free app for Windows 10 and 11 that makes the stick for you, always with the latest
version. Nothing to extract, and nothing to install on the PC.

[![USB Suite: CFW with Live Monitor and xDrive](https://raw.githubusercontent.com/pyr097/bmw-cic-usb-suite/main/docs/images/install.png)](https://github.com/pyr097/bmw-cic-usb-suite)

1. **[Download BMW-CIC-USB-Suite.exe](https://github.com/pyr097/bmw-cic-usb-suite/releases/latest/download/BMW-CIC-USB-Suite.exe)** and open it. If Windows says it protected your PC, press
   **More info > Run anyway**: the app is not signed.
2. Choose **CFW + Plugins** and turn **Live Monitor** and **xDrive** on or off. CFW is always included.
3. Insert a USB stick, tick the red box and press **Erase and make stick**. **Everything on the stick is erased.**
4. With the CIC fully started, insert the stick and leave it in until the CIC restarts by itself. Then open **Settings > CIC Plugins**.

To remove CFW, make a stick in the **Uninstall** tab of the app. You choose whether the apps and their data go too.

### By hand, with the ZIP

1. Extract `CFW-<version>-usb.zip` of the [latest release](https://github.com/pyr097/cic-plugin-framework/releases/latest) at the root of a FAT32 stick.
2. Insert it with the CIC running. The CIC reboots when done.
3. The apps on the stick are installed too. Each one appears in its BMW section, for example **Vehicle information**.
   Add, update or remove apps later in **Settings > CIC Plugins**.

Updating from CFW 0.12.x, original or fork, works the same way. Keep the USB stick of the version you have now: inserting it puts
that version back.

Details: [installing CFW](docs/user/install.md) · [using CFW](docs/user/using-cfw.md)

## iDrive controls

| Action | Control |
| --- | --- |
| Move through the boxes, a list or the buttons | Turn, or move the controller |
| Open an app, press a button, change a setting | Press |
| Go up a level or leave | Back |

## How it works

<p align="center"><img src="docs/images/architecture.svg" width="95%" alt="CFW architecture"></p>

| Part | Where | Role |
|---|---|---|
| Bootstrap `CFW.so` | flash, under 16 KiB | connects HmiMain to CFW; one binary serves Settings and every app entry |
| App entries `R00`..`R15` | a 0.5 KiB manifest in flash, XML on the HDD | one BMW menu entry per app |
| Runtime `runtime.so` | HDD | menus and their languages, app catalog, installer, native modules, BMW adapter, logs |
| Diagnosis service `cfwdiagd` | HDD, own process | one connection to the control units, shared by all the apps |
| Screen of CFW | part of `cicfw-app` on the HDD, own process | the boxes, the plugins and the settings; `runtime.so` does the installing and removing |
| Isolated apps | `app.so` on the HDD, own process | BMW lists and pages, notices, graphics (LVGL), diagnosis; built with a free GCC |
| Native apps | `.so` on the HDD, loaded in HmiMain | BMW lists and pages, events, car data |
| Exec apps | own process on the HDD | own graphics (LVGL), services, diagnosis |

Everything that changes lives on the HDD and is updated without touching flash. More in [architecture](docs/design/architecture.md).

## Write an app

An app is a folder with a `plugin.ini` and its program. There are three types:

| `type` | Runs in | Compiler | Choose it for |
|---|---|---|---|
| `app` | its own process | free SH4 GCC (Docker image in the SDK) | new apps: a crash ends the app, not the BMW interface |
| `native` | HmiMain | QNX 6.3 | code that needs the BMW interface itself |
| `exec` | its own process | QNX 6.3 | existing programs and own renderers |

`python cfw.py new --kind app` from the SDK creates an isolated app ([guide](sdk/docs/apps.md)). A native one starts like this:

```ini
[plugin]
id=my-app
name=My App
version=1.0.0
type=native
lib=my_app.so
menu=VehicleInformation
```

A native module exports `cicfw_module_query` and fills a list, reacts to presses and can open BMW pages or fullscreen:

```c
#include "cicfw/module.h"

static int rows(void *self, char rows[][CICFW_ROW_MAX], int max)
{
    snprintf(rows[0], CICFW_ROW_MAX, "Hello from CFW");
    return 1;
}
```

Start here: [writing a plugin](docs/develop/plugins.md), then [isolated apps](docs/develop/apps.md), [BMW page](docs/develop/bmw-page.md),
[graphics and input](docs/develop/graphics-input.md) and the [agent SDK](docs/develop/agent-sdk.md) (`out/CFW-sdk.zip`, a
template project with tools).

### Car diagnosis from the CIC

Apps use the [shared service](docs/develop/moip-api.md#shared-service), which queues their requests over one connection. A tool can also open
a connection of its own:

```c
#include "cicfw/diag.h"

CicFwMoip m; CicFwDiagFrame reply; unsigned nrc;
if (!cicfw_moip_open(&m, 0, cicfw_clock_ms() + 10000u)) {
    unsigned char req[] = { 0x1A, 0x80 };                    /* KWP identification */
    if (cicfw_diag_query(&m, 0x12 /* DDE */, req, sizeof req, &reply, &nrc, 3000, 5000) == 0)
        /* reply.bytes[0] == 0x5A */;
    cicfw_moip_close(&m);
}
```

Read-only allowlist plus clear-all-DTC and a fixed list of service functions, no cable. See the [MOIP API](docs/develop/moip-api.md).

## Building

Requirements: Python 3.10+, a host GCC and the QNX 6.3 SH toolchain (`ntosh-*-3.3.5`, `QNX_HOST`/`QNX_TARGET`, default
`C:/QNX630`).

```powershell
python tools/build_lvgl.py --host   # host LVGL and UI libraries (needed by the tests)
python tools/build_ui.py --host
python tools/run_host_tests.py      # host tests
python tools/build_gfx.py           # graphics provider and installer splash
python tools/build.py               # bootstrap, runtime, USB package, SDK
```

Output in `out/` (not in Git):

| File | Content |
|---|---|
| `out/CFW-<version>-usb.zip` | the installer: extract at the root of a FAT32 stick |
| `out/CFW-sdk.zip` | SDK for app developers |
| `out/pkg/` | flash, HDD and USB trees |
| `out/receipt.txt` | sizes and SHA-256 of every file |

The build checks the SH4 ELF files, the XML descriptors and the flash budget, and never deploys to a car.

## Repository

```text
include/cicfw/       public C headers: app.h, module.h, runtime.h, gfx.h, ui.h, lvgl.h, diag.h, diagc.h
src/bootstrap/       flash bootstrap and loader
src/runtime/         runtime: menus, languages, catalog, modules, BMW adapter, logs
src/app/             host process and supervisor of isolated apps, the screen of CFW
src/gfx/             graphics provider, LVGL renderer, installer splash
src/diag/            shared diagnosis service, its client, MOIP transport and the moipq tool
src/tools/           cfwtool (installer helper)
packaging/           flash XML and manifest, USB installer, HDD scripts
sdk/                 agent SDK sources (exported to out/CFW-sdk.zip)
examples/            native demo, isolated app demo and emulator labs
tests/host/          host tests
tools/               build and check scripts
docs/                documentation (index: docs/README.md)
```

All documentation: [docs/README.md](docs/README.md) · [Changelog](docs/changelog.md) · Project rules: [AGENTS.md](AGENTS.md)

## License

[PolyForm Noncommercial 1.0.0](LICENSE.md): free to use, modify and share for noncommercial purposes. For commercial use
(sales, paid installations, bundling with a paid product or service) contact [josemalm32](https://github.com/josemalm32).
Attribution and third-party terms: [NOTICE.md](NOTICE.md). This fork is distributed under the same license.

## Credits

- Original project: [cic-plugin-framework](https://github.com/josemalm32/cic-plugin-framework) by
  [josemalm32](https://github.com/josemalm32).
- The look follows the fork of [cic-live-monitor](https://github.com/josemalm32/cic-live-monitor), also by josemalm32.
- [Jpo805](https://github.com/Jpo805) wrote the disk space check of the installer.
- [tdottlaps](https://github.com/tdottlaps) wrote the faster drawing and found why an app could be closed while the CIC starts.
- Graphics use [LVGL](https://lvgl.io) and its Montserrat font.
