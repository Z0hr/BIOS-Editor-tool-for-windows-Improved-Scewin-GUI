# Vortex BIOS Editor v2.0.0

A standalone Windows text editor for SCEWIN / BIOSSettings exports. Open a BIOS text export, search for settings, edit their choices or values, and save a full export or only the changed settings.

Previous version: v1.5.2.

## Included default config

| Setting | Requested value |
| --- | --- |
| Opcache Control | Enabled |
| Streaming Stores Control | Enabled |
| IOMMU | Disabled |
| DF Cstates | Disabled |
| ACP Power Gating | Disabled |

These exact names and choices were checked against the supplied ASRock, ASUS, Gigabyte, and MSI AMD exports. A motherboard brand alone does not guarantee that every BIOS exposes these settings. Missing settings or unavailable choices are skipped.

The default uses `SINGLE` mode:

- The first compatible entry with Auto gets the requested value. Later compatible entries with the same name are set to Auto, including any that were already explicitly enabled or disabled.
- Entries without Auto all get the requested value. They do not consume the first Auto-capable entry's slot.
- Entries with only Auto and Disabled all get Disabled for a disable request, or Auto for an enable request. Auto follows the firmware's behavior; it is not a guarantee of Enabled.
- Unrelated settings keep their existing values.

## Use

1. Extract the ZIP, then open `Vortex_BIOS_Editor_v2.0.0.exe`.
2. Click **Open BIOS** and choose an exported BIOS settings `.txt` file.
3. Edit settings manually, or click **Apply Config...** and choose **Default config (5 settings)**.
4. Review the changes. **Undo Config** restores config changes while preserving later manual edits. **Undo All** restores the opened file's original values.
5. Choose **Save Full** or **Changes Only**. Changes Only includes settings whose values differ from the opened export, so its count may be less than five.

The editor changes text files. It does not read or write live firmware. Firmware export/import tools are separate and are not included.

`config/default.txt` is editable. If it is missing, selecting Default config recreates it from the same five-rule text embedded in the EXE. This is the only bundled config. The program does not search for other configs automatically. The last applied config's results are written to `last_config_report.txt` beside the EXE when that folder is writable.

## Create your own config

For a board-specific settings export, edit the opened file and choose **Changes Only** or **Save Full**.

For a reusable rule config, make a text file with one rule per line and real tab characters between columns:

```text
OPTION	Opcache Control	Enabled|Enable	SINGLE
OPTION	IOMMU	Disabled|Disable	SINGLE
```

The columns are type, exact Setup Question name, target labels, and mode. `|` lists acceptable labels in preference order. Names and option labels are case-sensitive. Type and mode are case-insensitive. Lines starting with `#` are comments.

| Mode | Behavior |
| --- | --- |
| SINGLE | Apply the duplicate-handling policy described above. Options only. |
| FIRST | Apply the first compatible entry other than an Enabled/Disabled-only entry, plus every Enabled/Disabled-only duplicate. Later Auto-capable duplicates keep their current values. |
| ALL | Apply every compatible occurrence. |

`FIRST` is the default when the mode column is omitted. `FIRST` and `ALL` keep their v1.5.2 behavior. `SINGLE` is new in v2.0.0 and explicitly resets later compatible Auto-capable duplicates to Auto.

`VALUE` rules support FIRST or ALL and write the first target as a value. An optional fifth column gives one exact fallback setting name; it is used only if the primary name has no compatible occurrence. A malformed config is rejected before any rules are applied.

Load your file through **Apply Config... > Choose custom config...**. Custom configs are read only when selected.

## Build

The application is one C file with Win32 API calls and no third-party runtime dependencies. The included EXE is a stripped 64-bit Windows GUI build.

Run `build_mingw.bat` with x86_64-w64-mingw32-gcc on PATH, or use:

```sh
x86_64-w64-mingw32-gcc -std=c11 -O2 -Wall -Wextra -municode -mwindows -static -s Vortex_BIOS_Editor_v2.0.0.c -o Vortex_BIOS_Editor_v2.0.0.exe -lcomctl32 -lcomdlg32 -lgdi32 -ldwmapi -lwbemuuid -lole32 -loleaut32 -luuid -lversion
```

From an x64 Visual Studio Developer Command Prompt:

```bat
cl /nologo /O2 /W4 /DUNICODE /D_UNICODE Vortex_BIOS_Editor_v2.0.0.c /Fe:Vortex_BIOS_Editor_v2.0.0.exe /link /SUBSYSTEM:WINDOWS user32.lib kernel32.lib comctl32.lib comdlg32.lib gdi32.lib
```

The release was built with MinGW-w64 GCC 14.2.0. The MSVC command was not tested in this environment.

## Changes from v1.5.2

- Replace the previous bundled preset data and vendor menu with the five-setting default config.
- Add SINGLE mode without changing the FIRST/ALL config format or behavior.
- Rename the buttons to Apply Config and Undo Config; use Config in the change-origin column.
- Keep manual editing, search, undo, full export, changes-only export, and input encoding handling.
- Avoid an incompatible function-pointer cast when loading optional title-bar styling. That styling still skips when unavailable.

No background worker or periodic polling was added. See `VALIDATION.md` for tests and the Windows manual checklist.
