# Using CFW

CFW adds one entry to the CIC settings and one entry per installed app in the BMW section that app chooses.

| Entry | Where | What it shows |
|---|---|---|
| **CIC Plugins** | Settings | the boxes of its apps, and everything about CFW: install and manage apps, language, logs, restart |
| **One per app** (up to sixteen) | the section the app asks for: Multimedia, Vehicle information, Navigation, Radio, Phone, ... | the app itself |

## Settings > CIC Plugins

Choosing **CIC Plugins** opens the screen of CFW with [boxes](#the-boxes). BACK from it shows the short CFW menu below, and BACK
again returns to the CIC settings. With a file `cicfw-classic` on the USB stick, this menu opens instead of the boxes:

| Screen | Rows | On press |
|---|---|---|
| CFW | `Install and manage apps`, `Logging: On/Off`, `Language: ...`, `Restart CIC (apply changes)` when a change needs it (see [below](#when-a-restart-is-needed)) | open the list; toggle logging; next language; restart (asks for a second press) |
| Manage (BMW list) | `+ Name` for each app on the USB that is not installed, then the installed apps (a dot when the USB carries a different version), `« Back` | `+`: install; installed app: Options |
| Options | `Open <name>`, `Update to <version>` (only with a different version on the USB), `Remove <name>`, `« Back` | open, update, remove, back |

### The boxes

![CFW with all its boxes](../images/home.png)

| Box | What it opens |
|---|---|
| Performance, Diagnostics, Service, xDrive | the app, on the whole screen. Each box is there only while its app is installed and turned on. BACK from the app returns to the boxes |
| Plugins | every installed app and the new ones on the USB stick |
| Settings | the settings of CFW |

Turn to move, press to open, BACK to leave.

### Plugins

The apps are on the left, and the page of the chosen one is on the right: its version, the version on the USB stick when it is another one, and whether it is
running. Press to reach its buttons:

| Button | What it does |
|---|---|
| Open | opens the app. For apps without a box of their own this is the way from CFW |
| Install / Update | takes the version on the USB stick |
| Turn off / Turn on | an app that is turned off stays installed but does not open or start |
| Autostart: on / off | the app starts in the background with the car. Only for apps that can. Diagnostics follows Performance until it is changed |
| Remove | asks for a second press |

### Settings

| Row | What it does |
|---|---|
| Language | the next language |
| Plugins in the BMW menus | off hides the entries of the apps in the BMW menus: they open from CFW only. CFW keeps its entry |
| Logging | on or off |
| Copy logs to USB | puts the logs in `CFW_LOGS` on the stick |
| Restart CIC | asks for a second press. It says when a change is waiting for it |
| About CFW | the version, the free space, how many apps are installed and running, and the ones that closed because of an error |

To use the BMW lists instead, keep a USB stick with an empty file `cicfw-classic` in its root inserted.

### Language

`Language` goes through Auto, English, Español, Deutsch, Français, Italiano, Nederlands, Português, Polski and Русский. On Auto, CFW follows the CIC and uses English when
the CIC is in any other language. The choice stays after updating CFW. It does not change the language of the apps.

### Installing an app

A stick with CFW and apps needs no menu: the [USB installer](install.md#app-updates) installs them. To add an app to a CIC that already has CFW:

1. Copy the app folder to `plugins/<id>/` on a USB stick (an app release ZIP already has this layout; it can share the stick with
   the CFW package).
2. Insert the stick and open **Settings > CIC Plugins**.
3. Open **Plugins**, choose the app and press **Install** (BMW list: select `+ Name`). A window with a moving bar stays until it finishes and then says if it worked; press **OK** (BMW list: `Working...`).
4. The app appears in its BMW section a few seconds later. The CIC does not restart.

### When a restart is needed

CFW shows `Restart CIC (apply changes)` only when:

- a **native** app that was already open since the last boot was updated or installed again in another version,
- an update changes the name of the app or its BMW section,
- a BMW menu entry had to be written to flash, for example because the flash was almost full before.

The [USB installer](install.md#app-updates) installs new apps and updates the installed ones by itself when the stick has CFW.
Without it, updating works the same way with **Update** in the page of the app (BMW list: **Options > Update to**). Removing an app keeps only its data folder.

Versions are compared for equality only: a different version on the USB is offered as an update, whether it is newer or older.

## App entries

Each installed app gets its own entry in the BMW section named in its `plugin.ini` (`menu=`):

- A **native** app opens its page directly. iDrive BACK leaves it.
- An **isolated** app (`type=app`) opens its page too, or goes straight to the full screen if it asks for it, as Performance does.
- An **exec** app (own process, own graphics) shows `Open <name>`; the program starts only when you press it.
- The row of a removed app turns grey and disappears the next time the CIC starts.

Entries are refreshed after every install, update or removal. A changed title or section is shown after a restart.
**Plugins in the BMW menus: off** in the settings of CFW hides all of them except that of CFW. An app also opens from its box or its page in CFW.

## Apps that start by themselves

Apps marked `autostart=1` start about 10 seconds after the CIC boots, without opening their menu (for example, a service that
connects to a phone). **Autostart** on the page of the app changes it.

If a broken app makes the CIC reboot:

- Isolated apps (`type=app`, such as BMW Alerts) run apart from the BMW interface. They always start, also after short trips.
- For the other apps CFW stops autostarting after two boots in a row that did not last two minutes, and the CFW label warns
  about it. Installing, updating or deleting any app clears that counter.
- An empty file `cicfw-noautostart` at the root of an inserted USB stick disables autostart while the stick is in.

## Common messages

| Message | Meaning |
|---|---|
| `Name (requires CFW N)` / `CFW update required` | the app needs a newer CFW: update CFW |
| `App update required` | the app is too old for this CFW: update the app |
| `Restart required` | a loaded native app was updated: restart the CIC |
| `Incomplete CFW installation. Reinsert USB.` | some CFW files are missing: run the CFW installer again |
| `Runtime unavailable on HDD` | the HDD is not ready or `runtime.so` is missing: wait, or reinstall CFW |

More: [installation and troubleshooting](install.md).
