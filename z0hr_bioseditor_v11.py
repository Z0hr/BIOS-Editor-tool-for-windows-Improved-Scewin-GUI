import tkinter as tk
from tkinter import ttk, filedialog, messagebox, scrolledtext
import re
from pathlib import Path
from typing import Optional
from dataclasses import dataclass, field
from datetime import datetime
"""Author: Z0hr"""

# ─── Data Model ────

@dataclass
class SettingBlock:
    """One BIOS setting entry with all parsed metadata."""

    raw_lines:          list[str]  = field(default_factory=list)
    setup_question:     str        = ""
    help_string:        str        = ""
    token:              str        = ""
    offset:             str        = ""
    width:              str        = ""
    bios_default:       str        = ""
    # 'OPTIONS' | 'OPTIONS_WITH_DEFAULT' | 'VALUE' | 'UNKNOWN'
    setting_type:       str        = ""

    # OPTIONS blocks
    options:            list[dict] = field(default_factory=list)
    options_start_line: int        = -1
    options_count:      int        = 0       # P2: stored count eliminates regex re-scan
    options_labels:     list[str]  = field(default_factory=list)  # P4: cached label list

    # VALUE blocks
    value:              str        = ""
    value_line_idx:     int        = -1
    value_comment:      str        = ""
    # P: preserve exact original prefix/suffix for byte-perfect round-trips
    # e.g. "Value\t=<" / ">"  (bracket) or "Value\t=" / "" (bare)
    value_open:         str        = "Value = "
    value_close:        str        = ""
    value_has_brackets: bool       = True

    trailing_lines:     list[str]  = field(default_factory=list)
    searchable:         str        = ""   # pre-computed lower-case search key

    @property
    def current_value(self) -> str:
        """Return the currently selected/active value.  O(1) for OPTIONS."""
        if self.setting_type in ('OPTIONS', 'OPTIONS_WITH_DEFAULT'):
            # Q5: scan options once; typical block has 2–6 options so this is
            # still fast even without a dedicated selected_idx field
            return next(
                (opt['label'].strip() for opt in self.options if opt.get('selected')),
                ""
            )
        return self.value if self.setting_type == 'VALUE' else ""


# ─── Parser ────

class BIOSParser:
    """Parses AMI AMISCE-format BIOS/NVRAM text files."""

    # ── Compiled patterns ───
    SETUP_QUESTION_RE = re.compile(r'^Setup Question\s*=\s*(.+)$')
    HELP_STRING_RE    = re.compile(r'^Help String\s*=\s*(.+)$')
    TOKEN_RE          = re.compile(r'^Token\s*=\s*(\S+)')
    OFFSET_RE         = re.compile(r'^Offset\s*=\s*(\S+)')
    WIDTH_RE          = re.compile(r'^Width\s*=\s*(\S+)')
    BIOS_DEFAULT_RE   = re.compile(r'^BIOS Default\s*=\s*(.+)$')

    # Capture exact prefix (tab vs space) for byte-perfect round-trips
    OPTIONS_RE        = re.compile(r'^(Options\s*=\s*)(\*?)\[([^\]]+)\](.+?)(\s*//.*)?$')
    OPTION_CONT_RE    = re.compile(r'^(\s+)(\*?)\[([^\]]+)\](.+?)(\s*//.*)?$')

    # Two value patterns: bracket form first, then bare (fixes UNKNOWN bug)
    VALUE_BRACKET_RE  = re.compile(r'^Value\s*=\s*<(.+?)>(\s*//.*)?$')
    VALUE_BARE_RE     = re.compile(r'^Value\s*=\s*([^\s<][^\t\r\n]*?)(\t.*?//.*|//.*)?$')

    # P1: class-level tuple; avoids rebuilding a dict+lambdas per block
    # Each entry: (compiled_pattern, attribute_name)
    _FIELD_SPECS: tuple = (
        (HELP_STRING_RE,  'help_string'),
        (TOKEN_RE,        'token'),
        (OFFSET_RE,       'offset'),
        (WIDTH_RE,        'width'),
        (BIOS_DEFAULT_RE, 'bios_default'),
    )

    # ── Public API ──

    @staticmethod
    def parse_file(filepath: str) -> tuple[list[str], list[SettingBlock]]:
        """Parse an AMI AMISCE NVRAM text file into structured blocks.

        Raises OSError on I/O failure; malformed lines are tolerated and
        skipped — the file is never modified during parsing.
        """
        with open(filepath, 'r', encoding='utf-8', errors='replace') as f:
            lines = f.readlines()

        i = 0
        while i < len(lines) and not BIOSParser.SETUP_QUESTION_RE.match(lines[i]):
            i += 1
        header_lines = lines[:i]

        blocks: list[SettingBlock] = []
        while i < len(lines):
            block, i = BIOSParser._parse_block(lines, i)
            if block:
                block.searchable = (
                    block.setup_question + " " + block.help_string
                ).lower()
                blocks.append(block)

        return header_lines, blocks

    @staticmethod
    def reconstruct_file(
        header_lines: list[str], blocks: list[SettingBlock]
    ) -> str:
        """Losslessly reconstruct the original file text with any edits applied."""
        parts = list(header_lines)
        for b in blocks:
            parts.extend(BIOSParser._reconstruct_block(b))
        return ''.join(parts)

    # ── Internal helpers ──

    @staticmethod
    def _parse_block(
        lines: list[str], start: int
    ) -> tuple[Optional[SettingBlock], int]:
        """Parse one setting block starting at *start*.

        Returns (None, start+1) for non-matching lines so the caller can
        skip forward rather than looping forever on corrupt input.
        """
        if start >= len(lines):
            return None, start

        m = BIOSParser.SETUP_QUESTION_RE.match(lines[start])
        if not m:
            return None, start + 1

        block = SettingBlock(setup_question=m.group(1).strip())
        block.raw_lines = [lines[start]]
        i = start + 1

        # P1: use class-level specs instead of per-block dict allocation
        field_specs = BIOSParser._FIELD_SPECS

        while i < len(lines):
            line = lines[i]
            if BIOSParser.SETUP_QUESTION_RE.match(line):
                break

            block.raw_lines.append(line)
            matched = False

            for pattern, attr in field_specs:
                mo = pattern.match(line)
                if mo:
                    setattr(block, attr, mo.group(1).strip())
                    matched = True
                    break

            if not matched:
                if mo := BIOSParser.OPTIONS_RE.match(line):
                    if block.options_start_line == -1:
                        block.options_start_line = len(block.raw_lines) - 1
                    block.options.append({
                        'prefix':   mo.group(1),
                        'code':     mo.group(3),
                        'label':    mo.group(4),
                        'comment':  mo.group(5) or "",
                        'selected': mo.group(2) == '*',
                    })
                elif mo := BIOSParser.OPTION_CONT_RE.match(line):
                    block.options.append({
                        'prefix':   mo.group(1),
                        'code':     mo.group(3),
                        'label':    mo.group(4),
                        'comment':  mo.group(5) or "",
                        'selected': mo.group(2) == '*',
                    })
                elif mo := BIOSParser.VALUE_BRACKET_RE.match(line):
                    eq = line.index('=')
                    block.value_open         = line[:eq + 1] + "<"
                    block.value_close        = ">"
                    block.value              = mo.group(1).strip()
                    block.value_line_idx     = len(block.raw_lines) - 1
                    block.value_comment      = mo.group(2) or ""
                    block.value_has_brackets = True
                elif mo := BIOSParser.VALUE_BARE_RE.match(line):
                    eq = line.index('=')
                    block.value_open         = line[:eq + 1]
                    block.value_close        = ""
                    block.value              = mo.group(1).strip()
                    block.value_line_idx     = len(block.raw_lines) - 1
                    block.value_comment      = mo.group(2) or ""
                    block.value_has_brackets = False

            i += 1

        block.setting_type = (
            'OPTIONS_WITH_DEFAULT' if block.options and block.bios_default else
            'OPTIONS'              if block.options                         else
            'VALUE'                if block.value_line_idx >= 0            else
            'UNKNOWN'
        )

        # P2: store count so _reconstruct_block can skip without regex
        block.options_count = len(block.options)

        # P4: pre-build stripped label list (used by Combobox values=)
        block.options_labels = [opt['label'].strip() for opt in block.options]

        # Peel trailing blank lines for clean round-trip behaviour
        while block.raw_lines and not block.raw_lines[-1].strip():
            block.trailing_lines.insert(0, block.raw_lines.pop())

        return block, i

    @staticmethod
    def _reconstruct_block(block: SettingBlock) -> list[str]:
        """Re-emit one block's lines with any in-memory edits applied."""
        output: list[str] = []
        raw_idx = 0

        while raw_idx < len(block.raw_lines):
            line = block.raw_lines[raw_idx]

            # Options section: emit edited options, then skip original lines
            if block.options and raw_idx == block.options_start_line:
                for opt in block.options:
                    output.append(BIOSParser._opt_line(opt))
                # P2: skip exactly options_count lines (no regex re-scan)
                raw_idx += block.options_count
                continue

            # Value line: emit edited value
            if block.value_line_idx >= 0 and raw_idx == block.value_line_idx:
                output.append(
                    f"{block.value_open}"
                    f"{block.value}"
                    f"{block.value_close}"
                    f"{block.value_comment}\n"
                )
                raw_idx += 1
                continue

            output.append(line)
            raw_idx += 1

        output.extend(block.trailing_lines)
        return output

    @staticmethod
    def _opt_line(opt: dict) -> str:
        """Emit one options line, preserving the original tab/space prefix."""
        asterisk = "*" if opt['selected'] else ""
        return f"{opt['prefix']}{asterisk}[{opt['code']}]{opt['label']}{opt['comment']}\n"


# ─── GUI ────

class BIOSEditorGUI:
    """
    Virtual-scroll BIOS settings editor.

    Architecture
    ────────────
    All blocks are held in memory as SettingBlock objects.  The Canvas widget
    is used directly (not an embedded Frame+Grid) so Tk's 16-bit signed
    coordinate limit (32 767 px) is never reached — the Canvas handles
    virtual→screen translation internally.

    Virtual scroll
    ──────────────
    Only the visible rows plus OVERSCAN rows above/below exist as live Tk
    widgets at any moment.  Rows scroll out → destroyed; rows scroll in →
    created.  Typical live widget count: 2 × (viewport_rows + 2×OVERSCAN),
    well under 50 regardless of file size.

    Column geometry
    ───────────────
    _render_visible computes canvas width once per render pass and passes
    it to _create_row, avoiding one winfo_width() Tk IPC call per row.
    """

    ROW_HEIGHT = 70    # virtual canvas pixels per setting row
    OVERSCAN   = 4     # extra rows rendered above/below the viewport
    COL0_X     = 5     # left edge of label column (canvas coords)
    PAD_Y      = 3     # vertical inset within each row
    LABEL_FRAC = 0.50  # fraction of canvas width given to the label column

    def __init__(self, root: tk.Tk) -> None:
        self.root = root
        self.root.title("BIOS Settings Editor  •  v11")
        self.root.geometry("960x720")
        self.root.minsize(640, 400)

        # Parsed data
        self.header_lines: list[str]         = []
        self.blocks:       list[SettingBlock] = []
        self.current_file: Optional[Path]     = None

        # Virtual scroll state
        self._filtered_blocks: list[SettingBlock] = []
        self._rendered_rows:   dict[int, dict]     = {}  # display_idx → row data
        # P5: reverse map for O(1) lookup in _revert_block
        self._block_to_row:    dict[int, int]      = {}  # id(block) → display_idx

        # Change tracking (keyed by id(block) — stable across filter ops)
        self.change_log:       list[dict]      = []
        # _original_values: frozen at load, never mutated; used at save time
        # to compute the true changed set (correctly excludes reverted blocks)
        self._original_values: dict[int, str]  = {}   # id(block) → value at load
        # _last_values: updated on every user action for accurate audit diffs
        self._last_values:     dict[int, str]  = {}   # id(block) → last known value
        self._block_idx_map:   dict[int, int]  = {}   # id(block) → index in self.blocks

        # Debounce handles
        self._search_after_id: Optional[str] = None
        self._resize_after_id: Optional[str] = None

        self._setup_ui()

    # ── UI construction ───

    def _setup_ui(self) -> None:
        toolbar = ttk.Frame(self.root)
        toolbar.pack(fill=tk.X, padx=10, pady=8)
        ttk.Button(toolbar, text="Load File",
                   command=self._load_file,       width=14).pack(side=tk.LEFT, padx=4)
        ttk.Button(toolbar, text="Save File",
                   command=self._save_file,       width=14).pack(side=tk.LEFT, padx=4)
        ttk.Button(toolbar, text="View Change Log",
                   command=self._view_change_log, width=18).pack(side=tk.LEFT, padx=4)

        sf = ttk.Frame(self.root)
        sf.pack(fill=tk.X, padx=10, pady=(0, 6))
        ttk.Label(sf, text="Search:").pack(side=tk.LEFT, padx=5)
        self.search_var = tk.StringVar()
        self.search_var.trace_add('write', self._on_search_changed)
        ttk.Entry(sf, textvariable=self.search_var, width=70).pack(
            side=tk.LEFT, padx=5, fill=tk.X, expand=True
        )

        self.status_var = tk.StringVar(value="No file loaded")
        ttk.Label(
            self.root, textvariable=self.status_var,
            relief=tk.SUNKEN, anchor=tk.W, padding=(6, 2)
        ).pack(side=tk.BOTTOM, fill=tk.X)

        cf = ttk.Frame(self.root)
        cf.pack(fill=tk.BOTH, expand=True, padx=10, pady=4)
        cf.columnconfigure(0, weight=1)
        cf.rowconfigure(0, weight=1)

        self.canvas = tk.Canvas(cf, highlightthickness=0, background='#ececec')
        scrollbar   = ttk.Scrollbar(cf, orient=tk.VERTICAL,
                                    command=self._yview_and_render)
        self.canvas.configure(yscrollcommand=scrollbar.set)
        self.canvas.grid(row=0, column=0, sticky='nsew')
        scrollbar.grid(row=0, column=1, sticky='ns')

        self.canvas.bind('<Configure>', self._on_canvas_configure)
        # bind_all so wheel events reach the canvas from anywhere in the window
        self.canvas.bind_all('<MouseWheel>', self._on_mousewheel)
        self.canvas.bind_all('<Button-4>',   self._on_mousewheel)   # Linux
        self.canvas.bind_all('<Button-5>',   self._on_mousewheel)   # Linux

    # ── Scroll ───

    def _yview_and_render(self, *args: object) -> None:
        self.canvas.yview(*args)
        self._render_visible()

    def _on_mousewheel(self, event: tk.Event) -> None:
        """Scroll the main canvas, but yield to any widget that owns the event.

        Guard order:
        1. Combobox popdown listbox / Text widget → let it handle its own scroll
        2. Any active grab (modal dialog) → do nothing
        3. Otherwise → scroll the main canvas
        """
        wclass = event.widget.winfo_class()
        wname  = str(event.widget).lower()
        if wclass in ('Listbox', 'Text') or 'popdown' in wname:
            return
        if self.root.grab_current() is not None:
            return

        if event.num == 4:
            direction = -1
        elif event.num == 5:
            direction = 1
        else:
            direction = -1 if event.delta > 0 else 1

        self.canvas.yview_scroll(direction * 3, "units")
        self._render_visible()

    def _on_canvas_configure(self, event: tk.Event) -> None:
        if self._resize_after_id:
            self.root.after_cancel(self._resize_after_id)
        self._resize_after_id = self.root.after(80, self._on_resize_done)

    def _on_resize_done(self) -> None:
        self._resize_after_id = None
        self._clear_all_rendered()
        self._update_scroll_region()
        self._render_visible()

    # ── File I/O ───

    def _load_file(self) -> None:
        fp = filedialog.askopenfilename(
            title="Select BIOS Settings File",
            filetypes=[("Text files", "*.txt"), ("All files", "*.*")]
        )
        if not fp:
            return
        try:
            self.status_var.set("Parsing file…")
            self.root.update_idletasks()

            self.header_lines, self.blocks = BIOSParser.parse_file(fp)
            self.current_file = Path(fp)

            load_vals             = {id(b): b.current_value for b in self.blocks}
            self.change_log       = []
            self._original_values = load_vals
            self._last_values     = dict(load_vals)
            self._block_idx_map   = {id(b): i for i, b in enumerate(self.blocks)}

            self.search_var.set("")
            self._filtered_blocks = self.blocks[:]
            self._clear_all_rendered()
            self._update_scroll_region()
            self.canvas.yview_moveto(0)
            self._render_visible()

            self.status_var.set(
                f"Loaded: {self.current_file.name}  —  {len(self.blocks)} settings"
            )
        except Exception as exc:
            messagebox.showerror("Load error", f"Failed to load file:\n{exc}")

    def _save_file(self) -> None:
        if not self.current_file:
            messagebox.showwarning("No file", "No file is currently loaded.")
            return
        self._flush_visible_entries()

        actually_changed = self._compute_changed()
        if not actually_changed:
            messagebox.showinfo("No changes", "No settings have been changed.")
            return

        # Review dialog: user confirms or reverts individual changes
        if self._show_review_dialog(actually_changed) is None:
            return   # cancelled

        fp = filedialog.asksaveasfilename(
            title="Save BIOS Settings",
            defaultextension=".txt",
            initialfile=f"{self.current_file.stem}_edited.txt",
            filetypes=[("Text files", "*.txt"), ("All files", "*.*")]
        )
        if not fp:
            return

        try:
            with open(fp, 'w', encoding='utf-8') as f:
                f.write(BIOSParser.reconstruct_file(self.header_lines, self.blocks))

            # Recompute after any in-dialog reverts
            final_changed = self._compute_changed()

            msg = f"Saved:\n{fp}"
            if self.change_log:
                lp = Path(fp).parent / f"{Path(fp).stem}_changelog.txt"
                self._save_change_log(lp, final_changed)
                msg += f"\n\nChange log:\n{lp}"
            if final_changed:
                cp = Path(fp).parent / f"{Path(fp).stem}_changes_only.txt"
                self._save_changed_settings_file(cp, [b for _, b in final_changed])
                msg += f"\n\nChanged settings only ({len(final_changed)}):\n{cp}"
            else:
                msg += "\n\n(All changes were reverted — changes_only file not written.)"

            messagebox.showinfo("Saved", msg)
        except Exception as exc:
            messagebox.showerror("Save error", f"Failed to save:\n{exc}")

    def _compute_changed(self) -> list[tuple[int, SettingBlock]]:
        """Return (block_index, block) pairs where current_value ≠ original."""
        return [
            (self._block_idx_map[id(b)], b)
            for b in self.blocks
            if b.current_value != self._original_values.get(id(b), "")
        ]

    def _flush_visible_entries(self) -> None:
        """Push Entry values that haven't fired FocusOut into their blocks."""
        for row_data in self._rendered_rows.values():
            block = row_data.get('block')
            ctrl  = row_data.get('ctrl')
            if block and ctrl and block.setting_type == 'VALUE':
                for child in ctrl.winfo_children():
                    if isinstance(child, ttk.Entry):
                        self._apply_value_change(block, child.get())
                        break

    def _save_change_log(
        self, fp: Path, actually_changed: list[tuple[int, SettingBlock]]
    ) -> None:
        """Write the full audit trail; reverted entries are tagged."""
        changed_idx_set = {idx for idx, _ in actually_changed}
        with open(fp, 'w', encoding='utf-8') as f:
            f.write("BIOS Settings Change Log\n")
            f.write(f"Generated: {datetime.now().strftime('%Y-%m-%d %H:%M:%S')}\n")
            f.write(f"Net changes (saved): {len(actually_changed)}\n")
            f.write(f"Total edit events:   {len(self.change_log)}\n")
            f.write(f"{'=' * 80}\n\n")
            for i, ch in enumerate(self.change_log, 1):
                reverted = (
                    ch.get('block_idx', -1) >= 0
                    and ch['block_idx'] not in changed_idx_set
                )
                tag = "  [REVERTED — not written to file]" if reverted else ""
                f.write(
                    f"[{i}] {ch['timestamp']}{tag}\n"
                    f"    Setting: {ch['setting']}\n"
                    f"    Token:   {ch['token']}\n"
                    f"    Old:     {ch['old_value']}\n"
                    f"    New:     {ch['new_value']}\n"
                    f"{'-' * 80}\n"
                )

    def _save_changed_settings_file(
        self, fp: Path, changed_blocks: list[SettingBlock]
    ) -> None:
        """Write only the blocks whose value differs from the load snapshot."""
        with open(fp, 'w', encoding='utf-8') as f:
            f.write(''.join(self.header_lines))
            for b in changed_blocks:
                f.write(''.join(BIOSParser._reconstruct_block(b)))

    # ── Change Review Dialog ───

    def _show_review_dialog(
        self, changed_pairs: list[tuple[int, SettingBlock]]
    ) -> Optional[list]:
        """Modal dialog to confirm or revert each detected change before saving.

        Checked rows (default) → change is kept.
        Unchecked rows         → block is reverted to its original-at-load value.

        Returns a truthy list on confirm; None on cancel.
        Keys: Enter = confirm, Escape = cancel, Space = toggle focused checkbox.
        """
        win = tk.Toplevel(self.root)
        win.title(f"Review Changes  —  {len(changed_pairs)} setting(s) changed")
        win.geometry("880x520")
        win.resizable(True, True)
        win.grab_set()
        win.transient(self.root)

        result: list = []

        # Header
        hdr = ttk.Frame(win)
        hdr.pack(fill=tk.X, padx=12, pady=(10, 2))
        ttk.Label(
            hdr,
            text=f"{len(changed_pairs)} change(s) detected.  "
                 "Uncheck any you want to revert before saving.",
            font=('Arial', 10, 'bold'),
        ).pack(side=tk.LEFT)
        ttk.Label(
            hdr,
            text="Space = toggle   Enter = confirm   Esc = cancel",
            font=('Arial', 8), foreground='#666666',
        ).pack(side=tk.RIGHT)

        # Column headers
        chdr = tk.Frame(win, background='#d0d0d0')
        chdr.pack(fill=tk.X, padx=12, pady=(0, 1))
        for text, w in [("Keep", 5), ("Setting", 36),
                         ("Original value", 20), ("New value", 20)]:
            tk.Label(chdr, text=text, font=('Arial', 9, 'bold'),
                     bg='#d0d0d0', width=w, anchor='w', padx=4).pack(side=tk.LEFT)

        # Scrollable rows
        container = ttk.Frame(win)
        container.pack(fill=tk.BOTH, expand=True, padx=12)

        ic  = tk.Canvas(container, highlightthickness=0)
        vsb = ttk.Scrollbar(container, orient=tk.VERTICAL, command=ic.yview)
        ic.configure(yscrollcommand=vsb.set)
        ic.pack(side=tk.LEFT, fill=tk.BOTH, expand=True)
        vsb.pack(side=tk.RIGHT, fill=tk.Y)

        rf = ttk.Frame(ic)
        rf.bind('<Configure>',
                lambda e: ic.configure(scrollregion=ic.bbox('all')))
        ic.create_window((0, 0), window=rf, anchor='nw')

        # B1 FIX: bind directly on ic (not bind_all) so the main window's
        # MouseWheel binding is untouched and survives dialog close.
        # B2 FIX: also bind Button-4/5 for Linux.
        def _dialog_scroll(e: tk.Event) -> None:
            if e.num == 4:
                ic.yview_scroll(-1, "units")
            elif e.num == 5:
                ic.yview_scroll(1, "units")
            else:
                ic.yview_scroll(-1 if e.delta > 0 else 1, "units")

        ic.bind('<MouseWheel>', _dialog_scroll)
        ic.bind('<Button-4>',   _dialog_scroll)
        ic.bind('<Button-5>',   _dialog_scroll)
        rf.bind('<MouseWheel>', _dialog_scroll)
        rf.bind('<Button-4>',   _dialog_scroll)
        rf.bind('<Button-5>',   _dialog_scroll)

        check_vars: list[tk.BooleanVar] = []

        for i, (blk_idx, block) in enumerate(changed_pairs):
            orig_val = self._original_values.get(id(block), "")
            new_val  = block.current_value
            bg       = '#f5f5f5' if i % 2 == 0 else '#ffffff'

            row = tk.Frame(rf, background=bg, pady=3)
            row.pack(fill=tk.X)
            # Propagate scroll from row frames to the inner canvas
            row.bind('<MouseWheel>', _dialog_scroll)
            row.bind('<Button-4>',   _dialog_scroll)
            row.bind('<Button-5>',   _dialog_scroll)

            var = tk.BooleanVar(value=True)
            check_vars.append(var)

            ttk.Checkbutton(row, variable=var, takefocus=True).pack(
                side=tk.LEFT, padx=(6, 2)
            )

            q_text = block.setup_question
            if len(q_text) > 44:
                q_text = q_text[:41] + "…"

            orig_display = orig_val[:22] if len(orig_val) <= 22 else orig_val[:19] + "…"
            new_display  = new_val[:22]  if len(new_val)  <= 22 else new_val[:19]  + "…"

            tk.Label(row, text=q_text,        font=('Arial', 9),
                     bg=bg, width=36, anchor='w').pack(side=tk.LEFT, padx=2)
            tk.Label(row, text=orig_display,  font=('Arial', 9),
                     bg=bg, width=20, anchor='w',
                     foreground='#888888').pack(side=tk.LEFT, padx=2)
            tk.Label(row, text=new_display,   font=('Arial', 9, 'bold'),
                     bg=bg, width=20, anchor='w',
                     foreground='#1a7a1a').pack(side=tk.LEFT, padx=2)

        # Bottom bar
        ttk.Separator(win, orient=tk.HORIZONTAL).pack(fill=tk.X, padx=12, pady=(4, 0))
        btn_bar = ttk.Frame(win)
        btn_bar.pack(fill=tk.X, padx=12, pady=8)

        confirm_label = tk.StringVar()

        def _update_btn(*_: object) -> None:
            n = sum(v.get() for v in check_vars)
            confirm_label.set(f"Confirm & Save  ({n} kept)")

        for v in check_vars:
            v.trace_add('write', _update_btn)

        def _select_all()   -> None:
            for v in check_vars: v.set(True)

        def _deselect_all() -> None:
            for v in check_vars: v.set(False)

        def _confirm() -> None:
            for (_, block), keep in zip(changed_pairs, check_vars):
                if not keep.get():
                    self._revert_block(block)
            result.append(True)
            win.destroy()

        def _cancel() -> None:
            win.destroy()

        ttk.Button(btn_bar, text="✓ Select All",
                   command=_select_all,   width=14).pack(side=tk.LEFT, padx=4)
        ttk.Button(btn_bar, text="✗ Deselect All",
                   command=_deselect_all, width=14).pack(side=tk.LEFT, padx=4)
        ttk.Button(btn_bar, text="Cancel",
                   command=_cancel,       width=10).pack(side=tk.RIGHT, padx=4)
        ttk.Button(btn_bar, textvariable=confirm_label,
                   command=_confirm,      width=26).pack(side=tk.RIGHT, padx=4)

        win.bind('<Return>', lambda e: _confirm())
        win.bind('<Escape>', lambda e: _cancel())

        _update_btn()
        win.focus_set()
        win.wait_window()
        return result if result else None

    def _revert_block(self, block: SettingBlock) -> None:
        """Restore one block to its original-at-load value in-memory."""
        orig_val = self._original_values.get(id(block), "")

        if block.setting_type in ('OPTIONS', 'OPTIONS_WITH_DEFAULT'):
            for opt in block.options:
                opt['selected'] = (opt['label'].strip() == orig_val)
        elif block.setting_type == 'VALUE':
            block.value = orig_val

        self._last_values[id(block)] = orig_val

        # P5: O(1) lookup via reverse map instead of O(N) iteration
        display_idx = self._block_to_row.get(id(block))
        if display_idx is None:
            return
        row_data = self._rendered_rows.get(display_idx)
        if not row_data:
            return
        ctrl = row_data.get('ctrl')
        if not ctrl:
            return
        if block.setting_type in ('OPTIONS', 'OPTIONS_WITH_DEFAULT'):
            for child in ctrl.winfo_children():
                if isinstance(child, ttk.Combobox):
                    child.set(orig_val)
                    break
        elif block.setting_type == 'VALUE':
            for child in ctrl.winfo_children():
                if isinstance(child, ttk.Entry):
                    child.delete(0, tk.END)
                    child.insert(0, orig_val)
                    break

    # ── Change Log UI ───

    def _view_change_log(self) -> None:
        if not self.change_log:
            messagebox.showinfo("Change Log", "No changes recorded yet.")
            return

        win = tk.Toplevel(self.root)
        win.title("Change Log")
        win.geometry("820x540")
        txt = scrolledtext.ScrolledText(win, wrap=tk.WORD, font=('Courier', 9))
        txt.pack(fill=tk.BOTH, expand=True, padx=10, pady=10)

        net_idx_set = {
            self._block_idx_map[id(b)]
            for b in self.blocks
            if b.current_value != self._original_values.get(id(b), "")
        }
        net_changed = len(net_idx_set)

        header = (
            f"Change Log — {len(self.change_log)} edit event(s), "
            f"{net_changed} net change(s)\n{'=' * 80}\n\n"
        )
        entries = []
        for i, ch in enumerate(self.change_log, 1):
            reverted = (
                ch.get('block_idx', -1) >= 0
                and ch['block_idx'] not in net_idx_set
            )
            tag = "  [REVERTED]" if reverted else ""
            entries.append(
                f"[{i}] {ch['timestamp']}{tag}\n"
                f"    Setting: {ch['setting']}\n"
                f"    Token:   {ch['token']}\n"
                f"    Old:     {ch['old_value']}\n"
                f"    New:     {ch['new_value']}\n"
                f"{'-' * 80}\n"
            )

        txt.insert('1.0', header + ''.join(entries))
        txt.configure(state='disabled')

    # ── Search ───

    def _on_search_changed(self, *_: object) -> None:
        """Debounce: apply the filter 150 ms after the last keystroke."""
        if self._search_after_id:
            self.root.after_cancel(self._search_after_id)
        self._search_after_id = self.root.after(150, self._apply_filter)

    def _apply_filter(self) -> None:
        self._search_after_id = None
        term = self.search_var.get().lower().strip()

        self._filtered_blocks = (
            [b for b in self.blocks if term in b.searchable]
            if term else self.blocks[:]
        )

        self._clear_all_rendered()
        self._update_scroll_region()
        self.canvas.yview_moveto(0)
        self._render_visible()

        n, total = len(self._filtered_blocks), len(self.blocks)
        if term:
            self.status_var.set(f"Filter: '{term}'  —  {n} of {total} settings")
        elif self.current_file:
            self.status_var.set(
                f"Loaded: {self.current_file.name}  —  {total} settings"
            )

    # ── Virtual scroll core ───

    def _update_scroll_region(self) -> None:
        total_h = max(self.ROW_HEIGHT,
                      len(self._filtered_blocks) * self.ROW_HEIGHT)
        self.canvas.configure(
            scrollregion=(0, 0, max(1, self.canvas.winfo_width()), total_h)
        )

    def _get_visible_range(self) -> tuple[int, int]:
        top    = self.canvas.canvasy(0)
        bottom = top + max(1, self.canvas.winfo_height())
        first  = max(0, int(top    / self.ROW_HEIGHT) - self.OVERSCAN)
        last   = min(len(self._filtered_blocks),
                     int(bottom / self.ROW_HEIGHT) + self.OVERSCAN + 1)
        return first, last

    def _render_visible(self) -> None:
        if not self._filtered_blocks:
            return
        first, last = self._get_visible_range()

        # P3: compute column geometry once per render pass
        cw     = max(700, self.canvas.winfo_width())
        col0_w = max(200, int(cw * self.LABEL_FRAC) - self.COL0_X)
        col1_x = self.COL0_X + col0_w + 8
        col1_w = max(150, cw - col1_x - 12)
        geom   = (cw, col0_w, col1_x, col1_w)

        current = set(self._rendered_rows.keys())

        for idx in list(current):
            if idx < first or idx >= last:
                self._destroy_row(idx)

        for idx in range(first, last):
            if idx not in self._rendered_rows:
                self._create_row(idx, geom)

    def _clear_all_rendered(self) -> None:
        for idx in list(self._rendered_rows.keys()):
            self._destroy_row(idx)

    def _destroy_row(self, display_idx: int) -> None:
        row_data = self._rendered_rows.pop(display_idx, None)
        if not row_data:
            return

        # Flush any unsaved Entry content before the widget disappears
        block = row_data.get('block')
        ctrl  = row_data.get('ctrl')
        if block and ctrl and block.setting_type == 'VALUE':
            for child in ctrl.winfo_children():
                if isinstance(child, ttk.Entry):
                    self._apply_value_change(block, child.get())
                    break

        # Remove canvas windows, then destroy Tk widgets
        for wid in row_data.get('win_ids', ()):
            try:
                self.canvas.delete(wid)
            except Exception:
                pass
        for key in ('label', 'ctrl'):
            w = row_data.get(key)
            if w:
                try:
                    w.destroy()
                except Exception:
                    pass

        # P5: clean reverse lookup
        blk = row_data.get('block')
        if blk:
            self._block_to_row.pop(id(blk), None)

    def _create_row(
        self,
        display_idx: int,
        geom: tuple[int, int, int, int],
    ) -> None:
        """Place one row at its virtual canvas Y coordinate.

        canvas.create_window() handles virtual→screen translation; the
        32 767 px Tk widget limit does not apply here.
        """
        block = self._filtered_blocks[display_idx]
        _, col0_w, col1_x, col1_w = geom   # P3: pre-computed by caller

        y_top = display_idx * self.ROW_HEIGHT + self.PAD_Y
        h     = self.ROW_HEIGHT - self.PAD_Y * 2

        # Q4: single f-string instead of conditional +=
        hs         = block.help_string
        help_part  = ("\n" + (hs[:100] + "…" if len(hs) > 100 else hs)) if hs else ""
        label_text = f"{block.setup_question}{help_part}"

        label = ttk.Label(
            self.canvas,
            text=label_text,
            font=('Arial', 9),
            wraplength=col0_w - 22,
            justify=tk.LEFT,
            relief=tk.GROOVE,
            borderwidth=1,
            padding=(8, 6),
            anchor='nw',
        )
        ctrl = self._build_control(block)

        win0 = self.canvas.create_window(
            self.COL0_X, y_top, window=label,
            anchor='nw', width=col0_w, height=h,
        )
        win1 = self.canvas.create_window(
            col1_x, y_top, window=ctrl,
            anchor='nw', width=col1_w, height=h,
        )

        self._rendered_rows[display_idx] = {
            'block':   block,
            'label':   label,
            'ctrl':    ctrl,
            'win_ids': (win0, win1),
        }
        # P5: maintain reverse lookup
        self._block_to_row[id(block)] = display_idx

    # ── Widget factory ──

    def _build_control(self, block: SettingBlock) -> tk.Widget:
        """Create the appropriate editable control for this block's type."""
        if block.setting_type in ('OPTIONS', 'OPTIONS_WITH_DEFAULT'):
            combo = ttk.Combobox(
                self.canvas,
                values=block.options_labels,   # P4: pre-built list
                state='readonly',
                font=('Arial', 9),
            )
            combo.set(block.current_value)
            combo.bind(
                '<<ComboboxSelected>>',
                lambda e, b=block, w=combo: self._on_option_changed(b, w),
            )
            return combo

        if block.setting_type == 'VALUE':
            frame = ttk.Frame(self.canvas)
            ttk.Label(frame, text="Value:", font=('Arial', 9)).pack(
                side=tk.LEFT, padx=(8, 3)
            )
            entry = ttk.Entry(frame, font=('Arial', 9))
            entry.insert(0, block.value)
            entry.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=(0, 8))
            entry.bind('<FocusOut>',
                       lambda e, b=block, w=entry: self._on_entry_changed(b, w))
            entry.bind('<Return>',
                       lambda e, b=block, w=entry: self._on_entry_changed(b, w))
            return frame

        # UNKNOWN — read-only
        return ttk.Label(
            self.canvas,
            text="(read-only — format not recognised)",
            foreground='#999999',
            font=('Arial', 9, 'italic'),
        )

    # ── Change handling ──

    def _on_option_changed(
        self, block: SettingBlock, widget: ttk.Combobox
    ) -> None:
        new_val = widget.get()
        for opt in block.options:
            opt['selected'] = (opt['label'].strip() == new_val)
        old_val = self._last_values.get(id(block), "")
        if old_val != new_val:
            self._log_change(block, old_val, new_val)
            self._last_values[id(block)] = new_val

    def _on_entry_changed(
        self, block: SettingBlock, widget: ttk.Entry
    ) -> None:
        self._apply_value_change(block, widget.get())

    def _apply_value_change(self, block: SettingBlock, new_val: str) -> None:
        old_val     = self._last_values.get(id(block), "")
        block.value = new_val
        if old_val != new_val:
            self._log_change(block, old_val, new_val)
            self._last_values[id(block)] = new_val

    def _log_change(
        self, block: SettingBlock, old_val: str, new_val: str
    ) -> None:
        """Append an audit entry.  Changed-set membership is computed at save."""
        self.change_log.append({
            'timestamp': datetime.now().strftime('%Y-%m-%d %H:%M:%S'),
            'setting':   block.setup_question,
            'token':     block.token,
            'old_value': old_val,
            'new_value': new_val,
            'block_idx': self._block_idx_map.get(id(block), -1),
        })


# ─── Entry point ───

def main() -> None:
    root = tk.Tk()
    BIOSEditorGUI(root)
    root.mainloop()


if __name__ == "__main__":
    main()
