# Vortex BIOS Editor

I built this to make working with BIOS settings exports easier to review and repeat. It is a Windows app written in C with the Win32 API. Open an SCEWIN settings export, search for a setting, change its option or value, then save the full file or just the changes.

**Current version: v2.2.0. Previous version: v2.1.0.**

[Download the current Windows EXE](Vortex_BIOS_Editor_v2.2.0_Prototype.exe) · [Read the C source](Vortex_BIOS_Editor_v2.2.0.c) · [Usage and config format](docs/USAGE.md)

## Why I made this

I offer a BIOS optimization service through [VortexFPS](https://vortexfps.com). A settings export can contain thousands of entries. Finding the right setting is only part of the work. I also need to check its available choices, deal with duplicate names, and review exactly what changed before using the result in my workflow.

I wanted a tool that made that process more consistent without hiding the changes from me. That meant searchable settings, reusable rules, manual editing, and undo all needed to work together. A config should skip a setting it cannot match rather than guess which entry I meant.

I use a version of this editor in my VortexFPS service workflow. This repository contains the public editor and a small example config. It is not the entire service version. The proprietary configurations I created for my service are kept private, along with some versions that contain them. The version gaps are intentional.

## What it does

- Searches setting names, help text, current values, defaults, option labels, and option codes.
- Edits option settings through a dropdown or quick buttons, and edits value settings directly.
- Applies a default config or a custom config with exact names, preferred labels, and an optional fallback name.
- Handles duplicate entries through SINGLE, FIRST, and ALL modes.
- Supports Revert Selected, Undo Config, and Undo All. A later manual edit takes precedence over that setting's config undo snapshot.
- Saves a full export or only the settings that differ from the opened file.

The app edits text files. SCEWIN export and firmware import happen separately and are not included here.

## Problems I worked through

### The same setting can appear more than once

Applying the same value to every matching name is not always the behavior I want. I added SINGLE mode so the first compatible entry with Auto gets the requested value, while later compatible entries with Auto return to Auto. Entries without Auto and entries offering only Auto/Disabled have their own explicit handling.

I kept FIRST and ALL behavior intact rather than silently changing what an existing config means. Missing settings and unavailable choices are skipped. Auto follows the firmware's behavior, so it does not automatically mean Enabled.

### A save has to finish before it counts as successful

Review and failure tests exposed cases where an export could report success after a zero-byte write, or lose the old destination before the new output finished. Another low-memory path could fall back to an original option line and leave two selected choices in the output.

The newer writer uses one reusable buffer, handles partial writes, and writes a temporary file before replacing the destination. Rendering edited lines directly also removes the allocation fallback that caused the selection issue. I checked failure paths as well as normal output because a file that looks correct on one successful run does not prove the save logic is reliable.

### Undo should still work when an allocation fails

A failed value restore used to discard the snapshot needed to retry it. The snapshot now stays until restoration succeeds. Document and config parsing also reject allocation failures instead of silently accepting incomplete results.

### Fewer allocations do not always mean faster code

I tested a shared allocation arena for source lines. It reduced allocation count but made loading slower in the native benchmark, so it was discarded. The retained changes remove repeated string scans, prepare the search query once, and reduce allocations and write calls during export.

That was a useful lesson for me: measure the actual operation, keep its output the same, and be willing to drop an optimization that does not help.

## Results and verification

A direct native benchmark compared v2.0.0 and v2.2.0 using the same adapters and build flags. Seven interleaved runs per version used 15 loads, 21 exports, and 210 search passes per run.

| Work | v2.0.0 | v2.2.0 | Reduction in time |
| --- | ---: | ---: | ---: |
| Load one document | 8.675 ms | 8.311 ms | 4.2% |
| Full export | 5.780 ms | 2.658 ms | 54.0% |
| Search workload | 574.645 ms | 378.285 ms | 34.2% |

Export allocations fell from 26,230 to 1, and write calls fell from 26,230 to 14 on the same fixture. Retained tracked document payload stayed the same. These are native harness measurements using adapted Windows calls. They are not measured Windows speedups or gaming FPS gains.

The v2.2.0 native suite passed 27,068 assertions under AddressSanitizer and UndefinedBehaviorSanitizer. Comparisons covered config parsing, vendor outputs, undo, search, and injected allocation and write failures. The Windows app and self-test also compiled with MinGW warnings treated as errors.

I tested v2.2.0 on Windows and it worked well in my test. That is a successful user test, not a claim that every control, encoding, motherboard, or Windows installation has been covered. Full interactive checks and testing on stripped-down Windows installs remain separate work. See [verification details](docs/VERIFICATION.md).

## Public version history

| Version | Location | Main change |
| --- | --- | --- |
| 2.0.0 | [Source, EXE, config](versions/2.0.0) | Public five-rule config and SINGLE mode |
| 2.1.0 | [Source, EXE, config](versions/2.1.0) | Buffered exports, failure recovery, stricter text handling, and faster search |
| 2.2.0 | [Current source](Vortex_BIOS_Editor_v2.2.0.c) and [EXE](Vortex_BIOS_Editor_v2.2.0_Prototype.exe) | Fewer redundant string operations and allocation-size guards |

Some intermediate and service-specific versions are omitted because they include proprietary configurations. The original public Python prototype remains in `z0hr_bioseditor_v11.py` for context. The current application is the C version.

## Build and use

The app is one C source file using the Win32 API. No additional application runtime dependency, background service, worker thread, or periodic polling was added. Search uses an edit-triggered 140 ms debounce timer.

With MinGW-w64 GCC on PATH, run `build_mingw.bat`, or compile from the repository root:

```sh
x86_64-w64-mingw32-gcc -std=c11 -O2 -Wall -Wextra -Werror -municode -mwindows -static -s Vortex_BIOS_Editor_v2.2.0.c -o Vortex_BIOS_Editor_v2.2.0_Prototype.exe -lcomctl32 -lcomdlg32 -lgdi32 -ldwmapi -lwbemuuid -lole32 -loleaut32 -luuid -lversion
```

Open the EXE, choose **Open BIOS**, make your edits or apply a config, review the result, then choose **Save Full** or **Changes Only**. The public default contains five rules. See [usage](docs/USAGE.md) for the exact behavior and custom config format.

Keep an original export separately. Saving requires permission to create and replace files in the destination folder. A successful overwrite does not retain a backup, and the editor does not validate a value against the firmware's numeric range.

## What I learned

This project connects the hardware work I do for VortexFPS with software I can inspect, test, and improve. The difficult parts were preserving file details, defining duplicate behavior clearly, and keeping undo and saving reliable when something fails.

It gave me practical experience with C memory ownership, Windows controls, parsing, file output, compatibility testing, and profiling. More than anything, it reinforced that changing code and proving the intended behavior stayed intact are two separate tasks.
