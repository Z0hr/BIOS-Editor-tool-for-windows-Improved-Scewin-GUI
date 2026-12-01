# Verification

## Automated checks

- v2.2.0 passed 27,068 native assertions with AddressSanitizer and UndefinedBehaviorSanitizer. Explicit allocation tracking ended at zero live allocations. LeakSanitizer was unavailable.
- Each version transition compared 504 config cases and 15 vendor outputs. The 2.1 to 2.2 comparison additionally checked 200 document cases. No mismatches were recorded.
- Vendor fixtures covered ASRock, ASUS, Gigabyte, MSI, and a newer ASUS export. Full, Changes Only, and restored output were compared. Private input files are not distributed.
- Injected failures covered partial and zero writes, write errors, flush/close/replacement failures, document/config allocations, and value undo recovery.
- Search comparisons covered 10,000 cases against the previous matcher.
- v2.2 copy tests covered lengths 0 through 2,048, embedded zeros, termination, allocation failure, overflow rejection, and scan counts.
- Windows x64 app and self-test cross-builds passed MinGW-w64 GCC 14.2.0 with `-Wall -Wextra -Werror`. GCC static analysis reported no diagnostics. MSVC was not verified.

The assertion count includes repeated cases. It does not represent 27,068 GUI workflows. Native adapters do not establish real Windows encoding, file replacement, control drawing, or behavior on stripped-down installs.

## Windows status

On December 1, 2026, I reported that I tested v2.2.0 and it worked well. That report did not specify every scenario below, so these remain a useful release checklist:

- Open/Save cancellation, dropdown and quick-button edits, value editing, search clearing, scrolling, resizing, and unsaved-close prompts.
- Default and custom configs, repeated application, Revert Selected, Undo Config, and Undo All.
- Full and Changes Only saves followed by reopening and checking markers, codes, comments, and line endings.
- Real UTF-8, UTF-8 BOM, UTF-16LE, and ANSI round trips.
- Long-label control allocation failure, destination permission errors, and relevant checks on a stripped-down Windows install.

## Known limits

No retained backup is made after a successful overwrite. Ambiguous existing selection markers and arbitrary VALUE text remain accepted. Firmware numeric ranges are not validated. Dropdown insertion failures, hostile interference with temporary-file paths, overlong formatting paths, and a distinct GetMessage error exit remain open review items.

The benchmark JSON records the direct 2.0 versus 2.2 comparison. Timings use native adapters, warm repeated operations, and GCC optimization. They do not establish Windows process RAM, disk durability, or gaming performance.
