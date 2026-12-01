# Using the editor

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

1. Download the current EXE, then open `Vortex_BIOS_Editor_v2.2.0_Prototype.exe`.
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


Keep an original export separately. A successful overwrite does not retain a backup. VALUE text is not checked against firmware numeric ranges.
