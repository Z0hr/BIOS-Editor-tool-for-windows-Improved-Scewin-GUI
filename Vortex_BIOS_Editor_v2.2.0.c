// v2.2.0
// Previous version: v2.1.0
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef _WIN32_IE
#define _WIN32_IE 0x0600
#endif

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <wchar.h>
#include <wctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "gdi32.lib")
#endif

#define APP_NAME L"Vortex BIOS Editor v2.2.0 Prototype"
#define MAX_FILE_BYTES (64u * 1024u * 1024u)
#define MAX_EDIT_VALUE 1024
#define WRITE_BUFFER_BYTES (64u * 1024u)
#define ENCODE_CHUNK_CHARS 8192

#define CLR_BG          RGB(7, 7, 7)
#define CLR_PANEL       RGB(14, 14, 14)
#define CLR_CONTROL     RGB(20, 20, 20)
#define CLR_CONTROL_HI  RGB(30, 30, 30)
#define CLR_TEXT        RGB(238, 238, 238)
#define CLR_MUTED       RGB(165, 165, 165)
#define CLR_GOLD        RGB(201, 168, 76)
#define CLR_GOLD_DARK   RGB(74, 61, 28)
#define CLR_BORDER      RGB(52, 52, 52)

#define IDC_OPEN            1001
#define IDC_APPLY_AUTO      1002
#define IDC_UNDO_AUTO       1003
#define IDC_UNDO_ALL        1004
#define IDC_REVERT_SELECTED 1005
#define IDC_SAVE_FULL       1006
#define IDC_SAVE_CHANGES    1007
#define IDC_SEARCH          1008
#define IDC_LIST            1009
#define IDC_NAME            1010
#define IDC_CURRENT         1011
#define IDC_DEFAULT         1012
#define IDC_HELP_TEXT       1013
#define IDC_COMBO           1014
#define IDC_QUICK_A         1015
#define IDC_QUICK_B         1016
#define IDC_VALUE_EDIT      1017
#define IDC_VALUE_APPLY     1018
#define IDC_STATUS          1019
#define IDC_EDITOR_LABEL    1020
#define IDC_TYPE            1021

#define WM_APP_REFRESH_EDITOR (WM_APP + 1)
#define TIMER_SEARCH_DEBOUNCE 1
#define SEARCH_DEBOUNCE_MS 140

/* Data types */

typedef enum {
    ENC_UTF8,
    ENC_UTF8_BOM,
    ENC_UTF16LE,
    ENC_ANSI
} TextEncoding;

typedef struct {
    HANDLE file;
    TextEncoding encoding;
    BYTE *buffer;
    size_t used;
    wchar_t temp_path[MAX_PATH * 4 + 80];
} TextWriter;

typedef enum {
    SETTING_UNKNOWN = 0,
    SETTING_OPTIONS,
    SETTING_VALUE
} SettingType;

typedef enum {
    ORIGIN_NONE = 0,
    ORIGIN_MANUAL,
    ORIGIN_AUTO
} ChangeOrigin;

typedef struct {
    wchar_t *text; /* includes original CR/LF if present */
} SourceLine;

typedef struct {
    int line_index;
    wchar_t *prefix; /* everything before optional '*' / '[' */
    wchar_t *tail;   /* '[' through end-of-line */
    wchar_t *code;
    wchar_t *label;
} BiosOption;

typedef struct {
    wchar_t *name;
    wchar_t *help;
    wchar_t *token;
    wchar_t *offset;
    wchar_t *width;
    wchar_t *bios_default;

    SettingType type;
    int block_start;
    int block_end; /* exclusive */

    BiosOption *options;
    int option_count;
    int option_cap;
    int selected_index;
    int original_selected_index;

    int value_line;
    wchar_t *value_prefix;
    wchar_t *value_suffix;
    wchar_t *value;
    wchar_t *original_value;

    BOOL modified;
    ChangeOrigin origin;

    BOOL auto_snapshot_valid;
    int auto_prev_selected;
    wchar_t *auto_prev_value;
} BiosSetting;

typedef struct {
    wchar_t folded[512];
    size_t length;
} SearchQuery;

typedef struct {
    BOOL is_value;
    wchar_t *name;
    wchar_t *fallback_name;
    wchar_t **targets;
    int target_count;
    BOOL all_matches;
    BOOL single_override; /* SINGLE is option-only; FIRST/ALL retain their behavior. */
} PresetRule;

/* The complete bundled config. No other presets are embedded or discovered. */
static const wchar_t g_default_config_text[] =
    L"# Vortex BIOS Editor v2.2.0 Prototype - default config\r\n"
    L"# Five settings; exact Setup Question names and option labels.\r\n"
    L"# Format: TYPE<TAB>name<TAB>target(s)<TAB>mode\r\n"
    L"# SINGLE: first Auto-capable entry gets the target; later duplicates become Auto.\r\n"
    L"# Entries without Auto all get the target. Auto/Disabled-only entries all use\r\n"
    L"# Disabled for disable requests, or Auto for enable requests.\r\n"
    L"OPTION\tOpcache Control\tEnabled|Enable\tSINGLE\r\n"
    L"OPTION\tStreaming Stores Control\tEnabled|Enable\tSINGLE\r\n"
    L"OPTION\tIOMMU\tDisabled|Disable\tSINGLE\r\n"
    L"OPTION\tDF Cstates\tDisabled|Disable\tSINGLE\r\n"
    L"OPTION\tACP Power Gating\tDisabled|Disable\tSINGLE\r\n"
;

/* Application state */

static HINSTANCE g_instance;
static HWND g_main;
static HWND g_open_btn, g_auto_btn, g_undo_auto_btn, g_undo_all_btn;
static HWND g_revert_btn, g_save_full_btn, g_save_changes_btn;
static HWND g_search, g_list, g_status;
static HWND g_name, g_current, g_default, g_type, g_help;
static HWND g_combo, g_quick_a, g_quick_b, g_value_edit, g_value_apply, g_editor_label;

static WNDPROC g_combo_old_proc = NULL;
static HWND g_combo_list = NULL;
static WNDPROC g_combo_list_old_proc = NULL;
static WNDPROC g_value_old_proc = NULL;

static SourceLine *g_lines = NULL;
static int g_line_count = 0;
static int g_header_end = 0;
static BiosSetting *g_settings = NULL;
static int g_setting_count = 0;
static int g_setting_cap = 0;
static int *g_line_setting = NULL;
static int *g_line_option = NULL; /* >=0 option index, -2 value line, -1 normal */

static TextEncoding g_encoding = ENC_UTF8;
static wchar_t g_current_path[MAX_PATH * 4] = L"";
static BOOL g_loaded = FALSE;
static BOOL g_saved_since_change = TRUE;
static int g_selected_setting = -1;
static BOOL g_updating_editor = FALSE;

/* Virtual ListView backing store: visible row -> g_settings index. */
static int *g_filtered_indices = NULL;
static int g_filtered_count = 0;
static int g_filtered_cap = 0;

static HBRUSH g_brush_bg = NULL;
static HBRUSH g_brush_panel = NULL;
static HBRUSH g_brush_control = NULL;
static HBRUSH g_brush_gold_dark = NULL;
static HBRUSH g_brush_border = NULL;

static void update_editor(void);

/* Text and document parsing */

static wchar_t *wdup_n(const wchar_t *s, size_t n) {
    wchar_t *p;
    if (n > SIZE_MAX / sizeof(wchar_t) - 1) return NULL;
    p = (wchar_t *)malloc((n + 1) * sizeof(wchar_t));
    if (!p) return NULL;
    if (n) memcpy(p, s, n * sizeof(wchar_t));
    p[n] = 0;
    return p;
}

static wchar_t *wdup_s(const wchar_t *s) {
    if (!s) return NULL;
    return wdup_n(s, wcslen(s));
}

static void wcopy_trunc(wchar_t *dst, size_t cap, const wchar_t *src) {
    size_t n;
    if (!dst || cap == 0) return;
    if (!src) src = L"";
    n = wcslen(src);
    if (n >= cap) n = cap - 1;
    if (n) wmemcpy(dst, src, n);
    dst[n] = 0;
}


static size_t line_content_len(const wchar_t *s) {
    size_t n = s ? wcslen(s) : 0;
    while (n && (s[n - 1] == L'\r' || s[n - 1] == L'\n')) n--;
    return n;
}

static BOOL is_space_tab(wchar_t c) {
    return c == L' ' || c == L'\t';
}

static void trim_span(const wchar_t *s, size_t *start, size_t *end) {
    while (*start < *end && is_space_tab(s[*start])) (*start)++;
    while (*end > *start && is_space_tab(s[*end - 1])) (*end)--;
}

static wchar_t *dup_trimmed(const wchar_t *s) {
    size_t a = 0, b;
    if (!s) return wdup_s(L"");
    b = wcslen(s);
    while (a < b && iswspace((wint_t)s[a])) a++;
    while (b > a && iswspace((wint_t)s[b - 1])) b--;
    return wdup_n(s + a, b - a);
}

static BOOL wcs_contains_i(const wchar_t *hay, const wchar_t *needle) {
    size_t hn, nn, i, j;
    if (!needle || !*needle) return TRUE;
    if (!hay) return FALSE;
    hn = wcslen(hay);
    nn = wcslen(needle);
    if (nn > hn) return FALSE;
    for (i = 0; i + nn <= hn; i++) {
        for (j = 0; j < nn; j++) {
            if (towlower((wint_t)hay[i + j]) != towlower((wint_t)needle[j])) break;
        }
        if (j == nn) return TRUE;
    }
    return FALSE;
}

static void free_option(BiosOption *o) {
    if (!o) return;
    free(o->prefix); free(o->tail); free(o->code); free(o->label);
    ZeroMemory(o, sizeof(*o));
}

static void clear_auto_snapshot(BiosSetting *s) {
    if (!s) return;
    free(s->auto_prev_value);
    s->auto_prev_value = NULL;
    s->auto_snapshot_valid = FALSE;
    s->auto_prev_selected = -1;
}

static void free_setting(BiosSetting *s) {
    int i;
    if (!s) return;
    free(s->name); free(s->help); free(s->token); free(s->offset);
    free(s->width); free(s->bios_default);
    for (i = 0; i < s->option_count; i++) free_option(&s->options[i]);
    free(s->options);
    free(s->value_prefix); free(s->value_suffix); free(s->value); free(s->original_value);
    clear_auto_snapshot(s);
    ZeroMemory(s, sizeof(*s));
}

static void free_document(void) {
    int i;
    for (i = 0; i < g_line_count; i++) free(g_lines[i].text);
    free(g_lines); g_lines = NULL; g_line_count = 0;
    for (i = 0; i < g_setting_count; i++) free_setting(&g_settings[i]);
    free(g_settings); g_settings = NULL; g_setting_count = 0; g_setting_cap = 0;
    free(g_line_setting); g_line_setting = NULL;
    free(g_line_option); g_line_option = NULL;
    free(g_filtered_indices); g_filtered_indices = NULL; g_filtered_count = 0; g_filtered_cap = 0;
    g_header_end = 0;
    g_loaded = FALSE;
    g_current_path[0] = 0;
    g_selected_setting = -1;
}

static BOOL field_span(const wchar_t *line, const wchar_t *field, size_t *vstart, size_t *vend) {
    size_t len, flen, p;
    if (!line || !field) return FALSE;
    flen = wcslen(field);
    if (wcsncmp(line, field, flen) != 0) return FALSE;
    len = line_content_len(line);
    if (len < flen) return FALSE;
    p = flen;
    while (p < len && is_space_tab(line[p])) p++;
    if (p >= len || line[p] != L'=') return FALSE;
    p++;
    while (p < len && is_space_tab(line[p])) p++;
    *vstart = p;
    *vend = len;
    trim_span(line, vstart, vend);
    return TRUE;
}

static BOOL capture_field(const wchar_t *line, const wchar_t *field, wchar_t **out) {
    size_t a, b;
    if (*out || !field_span(line, field, &a, &b)) return TRUE;
    *out = wdup_n(line + a, b - a);
    return *out != NULL;
}

static int parse_option_line(const wchar_t *line, BOOL first_line, BiosOption *out) {
    size_t content, full, base = 0, eq = 0, bracket, close, star = (size_t)-1;
    size_t i, la, lb;
    if (!line || !out) return FALSE;
    ZeroMemory(out, sizeof(*out));
    full = wcslen(line);
    content = full;
    while (content && (line[content - 1] == L'\r' || line[content - 1] == L'\n')) content--;
    if (!content) return FALSE;

    if (first_line) {
        const wchar_t *field = L"Options";
        size_t flen = wcslen(field);
        if (content < flen || wcsncmp(line, field, flen) != 0) return FALSE;
        eq = flen;
        while (eq < content && is_space_tab(line[eq])) eq++;
        if (eq >= content || line[eq] != L'=') return FALSE;
        base = eq + 1;
    } else {
        if (!is_space_tab(line[0])) return FALSE;
        base = 0;
    }

    bracket = base;
    while (bracket < content && line[bracket] != L'[') bracket++;
    if (bracket >= content) return FALSE;
    for (i = base; i < bracket; i++) {
        if (line[i] == L'*') star = i;
        else if (!is_space_tab(line[i]) && !(first_line && i <= eq)) return FALSE;
    }
    close = bracket + 1;
    while (close < content && line[close] != L']') close++;
    if (close >= content || close == bracket + 1) return FALSE;

    if (star != (size_t)-1) out->prefix = wdup_n(line, star);
    else out->prefix = wdup_n(line, bracket);
    out->tail = wdup_n(line + bracket, full - bracket);
    out->code = wdup_n(line + bracket + 1, close - bracket - 1);

    la = close + 1;
    lb = content;
    for (i = la; i + 1 < content; i++) {
        if (line[i] == L'/' && line[i + 1] == L'/') { lb = i; break; }
    }
    trim_span(line, &la, &lb);
    out->label = wdup_n(line + la, lb - la);
    if (!out->prefix || !out->tail || !out->code || !out->label) {
        free_option(out);
        return -1;
    }
    return TRUE;
}

static BOOL option_line_selected(const wchar_t *line) {
    size_t content, i, bracket;
    if (!line) return FALSE;
    content = line_content_len(line);
    bracket = 0;
    while (bracket < content && line[bracket] != L'[') bracket++;
    if (bracket >= content) return FALSE;
    for (i = 0; i < bracket; i++) if (line[i] == L'*') return TRUE;
    return FALSE;
}

static int parse_value_line(const wchar_t *line, wchar_t **prefix, wchar_t **value, wchar_t **suffix) {
    size_t content, full, flen = 5, p, eq, start, end, comment, i;
    if (!line || !prefix || !value || !suffix) return FALSE;
    *prefix = *value = *suffix = NULL;
    full = wcslen(line);
    content = full;
    while (content && (line[content - 1] == L'\r' || line[content - 1] == L'\n')) content--;
    if (content < flen || wcsncmp(line, L"Value", flen) != 0) return FALSE;
    p = flen;
    while (p < content && is_space_tab(line[p])) p++;
    if (p >= content || line[p] != L'=') return FALSE;
    eq = p++;
    (void)eq;
    while (p < content && is_space_tab(line[p])) p++;
    if (p >= content) return FALSE;

    if (line[p] == L'<') {
        size_t close = p + 1;
        while (close < content && line[close] != L'>') close++;
        if (close >= content) return FALSE;
        *prefix = wdup_n(line, p + 1);
        *value = wdup_n(line + p + 1, close - p - 1);
        *suffix = wdup_n(line + close, full - close);
    } else {
        start = p;
        comment = content;
        for (i = start; i + 1 < content; i++) {
            if (line[i] == L'/' && line[i + 1] == L'/') { comment = i; break; }
        }
        end = comment;
        while (end > start && is_space_tab(line[end - 1])) end--;
        *prefix = wdup_n(line, start);
        *value = wdup_n(line + start, end - start);
        *suffix = wdup_n(line + end, full - end);
    }
    if (!*prefix || !*value || !*suffix) {
        free(*prefix); free(*value); free(*suffix);
        *prefix = *value = *suffix = NULL;
        return -1;
    }
    return TRUE;
}

static BOOL add_option(BiosSetting *s, const BiosOption *src, BOOL selected) {
    BiosOption *dst;
    if (s->option_count == s->option_cap) {
        int newcap = s->option_cap ? s->option_cap * 2 : 4;
        BiosOption *tmp = (BiosOption *)realloc(s->options, (size_t)newcap * sizeof(BiosOption));
        if (!tmp) return FALSE;
        s->options = tmp;
        s->option_cap = newcap;
    }
    dst = &s->options[s->option_count];
    *dst = *src;
    if (selected && s->selected_index < 0) s->selected_index = s->option_count;
    s->option_count++;
    return TRUE;
}

static BOOL append_setting(const BiosSetting *src) {
    if (g_setting_count == g_setting_cap) {
        int newcap = g_setting_cap ? g_setting_cap * 2 : 256;
        BiosSetting *tmp = (BiosSetting *)realloc(g_settings, (size_t)newcap * sizeof(BiosSetting));
        if (!tmp) return FALSE;
        g_settings = tmp;
        g_setting_cap = newcap;
    }
    g_settings[g_setting_count++] = *src;
    return TRUE;
}

static BOOL split_lines(const wchar_t *text) {
    size_t n, count = 0, i, start = 0;
    wchar_t separator;
    if (!text) return FALSE;
    n = wcslen(text);
    separator = wcschr(text, L'\n') ? L'\n' : L'\r';
    for (i = 0; i < n; i++) if (text[i] == separator) count++;
    if (!n || text[n - 1] != separator) count++;
    if (count > INT_MAX) return FALSE;
    g_lines = (SourceLine *)calloc(count, sizeof(*g_lines));
    if (!g_lines) return FALSE;
    for (i = 0; i < n; i++) {
        if (text[i] == separator) {
            wchar_t *line = wdup_n(text + start, i - start + 1);
            if (!line) return FALSE;
            g_lines[g_line_count++].text = line;
            start = i + 1;
        }
    }
    if (start < n || !n) {
        wchar_t *line = wdup_n(text + start, n - start);
        if (!line) return FALSE;
        g_lines[g_line_count++].text = line;
    }
    return TRUE;
}

static BOOL parse_document(void) {
    int i = 0;
    BOOL header_set = FALSE;
    while (i < g_line_count) {
        size_t name_start, name_end;
        wchar_t *name;
        if (!field_span(g_lines[i].text, L"Setup Question", &name_start, &name_end)) { i++; continue; }
        name = wdup_n(g_lines[i].text + name_start, name_end - name_start);
        if (!name) return FALSE;
        if (!header_set) { g_header_end = i; header_set = TRUE; }

        BiosSetting s;
        int j, option_started = 0;
        ZeroMemory(&s, sizeof(s));
        s.name = name;
        s.type = SETTING_UNKNOWN;
        s.block_start = i;
        s.selected_index = -1;
        s.original_selected_index = -1;
        s.value_line = -1;
        s.auto_prev_selected = -1;

        j = i + 1;
        while (j < g_line_count) {
            size_t next_start, next_end;
            if (field_span(g_lines[j].text, L"Setup Question", &next_start, &next_end)) break;

            if ((!s.help && !capture_field(g_lines[j].text, L"Help String", &s.help)) ||
                (!s.token && !capture_field(g_lines[j].text, L"Token", &s.token)) ||
                (!s.offset && !capture_field(g_lines[j].text, L"Offset", &s.offset)) ||
                (!s.width && !capture_field(g_lines[j].text, L"Width", &s.width)) ||
                (!s.bios_default && !capture_field(g_lines[j].text, L"BIOS Default", &s.bios_default))) {
                free_setting(&s); return FALSE;
            }

            {
                BiosOption o;
                int parsed = 0;
                if (!option_started) {
                    parsed = parse_option_line(g_lines[j].text, TRUE, &o);
                    if (parsed > 0) option_started = 1;
                } else {
                    parsed = parse_option_line(g_lines[j].text, FALSE, &o);
                }
                if (parsed < 0) { free_setting(&s); return FALSE; }
                if (parsed > 0) {
                    o.line_index = j;
                    if (!add_option(&s, &o, option_line_selected(g_lines[j].text))) {
                        free_option(&o); free_setting(&s); return FALSE;
                    }
                }
            }

            if (s.value_line < 0) {
                wchar_t *pre = NULL, *val = NULL, *suf = NULL;
                int parsed = parse_value_line(g_lines[j].text, &pre, &val, &suf);
                if (parsed < 0) { free_setting(&s); return FALSE; }
                if (parsed > 0) {
                    s.value_line = j;
                    s.value_prefix = pre;
                    s.value = val;
                    s.value_suffix = suf;
                }
            }
            j++;
        }
        s.block_end = j;
        if (s.option_count > 0) {
            s.type = SETTING_OPTIONS;
            s.original_selected_index = s.selected_index;
        } else if (s.value_line >= 0) {
            s.type = SETTING_VALUE;
            s.original_value = wdup_s(s.value ? s.value : L"");
            if (!s.original_value) { free_setting(&s); return FALSE; }
        }
        if (!s.help) s.help = wdup_s(L"");
        if (!s.token) s.token = wdup_s(L"");
        if (!s.offset) s.offset = wdup_s(L"");
        if (!s.width) s.width = wdup_s(L"");
        if (!s.bios_default) s.bios_default = wdup_s(L"");
        if (!s.help || !s.token || !s.offset || !s.width || !s.bios_default) {
            free_setting(&s); return FALSE;
        }
        if (!append_setting(&s)) { free_setting(&s); return FALSE; }
        i = j;
    }

    if (!header_set) g_header_end = g_line_count;
    if (g_setting_count == 0) return FALSE;

    g_line_setting = (int *)malloc((size_t)g_line_count * sizeof(int));
    g_line_option = (int *)malloc((size_t)g_line_count * sizeof(int));
    if (!g_line_setting || !g_line_option) return FALSE;
    for (i = 0; i < g_line_count; i++) { g_line_setting[i] = -1; g_line_option[i] = -1; }
    for (i = 0; i < g_setting_count; i++) {
        BiosSetting *s = &g_settings[i];
        int k;
        for (k = 0; k < s->option_count; k++) {
            int li = s->options[k].line_index;
            if (li >= 0 && li < g_line_count) { g_line_setting[li] = i; g_line_option[li] = k; }
        }
        if (s->value_line >= 0 && s->value_line < g_line_count) {
            g_line_setting[s->value_line] = i;
            g_line_option[s->value_line] = -2;
        }
    }
    return TRUE;
}

static BOOL valid_text_units(const wchar_t *text, size_t count) {
    size_t i;
    for (i = 0; i < count; i++) {
        wchar_t ch = text[i];
        if (!ch) return FALSE;
        if (ch >= 0xD800 && ch <= 0xDBFF) {
            if (++i >= count || text[i] < 0xDC00 || text[i] > 0xDFFF) return FALSE;
        } else if (ch >= 0xDC00 && ch <= 0xDFFF) return FALSE;
    }
    return TRUE;
}

static BOOL read_text_file(const wchar_t *path, wchar_t **out_text, TextEncoding *enc) {
    HANDLE h;
    LARGE_INTEGER sz;
    BYTE *buf = NULL;
    DWORD got = 0;
    wchar_t *wide = NULL;
    int wlen = 0;
    size_t offset = 0;
    TextEncoding e = ENC_UTF8;

    *out_text = NULL;
    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return FALSE;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 0 || sz.QuadPart > MAX_FILE_BYTES) {
        CloseHandle(h); return FALSE;
    }
    buf = (BYTE *)malloc((size_t)sz.QuadPart + 4);
    if (!buf) { CloseHandle(h); return FALSE; }
    if (sz.QuadPart && (!ReadFile(h, buf, (DWORD)sz.QuadPart, &got, NULL) || got != (DWORD)sz.QuadPart)) {
        free(buf); CloseHandle(h); return FALSE;
    }
    CloseHandle(h);
    buf[got] = buf[got + 1] = buf[got + 2] = buf[got + 3] = 0;

    if (got >= 2 && buf[0] == 0xFE && buf[1] == 0xFF) { free(buf); return FALSE; }
    if (got >= 2 && buf[0] == 0xFF && buf[1] == 0xFE) {
        size_t bytes = got - 2;
        size_t chars;
        e = ENC_UTF16LE;
        offset = 2;
        if (bytes & 1) { free(buf); return FALSE; }
        chars = bytes / 2;
        wide = (wchar_t *)calloc(chars + 1, sizeof(wchar_t));
        if (!wide) { free(buf); return FALSE; }
        memcpy(wide, buf + offset, bytes);
        wide[chars] = 0;
    } else {
        UINT cp = CP_UTF8;
        DWORD flags = MB_ERR_INVALID_CHARS;
        if (got >= 3 && buf[0] == 0xEF && buf[1] == 0xBB && buf[2] == 0xBF) {
            e = ENC_UTF8_BOM; offset = 3;
        } else {
            e = ENC_UTF8; offset = 0;
        }
        wlen = MultiByteToWideChar(cp, flags, (LPCCH)(buf + offset), (int)(got - offset), NULL, 0);
        if (wlen <= 0 && got > offset) {
            if (e == ENC_UTF8_BOM || GetACP() == CP_UTF8) { free(buf); return FALSE; }
            cp = CP_ACP; flags = 0; e = ENC_ANSI; offset = 0;
            wlen = MultiByteToWideChar(cp, flags, (LPCCH)buf, (int)got, NULL, 0);
        }
        if (wlen <= 0 && got > offset) { free(buf); return FALSE; }
        wide = (wchar_t *)calloc((size_t)wlen + 1, sizeof(wchar_t));
        if (!wide) { free(buf); return FALSE; }
        if (wlen > 0) {
            if (!MultiByteToWideChar(cp, flags, (LPCCH)(buf + offset), (int)(got - offset), wide, wlen)) {
                free(buf); free(wide); return FALSE;
            }
        }
        wide[wlen] = 0;
    }
    free(buf);
    if (!valid_text_units(wide, e == ENC_UTF16LE ? (got - 2) / 2 : (size_t)wlen)) {
        free(wide); return FALSE;
    }
    *out_text = wide;
    *enc = e;
    return TRUE;
}

static BOOL load_document(const wchar_t *path) {
    wchar_t *text = NULL;
    TextEncoding enc;
    free_document();
    if (!read_text_file(path, &text, &enc)) return FALSE;
    if (!split_lines(text)) { free(text); free_document(); return FALSE; }
    free(text);
    if (!parse_document()) { free_document(); return FALSE; }
    g_encoding = enc;
    wcopy_trunc(g_current_path, sizeof(g_current_path) / sizeof(g_current_path[0]), path);
    g_loaded = TRUE;
    g_saved_since_change = TRUE;
    return TRUE;
}

static const wchar_t *setting_current_value(const BiosSetting *s) {
    if (!s) return L"";
    if (s->type == SETTING_OPTIONS) {
        if (s->selected_index >= 0 && s->selected_index < s->option_count) return s->options[s->selected_index].label;
        return L"(none selected)";
    }
    if (s->type == SETTING_VALUE) return s->value ? s->value : L"";
    return L"(unparsed)";
}


/* Search and editor state */

static void update_modified(BiosSetting *s) {
    if (!s) return;
    if (s->type == SETTING_OPTIONS) s->modified = (s->selected_index != s->original_selected_index);
    else if (s->type == SETTING_VALUE) s->modified = (wcscmp(s->value ? s->value : L"", s->original_value ? s->original_value : L"") != 0);
    else s->modified = FALSE;
    if (!s->modified) s->origin = ORIGIN_NONE;
}

static int count_modified(void) {
    int i, n = 0;
    for (i = 0; i < g_setting_count; i++) if (g_settings[i].modified) n++;
    return n;
}

static void prepare_search_query(SearchQuery *query, const wchar_t *text) {
    size_t i;
    wcopy_trunc(query->folded, sizeof(query->folded)/sizeof(query->folded[0]), text);
    query->length = wcslen(query->folded);
    for (i = 0; i < query->length; i++) query->folded[i] = (wchar_t)towlower((wint_t)query->folded[i]);
}

static BOOL contains_search_query(const wchar_t *text, const SearchQuery *query) {
    const wchar_t *cursor;
    if (!query->length) return TRUE;
    if (!text) return FALSE;
    for (cursor = text; *cursor; cursor++) {
        size_t i;
        if (towlower((wint_t)*cursor) != (wint_t)query->folded[0]) continue;
        for (i = 1; i < query->length && cursor[i]; i++) {
            if (towlower((wint_t)cursor[i]) != (wint_t)query->folded[i]) break;
        }
        if (i == query->length) return TRUE;
    }
    return FALSE;
}

static BOOL setting_matches_search(const BiosSetting *setting, const SearchQuery *query) {
    int i;
    if (!query->length) return TRUE;
    if (contains_search_query(setting->name, query) || contains_search_query(setting->help, query) ||
        contains_search_query(setting_current_value(setting), query) ||
        contains_search_query(setting->bios_default, query)) return TRUE;
    for (i = 0; i < setting->option_count; i++) {
        if (contains_search_query(setting->options[i].label, query) ||
            contains_search_query(setting->options[i].code, query)) return TRUE;
    }
    return FALSE;
}

static const wchar_t *type_name(SettingType t) {
    if (t == SETTING_OPTIONS) return L"Options";
    if (t == SETTING_VALUE) return L"Value";
    return L"Unknown";
}

static const wchar_t *origin_name(const BiosSetting *s) {
    if (!s || !s->modified) return L"";
    return s->origin == ORIGIN_AUTO ? L"Config" : L"Manual";
}

static void set_status_text(void) {
    wchar_t buf[512];
    wchar_t q[2] = L"";
    if (!g_loaded) {
        SetWindowTextW(g_status, L"Open an SceWin / BIOSSettings .txt file to begin.");
        return;
    }
    if (g_search) GetWindowTextW(g_search, q, 2);
    if (q[0]) {
        swprintf(buf, sizeof(buf)/sizeof(buf[0]), L"%d of %d settings  |  %d changed  |  %ls",
                 g_filtered_count, g_setting_count, count_modified(), g_current_path);
    } else {
        swprintf(buf, sizeof(buf)/sizeof(buf[0]), L"%d settings  |  %d changed  |  %ls",
                 g_setting_count, count_modified(), g_current_path);
    }
    SetWindowTextW(g_status, buf);
}

static BOOL ensure_filtered_capacity(int needed) {
    int newcap;
    int *tmp;
    if (needed <= g_filtered_cap) return TRUE;
    newcap = g_filtered_cap ? g_filtered_cap : 256;
    while (newcap < needed) {
        if (newcap > 0x3fffffff) return FALSE;
        newcap *= 2;
    }
    tmp = (int *)realloc(g_filtered_indices, (size_t)newcap * sizeof(int));
    if (!tmp) return FALSE;
    g_filtered_indices = tmp;
    g_filtered_cap = newcap;
    return TRUE;
}

static void populate_list(void) {
    wchar_t text[512];
    SearchQuery query;
    int i, selected_row = -1;
    int keep_selected = g_selected_setting;

    GetWindowTextW(g_search, text, (int)(sizeof(text)/sizeof(text[0])));
    prepare_search_query(&query, text);
    if (!ensure_filtered_capacity(g_setting_count)) {
        SetWindowTextW(g_status, L"Not enough memory to update the filtered settings list.");
        return;
    }

    g_filtered_count = 0;
    for (i = 0; i < g_setting_count; i++) {
        if (!setting_matches_search(&g_settings[i], &query)) continue;
        if (i == keep_selected) selected_row = g_filtered_count;
        g_filtered_indices[g_filtered_count++] = i;
    }

    /* Owner-data ListView: no row insertion/deletion, only update the row count. */
    SendMessageW(g_list, WM_SETREDRAW, FALSE, 0);
    ListView_SetItemCountEx(g_list, g_filtered_count, LVSICF_NOINVALIDATEALL | LVSICF_NOSCROLL);
    ListView_SetItemState(g_list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    if (selected_row >= 0) {
        ListView_SetItemState(g_list, selected_row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(g_list, selected_row, FALSE);
    } else if (keep_selected >= 0) {
        g_selected_setting = -1;
        update_editor();
    }
    SendMessageW(g_list, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_list, NULL, TRUE);
    set_status_text();
}

static int find_list_row_for_setting(int setting_idx) {
    int i;
    for (i = 0; i < g_filtered_count; i++) {
        if (g_filtered_indices[i] == setting_idx) return i;
    }
    return -1;
}

static void refresh_setting_row(int setting_idx) {
    wchar_t query[2];
    int row;
    /* If a search is active, a value change can make this row enter/leave the filter. */
    GetWindowTextW(g_search, query, 2);
    if (query[0]) {
        populate_list();
        return;
    }
    row = find_list_row_for_setting(setting_idx);
    if (row >= 0) ListView_RedrawItems(g_list, row, row);
    set_status_text();
}

static void hide_editor_controls(void) {
    ShowWindow(g_combo, SW_HIDE);
    ShowWindow(g_quick_a, SW_HIDE);
    ShowWindow(g_quick_b, SW_HIDE);
    ShowWindow(g_value_edit, SW_HIDE);
    ShowWindow(g_value_apply, SW_HIDE);
}


static BOOL label_is_disabled(const wchar_t *s) {
    return _wcsicmp(s, L"Disabled") == 0 || _wcsicmp(s, L"Disable") == 0 ||
           _wcsicmp(s, L"False") == 0 || _wcsicmp(s, L"Off") == 0;
}

static BOOL label_is_enabled(const wchar_t *s) {
    return _wcsicmp(s, L"Enabled") == 0 || _wcsicmp(s, L"Enable") == 0 ||
           _wcsicmp(s, L"True") == 0 || _wcsicmp(s, L"On") == 0;
}

static BOOL detect_option_toggle(const BiosSetting *s, int *a, int *b) {
    int i, dis = -1, en = -1;
    for (i = 0; i < s->option_count; i++) {
        if (dis < 0 && label_is_disabled(s->options[i].label)) dis = i;
        if (en < 0 && label_is_enabled(s->options[i].label)) en = i;
    }
    if (dis >= 0 && en >= 0) { *a = dis; *b = en; return TRUE; }
    return FALSE;
}

static BOOL detect_value_toggle(const BiosSetting *s, wchar_t *a, wchar_t *b) {
    const wchar_t *line;
    if (!s || s->type != SETTING_VALUE || s->value_line < 0 || s->value_line >= g_line_count) return FALSE;
    line = g_lines[s->value_line].text;
    if (wcs_contains_i(line, L"Enabled = 1") && wcs_contains_i(line, L"Disabled = 0")) {
        a[0] = L'0'; a[1] = 0; b[0] = L'1'; b[1] = 0; return TRUE;
    }
    if (wcs_contains_i(line, L"Enabled = 0") && wcs_contains_i(line, L"Disabled = 1")) {
        a[0] = L'1'; a[1] = 0; b[0] = L'0'; b[1] = 0; return TRUE;
    }
    return FALSE;
}

static void update_editor(void) {
    BiosSetting *s;
    int a = -1, b = -1, i;
    wchar_t v0[8], v1[8];
    g_updating_editor = TRUE;
    hide_editor_controls();
    if (g_selected_setting < 0 || g_selected_setting >= g_setting_count) {
        SetWindowTextW(g_name, L"No setting selected");
        SetWindowTextW(g_current, L"");
        SetWindowTextW(g_default, L"");
        SetWindowTextW(g_type, L"");
        SetWindowTextW(g_help, L"");
        g_updating_editor = FALSE;
        return;
    }
    s = &g_settings[g_selected_setting];
    SetWindowTextW(g_name, s->name);
    {
        wchar_t info[1024];
        swprintf(info, sizeof(info)/sizeof(info[0]), L"Current: %ls", setting_current_value(s));
        SetWindowTextW(g_current, info);
        swprintf(info, sizeof(info)/sizeof(info[0]), L"BIOS default: %ls", s->bios_default && *s->bios_default ? s->bios_default : L"(not provided)");
        SetWindowTextW(g_default, info);
        swprintf(info, sizeof(info)/sizeof(info[0]), L"Type: %ls", type_name(s->type));
        SetWindowTextW(g_type, info);
    }
    SetWindowTextW(g_help, s->help);

    if (s->type == SETTING_OPTIONS) {
        if (detect_option_toggle(s, &a, &b)) {
            SetWindowTextW(g_quick_a, s->options[a].label);
            SetWindowTextW(g_quick_b, s->options[b].label);
            SetWindowLongPtrW(g_quick_a, GWLP_USERDATA, (LONG_PTR)a);
            SetWindowLongPtrW(g_quick_b, GWLP_USERDATA, (LONG_PTR)b);
            ShowWindow(g_quick_a, SW_SHOW);
            ShowWindow(g_quick_b, SW_SHOW);
        }
        if (s->option_count > 2 || a < 0 || b < 0) {
            SendMessageW(g_combo, CB_RESETCONTENT, 0, 0);
            for (i = 0; i < s->option_count; i++) SendMessageW(g_combo, CB_ADDSTRING, 0, (LPARAM)s->options[i].label);
            if (s->selected_index >= 0) SendMessageW(g_combo, CB_SETCURSEL, (WPARAM)s->selected_index, 0);
            else SendMessageW(g_combo, CB_SETCURSEL, (WPARAM)-1, 0);
            ShowWindow(g_combo, SW_SHOW);
        }
    } else if (s->type == SETTING_VALUE) {
        if (detect_value_toggle(s, v0, v1)) {
            SetWindowTextW(g_quick_a, L"Disabled");
            SetWindowTextW(g_quick_b, L"Enabled");
            SetWindowLongPtrW(g_quick_a, GWLP_USERDATA, (LONG_PTR)(v0[0] == L'1' ? 1 : 0));
            SetWindowLongPtrW(g_quick_b, GWLP_USERDATA, (LONG_PTR)(v1[0] == L'1' ? 1 : 0));
            ShowWindow(g_quick_a, SW_SHOW);
            ShowWindow(g_quick_b, SW_SHOW);
        }
        SetWindowTextW(g_value_edit, s->value ? s->value : L"");
        ShowWindow(g_value_edit, SW_SHOW);
        ShowWindow(g_value_apply, SW_SHOW);
    }
    g_updating_editor = FALSE;
}

static void manual_supersedes_auto(BiosSetting *s) {
    if (s && s->auto_snapshot_valid) clear_auto_snapshot(s);
}

static void apply_option_index(int setting_idx, int opt_idx, ChangeOrigin origin) {
    BiosSetting *s;
    if (setting_idx < 0 || setting_idx >= g_setting_count) return;
    s = &g_settings[setting_idx];
    if (s->type != SETTING_OPTIONS || opt_idx < 0 || opt_idx >= s->option_count) return;
    if (s->selected_index == opt_idx) return;
    if (origin == ORIGIN_MANUAL) manual_supersedes_auto(s);
    s->selected_index = opt_idx;
    s->origin = origin;
    update_modified(s);
    g_saved_since_change = FALSE;
    refresh_setting_row(setting_idx);
    if (setting_idx == g_selected_setting) update_editor();
}

static void apply_value_text(int setting_idx, const wchar_t *new_value, ChangeOrigin origin) {
    BiosSetting *s;
    wchar_t *clean;
    size_t length;
    if (setting_idx < 0 || setting_idx >= g_setting_count) return;
    s = &g_settings[setting_idx];
    if (s->type != SETTING_VALUE || !new_value) return;
    clean = dup_trimmed(new_value);
    if (!clean || !*clean) { free(clean); return; }
    length = wcslen(clean);
    if (length > MAX_EDIT_VALUE) { free(clean); return; }
    if (clean[0] == L'<' && clean[length-1] == L'>' && s->value_prefix && wcsrchr(s->value_prefix, L'<')) {
        wchar_t *inner = wdup_n(clean + 1, length - 2);
        free(clean); clean = inner;
        if (!clean) return;
    }
    if (wcscmp(s->value ? s->value : L"", clean) == 0) { free(clean); return; }
    if (origin == ORIGIN_MANUAL) manual_supersedes_auto(s);
    free(s->value);
    s->value = clean;
    s->origin = origin;
    update_modified(s);
    g_saved_since_change = FALSE;
    refresh_setting_row(setting_idx);
    if (setting_idx == g_selected_setting) update_editor();
}

static void revert_setting_to_original(BiosSetting *s) {
    if (!s) return;
    if (s->type == SETTING_OPTIONS) s->selected_index = s->original_selected_index;
    else if (s->type == SETTING_VALUE) {
        wchar_t *copy = wdup_s(s->original_value ? s->original_value : L"");
        if (!copy) return;
        free(s->value); s->value = copy;
    }
    clear_auto_snapshot(s);
    s->origin = ORIGIN_NONE;
    update_modified(s);
}

static void revert_selected(void) {
    if (g_selected_setting < 0 || g_selected_setting >= g_setting_count) return;
    revert_setting_to_original(&g_settings[g_selected_setting]);
    g_saved_since_change = FALSE;
    refresh_setting_row(g_selected_setting);
    update_editor();
}

static void undo_all(void) {
    int i;
    if (!g_loaded) return;
    for (i = 0; i < g_setting_count; i++) revert_setting_to_original(&g_settings[i]);
    g_saved_since_change = FALSE;
    populate_list();
    update_editor();
}

static void undo_auto(void) {
    int i, n = 0;
    for (i = 0; i < g_setting_count; i++) {
        BiosSetting *s = &g_settings[i];
        if (!s->auto_snapshot_valid) continue;
        if (s->type == SETTING_OPTIONS) s->selected_index = s->auto_prev_selected;
        else if (s->type == SETTING_VALUE && s->auto_prev_value) {
            wchar_t *copy = wdup_s(s->auto_prev_value);
            if (!copy) continue;
            free(s->value); s->value = copy;
        }
        clear_auto_snapshot(s);
        s->origin = ORIGIN_MANUAL; /* restored pre-auto state may itself be a manual edit */
        update_modified(s);
        if (!s->modified) s->origin = ORIGIN_NONE;
        n++;
    }
    if (n) {
        g_saved_since_change = FALSE;
        populate_list(); update_editor();
    }
}

static BOOL snapshot_before_auto(BiosSetting *s) {
    wchar_t *copy = NULL;
    if (!s) return FALSE;
    if (s->auto_snapshot_valid) return TRUE;
    if (s->type == SETTING_VALUE) {
        copy = wdup_s(s->value ? s->value : L"");
        if (!copy) return FALSE;
    }
    s->auto_prev_selected = s->selected_index;
    s->auto_prev_value = copy;
    s->auto_snapshot_valid = TRUE;
    return TRUE;
}

static wchar_t *exe_directory(void) {
    wchar_t path[MAX_PATH * 4];
    wchar_t *slash;
    DWORD n = GetModuleFileNameW(NULL, path, (DWORD)(sizeof(path)/sizeof(path[0])));
    if (!n || n >= sizeof(path)/sizeof(path[0])) return NULL;
    slash = wcsrchr(path, L'\\');
    if (slash) *slash = 0;
    else wcopy_trunc(path, sizeof(path) / sizeof(path[0]), L".");
    return wdup_s(path);
}

/* Buffered file output */

static BOOL write_all(HANDLE file, const void *data, size_t bytes) {
    const BYTE *cursor = (const BYTE *)data;
    while (bytes) {
        DWORD wrote = 0;
        DWORD chunk = bytes > MAXDWORD ? MAXDWORD : (DWORD)bytes;
        if (!WriteFile(file, cursor, chunk, &wrote, NULL) || !wrote || wrote > chunk) return FALSE;
        cursor += wrote;
        bytes -= wrote;
    }
    return TRUE;
}

static void writer_abort(TextWriter *writer) {
    if (writer->file != INVALID_HANDLE_VALUE) CloseHandle(writer->file);
    if (writer->temp_path[0]) DeleteFileW(writer->temp_path);
    free(writer->buffer);
    writer->buffer = NULL;
    writer->file = INVALID_HANDLE_VALUE;
    writer->temp_path[0] = 0;
}

static BOOL writer_open(TextWriter *writer, const wchar_t *path, TextEncoding encoding) {
    unsigned attempt;
    ZeroMemory(writer, sizeof(*writer));
    writer->file = INVALID_HANDLE_VALUE;
    writer->encoding = encoding;
    writer->buffer = (BYTE *)malloc(WRITE_BUFFER_BYTES);
    if (!writer->buffer) return FALSE;
    for (attempt = 0; attempt < 64; attempt++) {
        int n = swprintf(writer->temp_path, sizeof(writer->temp_path)/sizeof(writer->temp_path[0]),
                         L"%ls.tmp.%lu.%lu.%u", path, GetCurrentProcessId(), GetTickCount(), attempt);
        if (n < 0) break;
        writer->file = CreateFileW(writer->temp_path, GENERIC_WRITE, 0, NULL, CREATE_NEW,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
        if (writer->file != INVALID_HANDLE_VALUE) return TRUE;
        if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS) break;
    }
    /* An existing collision belongs to another writer. */
    writer->temp_path[0] = 0;
    writer_abort(writer);
    return FALSE;
}

static BOOL writer_flush(TextWriter *writer) {
    if (!write_all(writer->file, writer->buffer, writer->used)) return FALSE;
    writer->used = 0;
    return TRUE;
}

static BOOL writer_bytes(TextWriter *writer, const void *data, size_t bytes) {
    const BYTE *cursor = (const BYTE *)data;
    while (bytes) {
        size_t space = WRITE_BUFFER_BYTES - writer->used;
        size_t take = bytes < space ? bytes : space;
        if (!space) {
            if (!writer_flush(writer)) return FALSE;
            continue;
        }
        memcpy(writer->buffer + writer->used, cursor, take);
        writer->used += take;
        cursor += take;
        bytes -= take;
    }
    return TRUE;
}

static BOOL writer_text(TextWriter *writer, const wchar_t *text) {
    size_t remaining;
    UINT cp;
    if (!text) return TRUE;
    remaining = wcslen(text);
    if (writer->encoding == ENC_UTF16LE) {
        if (!valid_text_units(text, remaining)) return FALSE;
        return writer_bytes(writer, text, remaining * sizeof(wchar_t));
    }
    cp = writer->encoding == ENC_ANSI ? GetACP() : CP_UTF8;
    while (remaining) {
        int bytes;
        int take = remaining > ENCODE_CHUNK_CHARS ? ENCODE_CHUNK_CHARS : (int)remaining;
        BOOL substituted = FALSE;
        DWORD flags = cp == CP_UTF8 ? WC_ERR_INVALID_CHARS : WC_NO_BEST_FIT_CHARS;
        if (remaining > (size_t)take && text[take - 1] >= 0xD800 && text[take - 1] <= 0xDBFF) take--;
        bytes = WideCharToMultiByte(cp, flags, text, take,
                    (LPSTR)(writer->buffer + writer->used), (int)(WRITE_BUFFER_BYTES - writer->used),
                    NULL, cp == CP_UTF8 ? NULL : &substituted);
        if (!bytes && GetLastError() == ERROR_INSUFFICIENT_BUFFER && writer->used) {
            if (!writer_flush(writer)) return FALSE;
            continue;
        }
        if (bytes <= 0 || substituted) return FALSE;
        writer->used += (size_t)bytes;
        text += take;
        remaining -= (size_t)take;
    }
    return TRUE;
}

static BOOL writer_bom(TextWriter *writer) {
    static const BYTE utf8[] = {0xEF, 0xBB, 0xBF};
    static const BYTE utf16[] = {0xFF, 0xFE};
    if (writer->encoding == ENC_UTF8_BOM) return writer_bytes(writer, utf8, sizeof(utf8));
    if (writer->encoding == ENC_UTF16LE) return writer_bytes(writer, utf16, sizeof(utf16));
    return TRUE;
}

static BOOL writer_finish(TextWriter *writer, const wchar_t *path) {
    BOOL ok = writer_flush(writer) && FlushFileBuffers(writer->file);
    if (!CloseHandle(writer->file)) ok = FALSE;
    writer->file = INVALID_HANDLE_VALUE;
    if (ok) ok = MoveFileExW(writer->temp_path, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (ok) writer->temp_path[0] = 0;
    writer_abort(writer);
    return ok;
}

static BOOL write_utf8_literal_file(const wchar_t *path, const wchar_t *text) {
    TextWriter writer;
    if (!writer_open(&writer, path, ENC_UTF8)) return FALSE;
    if (!writer_text(&writer, text)) { writer_abort(&writer); return FALSE; }
    return writer_finish(&writer, path);
}

static BOOL ensure_default_config(wchar_t *out_path, size_t out_count) {
    wchar_t *dir = exe_directory();
    wchar_t cfgdir[MAX_PATH * 4];
    DWORD attrs, error;
    if (!dir) return FALSE;
    swprintf(cfgdir, sizeof(cfgdir)/sizeof(cfgdir[0]), L"%ls\\config", dir);
    free(dir);
    if (!CreateDirectoryW(cfgdir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) return FALSE;
    swprintf(out_path, out_count, L"%ls\\default.txt", cfgdir);
    attrs = GetFileAttributesW(out_path);
    if (attrs != INVALID_FILE_ATTRIBUTES) return !(attrs & FILE_ATTRIBUTE_DIRECTORY);
    error = GetLastError();
    if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) return FALSE;
    return write_utf8_literal_file(out_path, g_default_config_text);
}

/* Config parsing and application */

static void free_rule(PresetRule *rule) {
    int i;
    free(rule->name);
    free(rule->fallback_name);
    for (i = 0; i < rule->target_count; i++) free(rule->targets[i]);
    free(rule->targets);
}

static void free_rules(PresetRule *rules, int count) {
    int i;
    for (i = 0; i < count; i++) free_rule(&rules[i]);
    free(rules);
}

static wchar_t *trim_text(wchar_t *text) {
    wchar_t *end;
    while (iswspace((wint_t)*text)) text++;
    end = text + wcslen(text);
    while (end > text && iswspace((wint_t)end[-1])) end--;
    *end = 0;
    return text;
}

static BOOL split_targets(const wchar_t *text, wchar_t ***out, int *count) {
    int capacity = 1, used = 0;
    const wchar_t *cursor, *start = text;
    wchar_t **targets;
    for (cursor = text; *cursor; cursor++) if (*cursor == L'|') capacity++;
    targets = (wchar_t **)calloc((size_t)capacity, sizeof(*targets));
    if (!targets) return FALSE;
    for (cursor = text;; cursor++) {
        if (*cursor == L'|' || !*cursor) {
            const wchar_t *a = start, *b = cursor;
            while (a < b && iswspace((wint_t)*a)) a++;
            while (b > a && iswspace((wint_t)b[-1])) b--;
            if (a == b || !(targets[used] = wdup_n(a, (size_t)(b - a)))) break;
            used++;
            if (!*cursor) { *out = targets; *count = used; return TRUE; }
            start = cursor + 1;
        }
    }
    while (used) free(targets[--used]);
    free(targets);
    return FALSE;
}

static BOOL parse_rule_line(wchar_t *line, PresetRule *rule) {
    wchar_t *fields[5], *cursor = line;
    int count = 0;
    ZeroMemory(rule, sizeof(*rule));
    for (;;) {
        wchar_t *tab;
        if (count == 5) return FALSE;
        fields[count++] = cursor;
        tab = wcschr(cursor, L'\t');
        if (!tab) break;
        *tab = 0;
        cursor = tab + 1;
    }
    if (count < 3) return FALSE;
    for (int i = 0; i < count; i++) {
        fields[i] = trim_text(fields[i]);
        if (!*fields[i]) return FALSE;
    }
    if (count == 3) fields[3] = L"FIRST";
    if (_wcsicmp(fields[0], L"OPTION") && _wcsicmp(fields[0], L"VALUE")) return FALSE;
    rule->is_value = _wcsicmp(fields[0], L"VALUE") == 0;
    rule->all_matches = _wcsicmp(fields[3], L"ALL") == 0;
    rule->single_override = _wcsicmp(fields[3], L"SINGLE") == 0;
    if (!rule->all_matches && !rule->single_override && _wcsicmp(fields[3], L"FIRST")) return FALSE;
    if (rule->is_value && rule->single_override) return FALSE;
    rule->name = wdup_s(fields[1]);
    if (!rule->name) goto fail;
    if (count == 5 && !(rule->fallback_name = wdup_s(fields[4]))) goto fail;
    if (!split_targets(fields[2], &rule->targets, &rule->target_count)) goto fail;
    return TRUE;
fail:
    free_rule(rule);
    ZeroMemory(rule, sizeof(*rule));
    return FALSE;
}

static BOOL load_preset_file(const wchar_t *path, PresetRule **out_rules, int *out_count) {
    wchar_t *text = NULL, *cursor;
    TextEncoding encoding;
    PresetRule *rules = NULL;
    int count = 0, capacity = 0;
    *out_rules = NULL;
    *out_count = 0;
    if (!read_text_file(path, &text, &encoding)) return FALSE;
    cursor = text;
    while (*cursor) {
        wchar_t *line = cursor;
        PresetRule rule;
        while (*cursor && *cursor != L'\r' && *cursor != L'\n') cursor++;
        if (*cursor) {
            wchar_t newline = *cursor;
            *cursor++ = 0;
            if (newline == L'\r' && *cursor == L'\n') cursor++;
        }
        line = trim_text(line);
        if (!*line || *line == L'#') continue;
        if (!parse_rule_line(line, &rule)) goto fail;
        if (count == capacity) {
            int next_capacity = capacity ? capacity * 2 : 16;
            PresetRule *next = (PresetRule *)realloc(rules, (size_t)next_capacity * sizeof(*rules));
            if (!next) { free_rule(&rule); goto fail; }
            rules = next;
            capacity = next_capacity;
        }
        rules[count++] = rule;
    }
    free(text);
    if (!count) { free(rules); return FALSE; }
    *out_rules = rules;
    *out_count = count;
    return TRUE;
fail:
    free_rules(rules, count);
    free(text);
    return FALSE;
}

static int compatible_option_target(const BiosSetting *s, const PresetRule *r) {
    int t, i;
    for (t = 0; t < r->target_count; t++) {
        for (i = 0; i < s->option_count; i++) {
            if (wcscmp(s->options[i].label, r->targets[t]) == 0) return i;
        }
    }
    return -1;
}

/* Exact labels only. Auto, numeric, Yes/No, and other controls are not binary here. */
static BOOL is_enable_disable_only(const BiosSetting *s) {
    int i, enabled = 0, disabled = 0;
    if (s->type != SETTING_OPTIONS || s->option_count != 2) return FALSE;
    for (i = 0; i < s->option_count; i++) {
        const wchar_t *label = s->options[i].label;
        if (wcscmp(label, L"Enabled") == 0 || wcscmp(label, L"Enable") == 0) enabled++;
        else if (wcscmp(label, L"Disabled") == 0 || wcscmp(label, L"Disable") == 0) disabled++;
        else return FALSE;
    }
    return enabled == 1 && disabled == 1;
}

typedef struct {
    int found, changed, already, incompatible, policy_skipped, failed;
} RuleResult;

static int option_label_index(const BiosSetting *s, const wchar_t *label) {
    int i;
    if (s->type != SETTING_OPTIONS) return -1;
    for (i = 0; i < s->option_count; i++) {
        if (wcscmp(s->options[i].label, label) == 0) return i;
    }
    return -1;
}

static BOOL is_auto_disable_only(const BiosSetting *s) {
    return s->type == SETTING_OPTIONS && s->option_count == 2 &&
           option_label_index(s, L"Auto") >= 0 &&
           (option_label_index(s, L"Disabled") >= 0 || option_label_index(s, L"Disable") >= 0);
}

static BOOL rule_requests_enable(const PresetRule *pr) {
    int i;
    for (i = 0; i < pr->target_count; i++) {
        if (wcscmp(pr->targets[i], L"Enabled") == 0 || wcscmp(pr->targets[i], L"Enable") == 0) return TRUE;
    }
    return FALSE;
}

/* Names and labels are exact. The first compatible Auto-capable occurrence wins.
   No-Auto and Auto/Disabled-only entries do not consume that SINGLE slot. */
static RuleResult apply_rule(const PresetRule *pr, const wchar_t *name) {
    RuleResult result = {0};
    int i, first_done = 0;
    for (i = 0; i < g_setting_count; i++) {
        BiosSetting *s = &g_settings[i];
        int idx = -1, auto_idx = -1;
        BOOL binary, auto_disable = FALSE, consumes_slot;
        if (wcscmp(s->name, name) != 0) continue;
        result.found++;
        binary = !pr->is_value && is_enable_disable_only(s);
        if (!pr->is_value && s->type == SETTING_OPTIONS) {
            idx = compatible_option_target(s, pr);
            if (pr->single_override) {
                auto_idx = option_label_index(s, L"Auto");
                auto_disable = is_auto_disable_only(s);
                if (idx < 0 && auto_disable && rule_requests_enable(pr)) idx = auto_idx;
                if (idx >= 0 && auto_idx >= 0 && !auto_disable && first_done) idx = auto_idx;
            }
            if (idx < 0) { result.incompatible++; continue; }
        } else if (!(pr->is_value && s->type == SETTING_VALUE)) {
            result.incompatible++; continue;
        }
        if (!pr->single_override && !pr->all_matches && !binary && first_done) {
            result.policy_skipped++; continue;
        }
        consumes_slot = pr->single_override ? (auto_idx >= 0 && !auto_disable) : !binary;
        /* SINGLE reserves deterministically even if allocation fails. */
        if (pr->single_override && consumes_slot) first_done = 1;
        if ((!pr->is_value && s->selected_index == idx) ||
            (pr->is_value && wcscmp(s->value ? s->value : L"", pr->targets[0]) == 0)) {
            result.already++;
        } else {
            wchar_t *copy = NULL;
            if (pr->is_value) {
                copy = wdup_s(pr->targets[0]);
                if (!copy) { result.failed++; continue; }
            }
            if (!snapshot_before_auto(s)) { free(copy); result.failed++; continue; }
            if (pr->is_value) { free(s->value); s->value = copy; }
            else s->selected_index = idx;
            s->origin = ORIGIN_AUTO;
            update_modified(s);
            result.changed++;
        }
        if (!pr->single_override && consumes_slot) first_done = 1;
    }
    return result;
}

static RuleResult apply_preset_rule(const PresetRule *rule, const wchar_t **used_name) {
    RuleResult result = apply_rule(rule, rule->name);
    *used_name = rule->name;
    if (rule->fallback_name && result.found == result.incompatible) {
        RuleResult fallback = apply_rule(rule, rule->fallback_name);
        if (fallback.found) { result = fallback; *used_name = rule->fallback_name; }
    }
    return result;
}

static void apply_preset(void) {
    wchar_t path[MAX_PATH * 4], logpath[MAX_PATH * 4], msg[2048];
    PresetRule *rules = NULL;
    int rule_count = 0, r, chosen;
    int changed = 0, already = 0, missing = 0, incompatible = 0, skipped = 0, failed = 0;
    size_t cap = 1024, used;
    wchar_t *report, *dir;
    BOOL log_ok;
    HMENU menu;
    RECT rect;
    if (!g_loaded) return;
    menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, 1, L"Default config (5 settings)");
    AppendMenuW(menu, MF_STRING, 3, L"Choose custom config...");
    GetWindowRect(g_auto_btn, &rect);
    chosen = (int)TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY,
                               rect.left, rect.bottom, 0, g_main, NULL);
    DestroyMenu(menu);
    if (!chosen) return;
    path[0] = 0;
    if (chosen == 3) {
        OPENFILENAMEW ofn;
        ZeroMemory(&ofn, sizeof(ofn)); ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = g_main; ofn.lpstrFile = path;
        ofn.nMaxFile = sizeof(path)/sizeof(path[0]);
        ofn.lpstrFilter = L"Config text files\0*.txt\0All files\0*.*\0\0";
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameW(&ofn)) return;
    } else if (!ensure_default_config(path, sizeof(path)/sizeof(path[0]))) {
        MessageBoxW(g_main, L"Could not create/read the selected config.", APP_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    if (!load_preset_file(path, &rules, &rule_count)) {
        MessageBoxW(g_main, L"Invalid or unreadable config. No settings were changed.\nUse tab-separated TYPE, name, target(s), SINGLE/FIRST/ALL.", APP_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    for (r = 0; r < rule_count; r++) {
        cap += wcslen(rules[r].name) + 400;
        if (rules[r].fallback_name) cap += wcslen(rules[r].fallback_name);
    }
    report = (wchar_t *)calloc(cap, sizeof(wchar_t));
    if (!report) { free_rules(rules, rule_count); return; }
    used = (size_t)swprintf(report, cap,
        L"Vortex BIOS Editor v2.2.0 Prototype - last config run\r\n"
        L"Per-rule occurrence counts. Missing/incompatible settings remain unchanged.\r\n"
        L"Rule\tFound\tChanged\tAlready correct\tIncompatible\tFIRST skipped\tFailed\r\n");
    for (r = 0; r < rule_count; r++) {
        const wchar_t *name;
        RuleResult rr = apply_preset_rule(&rules[r], &name);
        changed += rr.changed; already += rr.already;
        if (!rr.found) missing++;
        incompatible += rr.incompatible; skipped += rr.policy_skipped; failed += rr.failed;
        used += (size_t)swprintf(report + used, cap - used, L"%ls\t%d\t%d\t%d\t%d\t%d\t%d\r\n",
            name, rr.found, rr.changed, rr.already, rr.incompatible, rr.policy_skipped, rr.failed);
    }
    free_rules(rules, rule_count);
    dir = exe_directory();
    logpath[0] = 0;
    log_ok = FALSE;
    if (dir) {
        swprintf(logpath, sizeof(logpath)/sizeof(logpath[0]), L"%ls\\last_config_report.txt", dir);
        free(dir);
        log_ok = write_utf8_literal_file(logpath, report);
    }
    free(report);
    if (changed) g_saved_since_change = FALSE;
    populate_list(); update_editor();
    swprintf(msg, sizeof(msg)/sizeof(msg[0]),
        L"Config applied.\n\nRules: %d\nSettings changed: %d\nAlready correct: %d\nMissing rules: %d\n"
        L"Incompatible occurrences: %d\nFIRST policy skipped: %d\nFailed changes: %d\n\n"
        L"Config: %ls\n\nReport: %ls\n\nReview changes before exporting. No firmware has been written.",
        rule_count, changed, already, missing, incompatible, skipped, failed, path,
        log_ok ? logpath : L"Could not save report (check folder permissions).");
    MessageBoxW(g_main, msg, APP_NAME, MB_OK | (failed ? MB_ICONWARNING : MB_ICONINFORMATION));
}

/* Export and file dialogs */

static BOOL write_line_for_export(TextWriter *writer, int line_idx, BOOL force_render) {
    int si, oi;
    BiosSetting *setting;
    if (line_idx < 0 || line_idx >= g_line_count) return FALSE;
    si = g_line_setting ? g_line_setting[line_idx] : -1;
    oi = g_line_option ? g_line_option[line_idx] : -1;
    if (si < 0 || si >= g_setting_count)
        return writer_text(writer, g_lines[line_idx].text);
    setting = &g_settings[si];
    if (!setting->modified && !force_render)
        return writer_text(writer, g_lines[line_idx].text);
    if (oi >= 0) {
        const BiosOption *option = &setting->options[oi];
        return writer_text(writer, option->prefix) &&
               writer_text(writer, oi == setting->selected_index ? L"*" : L"") &&
               writer_text(writer, option->tail);
    }
    if (oi == -2) {
        return writer_text(writer, setting->value_prefix) && writer_text(writer, setting->value) &&
               writer_text(writer, setting->value_suffix);
    }
    return writer_text(writer, g_lines[line_idx].text);
}

static BOOL export_document(const wchar_t *path, BOOL changes_only) {
    TextWriter writer;
    int i, sidx;
    if (!g_loaded || (changes_only && count_modified() == 0)) return FALSE;
    if (!writer_open(&writer, path, g_encoding)) return FALSE;
    if (!writer_bom(&writer)) goto fail;
    if (!changes_only) {
        for (i = 0; i < g_line_count; i++) {
            if (!write_line_for_export(&writer, i, FALSE)) goto fail;
        }
    } else {
        for (i = 0; i < g_header_end; i++) {
            if (!writer_text(&writer, g_lines[i].text)) goto fail;
        }
        for (sidx = 0; sidx < g_setting_count; sidx++) {
            const BiosSetting *setting = &g_settings[sidx];
            if (!setting->modified) continue;
            for (i = setting->block_start; i < setting->block_end; i++) {
                if (!write_line_for_export(&writer, i, TRUE)) goto fail;
            }
        }
    }
    return writer_finish(&writer, path);
fail:
    writer_abort(&writer);
    return FALSE;
}

static BOOL export_full_file(const wchar_t *path) {
    return export_document(path, FALSE);
}

static BOOL export_changes_file(const wchar_t *path) {
    return export_document(path, TRUE);
}

static void derive_default_name(wchar_t *out, size_t cap, BOOL changes) {
    const wchar_t *base = wcsrchr(g_current_path, L'\\');
    wchar_t temp[MAX_PATH * 2], *dot;
    if (!base) base = g_current_path; else base++;
    wcopy_trunc(temp, sizeof(temp) / sizeof(temp[0]), base);
    dot = wcsrchr(temp, L'.'); if (dot) *dot = 0;
    swprintf(out, cap, L"%ls_%ls.txt", temp, changes ? L"changes_only" : L"edited");
}

static void source_directory(wchar_t *out, size_t cap) {
    wchar_t *slash;
    wcopy_trunc(out, cap, g_current_path);
    slash = wcsrchr(out, L'\\');
    if (slash) *slash = 0; else wcopy_trunc(out, cap, L".");
}

static BOOL choose_save_path(wchar_t *out, size_t cap, BOOL changes) {
    OPENFILENAMEW ofn;
    wchar_t initdir[MAX_PATH * 4], name[MAX_PATH * 2];
    ZeroMemory(&ofn, sizeof(ofn));
    derive_default_name(name, sizeof(name)/sizeof(name[0]), changes);
    wcopy_trunc(out, cap, name);
    source_directory(initdir, sizeof(initdir)/sizeof(initdir[0]));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_main;
    ofn.lpstrFilter = L"Text files (*.txt)\0*.txt\0All files (*.*)\0*.*\0\0";
    ofn.lpstrFile = out;
    ofn.nMaxFile = (DWORD)cap;
    ofn.lpstrInitialDir = initdir;
    ofn.lpstrDefExt = L"txt";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    return GetSaveFileNameW(&ofn);
}

static void save_full_dialog(void) {
    wchar_t path[MAX_PATH * 4];
    if (!g_loaded) return;
    if (!choose_save_path(path, sizeof(path)/sizeof(path[0]), FALSE)) return;
    if (!export_full_file(path)) {
        MessageBoxW(g_main, L"Could not save the modified BIOS file.", APP_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    g_saved_since_change = TRUE;
    MessageBoxW(g_main, L"Modified BIOS file saved successfully.", APP_NAME, MB_OK | MB_ICONINFORMATION);
}

static void save_changes_dialog(void) {
    wchar_t path[MAX_PATH * 4];
    wchar_t msg[256];
    int n = count_modified();
    if (!g_loaded) return;
    if (!n) { MessageBoxW(g_main, L"There are no changes to export.", APP_NAME, MB_OK | MB_ICONINFORMATION); return; }
    if (!choose_save_path(path, sizeof(path)/sizeof(path[0]), TRUE)) return;
    if (!export_changes_file(path)) {
        MessageBoxW(g_main, L"Could not save the changes-only file.", APP_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    g_saved_since_change = TRUE;
    swprintf(msg, sizeof(msg)/sizeof(msg[0]), L"Changes-only file saved successfully.\n\n%d changed setting(s) were included.", n);
    MessageBoxW(g_main, msg, APP_NAME, MB_OK | MB_ICONINFORMATION);
}

static BOOL confirm_discard_if_needed(void) {
    if (!g_loaded || !count_modified() || g_saved_since_change) return TRUE;
    return MessageBoxW(g_main, L"You have changes that have not been exported. Continue without saving them?",
                       APP_NAME, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
}

static void set_document_buttons(BOOL enabled) {
    EnableWindow(g_auto_btn, enabled);
    EnableWindow(g_undo_auto_btn, enabled);
    EnableWindow(g_undo_all_btn, enabled);
    EnableWindow(g_revert_btn, enabled);
    EnableWindow(g_save_full_btn, enabled);
    EnableWindow(g_save_changes_btn, enabled);
}

static void clear_document_ui(void) {
    g_filtered_count = 0;
    ListView_SetItemCountEx(g_list, 0, LVSICF_NOINVALIDATEALL);
    SetWindowTextW(g_search, L"");
    g_selected_setting = -1;
    update_editor();
    set_document_buttons(FALSE);
    set_status_text();
}

static void open_file_dialog(void) {
    OPENFILENAMEW ofn;
    wchar_t path[MAX_PATH * 4] = L"";
    if (!confirm_discard_if_needed()) return;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_main;
    ofn.lpstrFilter = L"SceWin text files (*.txt)\0*.txt\0All files (*.*)\0*.*\0\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = (DWORD)(sizeof(path)/sizeof(path[0]));
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&ofn)) return;
    if (!load_document(path)) {
        clear_document_ui();
        MessageBoxW(g_main, L"This file could not be parsed as an active SceWin/AMISCE settings export.", APP_NAME, MB_OK | MB_ICONERROR);
        return;
    }
    SetWindowTextW(g_search, L"");
    set_document_buttons(TRUE);
    populate_list(); update_editor();
}

/* Window controls and drawing */

static LRESULT CALLBACK EditorControlProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_MOUSEWHEEL && g_list) {
        SendMessageW(g_list, WM_MOUSEWHEEL, wParam, lParam);
        return 0;
    }
    if (hwnd == g_combo && g_combo_old_proc) return CallWindowProcW(g_combo_old_proc, hwnd, msg, wParam, lParam);
    if (hwnd == g_combo_list && g_combo_list_old_proc) return CallWindowProcW(g_combo_list_old_proc, hwnd, msg, wParam, lParam);
    if (hwnd == g_value_edit && g_value_old_proc) return CallWindowProcW(g_value_old_proc, hwnd, msg, wParam, lParam);
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static void on_list_selection(void) {
    int row = ListView_GetNextItem(g_list, -1, LVNI_SELECTED);
    if (row < 0 || row >= g_filtered_count) {
        g_selected_setting = -1;
        update_editor();
        return;
    }
    g_selected_setting = g_filtered_indices[row];
    update_editor();
}

static void layout_controls(int w, int h) {
    const int margin = 10, top1 = 10, bh = 28, gap = 6, top2 = 48, status_h = 22;
    int x = margin;
    int main_top = 82;
    int main_h = h - main_top - status_h - margin;
    int left_w = (w * 61) / 100;
    int right_x, right_w, ry;
    if (left_w < 560) left_w = 560;
    if (left_w > w - 330) left_w = w - 330;
    right_x = left_w + margin * 2;
    right_w = w - right_x - margin;

    MoveWindow(g_open_btn, x, top1, 88, bh, TRUE); x += 88 + gap;
    MoveWindow(g_auto_btn, x, top1, 112, bh, TRUE); x += 112 + gap;
    MoveWindow(g_undo_auto_btn, x, top1, 102, bh, TRUE); x += 102 + gap;
    MoveWindow(g_undo_all_btn, x, top1, 82, bh, TRUE); x += 82 + gap;
    MoveWindow(g_revert_btn, x, top1, 110, bh, TRUE); x += 110 + gap;
    MoveWindow(g_save_full_btn, x, top1, 92, bh, TRUE); x += 92 + gap;
    MoveWindow(g_save_changes_btn, x, top1, 112, bh, TRUE);

    MoveWindow(g_search, margin + 58, top2, left_w - 68, 25, TRUE);
    MoveWindow(g_list, margin, main_top, left_w, main_h, TRUE);
    MoveWindow(g_status, margin, h - status_h - 4, w - margin * 2, status_h, TRUE);

    ry = main_top;
    MoveWindow(g_editor_label, right_x, ry, right_w, 20, TRUE); ry += 22;
    MoveWindow(g_name, right_x, ry, right_w, 24, TRUE); ry += 32;
    MoveWindow(g_current, right_x, ry, right_w, 22, TRUE); ry += 25;
    MoveWindow(g_default, right_x, ry, right_w, 22, TRUE); ry += 25;
    MoveWindow(g_type, right_x, ry, right_w, 22, TRUE); ry += 30;
    MoveWindow(g_quick_a, right_x, ry, (right_w-gap)/2, 30, TRUE);
    MoveWindow(g_quick_b, right_x + (right_w-gap)/2 + gap, ry, (right_w-gap)/2, 30, TRUE); ry += 38;
    MoveWindow(g_combo, right_x, ry, right_w, 220, TRUE); ry += 34;
    MoveWindow(g_value_edit, right_x, ry, right_w - 88, 26, TRUE);
    MoveWindow(g_value_apply, right_x + right_w - 82, ry, 82, 26, TRUE); ry += 36;
    MoveWindow(g_help, right_x, ry, right_w, h - ry - status_h - margin - 8, TRUE);
}

static void create_list_columns(void) {
    LVCOLUMNW c;
    ZeroMemory(&c, sizeof(c)); c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    c.pszText = L"Setting"; c.cx = 315; c.iSubItem = 0; ListView_InsertColumn(g_list, 0, &c);
    c.pszText = L"Current"; c.cx = 170; c.iSubItem = 1; ListView_InsertColumn(g_list, 1, &c);
    c.pszText = L"Changed"; c.cx = 70; c.iSubItem = 2; ListView_InsertColumn(g_list, 2, &c);
    c.pszText = L"Type"; c.cx = 70; c.iSubItem = 3; ListView_InsertColumn(g_list, 3, &c);
}

static HWND mk(const wchar_t *cls, const wchar_t *text, DWORD style, int id) {
    return CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                           0,0,10,10, g_main, (HMENU)(INT_PTR)id, g_instance, NULL);
}

static HWND mk_button(const wchar_t *text, int id) {
    return mk(L"BUTTON", text, BS_OWNERDRAW, id);
}

static void create_controls(void) {
    g_open_btn = mk_button(L"Open BIOS", IDC_OPEN);
    g_auto_btn = mk_button(L"Apply Config...", IDC_APPLY_AUTO);
    g_undo_auto_btn = mk_button(L"Undo Config", IDC_UNDO_AUTO);
    g_undo_all_btn = mk_button(L"Undo All", IDC_UNDO_ALL);
    g_revert_btn = mk_button(L"Revert Selected", IDC_REVERT_SELECTED);
    g_save_full_btn = mk_button(L"Save Full", IDC_SAVE_FULL);
    g_save_changes_btn = mk_button(L"Changes Only", IDC_SAVE_CHANGES);

    CreateWindowExW(0, L"STATIC", L"Search:", WS_CHILD | WS_VISIBLE, 10,48,50,24, g_main, NULL, g_instance, NULL);
    g_search = mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, IDC_SEARCH);

    g_list = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | LVS_OWNERDATA,
                             0,0,10,10, g_main, (HMENU)(INT_PTR)IDC_LIST, g_instance, NULL);
    ListView_SetExtendedListViewStyle(g_list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_GRIDLINES);
    ListView_SetBkColor(g_list, CLR_BG);
    ListView_SetTextBkColor(g_list, CLR_BG);
    ListView_SetTextColor(g_list, CLR_TEXT);
    create_list_columns();

    g_editor_label = mk(L"STATIC", L"Selected setting", SS_LEFT, IDC_EDITOR_LABEL);
    g_name = mk(L"EDIT", L"No setting selected", WS_BORDER | ES_READONLY | ES_AUTOHSCROLL, IDC_NAME);
    g_current = mk(L"STATIC", L"", SS_LEFT, IDC_CURRENT);
    g_default = mk(L"STATIC", L"", SS_LEFT, IDC_DEFAULT);
    g_type = mk(L"STATIC", L"", SS_LEFT, IDC_TYPE);
    g_quick_a = mk_button(L"", IDC_QUICK_A);
    g_quick_b = mk_button(L"", IDC_QUICK_B);
    g_combo = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL,
                              0,0,10,200, g_main, (HMENU)(INT_PTR)IDC_COMBO, g_instance, NULL);
    g_value_edit = mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, IDC_VALUE_EDIT);
    g_value_apply = mk_button(L"Apply", IDC_VALUE_APPLY);
    g_help = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                             0,0,10,10, g_main, (HMENU)(INT_PTR)IDC_HELP_TEXT, g_instance, NULL);
    g_status = mk(L"STATIC", L"Open an SceWin / BIOSSettings .txt file to begin.", SS_LEFT, IDC_STATUS);

    g_combo_old_proc = (WNDPROC)SetWindowLongPtrW(g_combo, GWLP_WNDPROC, (LONG_PTR)EditorControlProc);
    {
        COMBOBOXINFO cbi;
        ZeroMemory(&cbi, sizeof(cbi));
        cbi.cbSize = sizeof(cbi);
        if (GetComboBoxInfo(g_combo, &cbi) && cbi.hwndList) {
            g_combo_list = cbi.hwndList;
            g_combo_list_old_proc = (WNDPROC)SetWindowLongPtrW(g_combo_list, GWLP_WNDPROC, (LONG_PTR)EditorControlProc);
        }
    }
    g_value_old_proc = (WNDPROC)SetWindowLongPtrW(g_value_edit, GWLP_WNDPROC, (LONG_PTR)EditorControlProc);

    hide_editor_controls();
    set_document_buttons(FALSE);
}

static void handle_quick_button(HWND btn) {
    BiosSetting *s;
    LONG_PTR data;
    if (g_selected_setting < 0 || g_selected_setting >= g_setting_count) return;
    s = &g_settings[g_selected_setting];
    data = GetWindowLongPtrW(btn, GWLP_USERDATA);
    if (s->type == SETTING_OPTIONS) apply_option_index(g_selected_setting, (int)data, ORIGIN_MANUAL);
    else if (s->type == SETTING_VALUE) apply_value_text(g_selected_setting, data ? L"1" : L"0", ORIGIN_MANUAL);
}

static void draw_owner_button(const DRAWITEMSTRUCT *dis) {
    wchar_t text[256];
    RECT r;
    COLORREF fg, border;
    HBRUSH fill;
    int old_mode;
    if (!dis || dis->CtlType != ODT_BUTTON) return;
    r = dis->rcItem;
    GetWindowTextW(dis->hwndItem, text, (int)(sizeof(text)/sizeof(text[0])));
    if (dis->itemState & ODS_DISABLED) {
        fill = g_brush_panel;
        fg = CLR_MUTED;
        border = CLR_BORDER;
    } else if (dis->itemState & ODS_SELECTED) {
        fill = g_brush_gold_dark;
        fg = CLR_TEXT;
        border = CLR_GOLD;
    } else {
        fill = g_brush_control;
        fg = CLR_TEXT;
        border = CLR_GOLD;
    }
    FillRect(dis->hDC, &r, fill);
    {
        HPEN pen = CreatePen(PS_SOLID, 1, border);
        HPEN oldpen = (HPEN)SelectObject(dis->hDC, pen);
        HGDIOBJ oldbrush = SelectObject(dis->hDC, GetStockObject(NULL_BRUSH));
        Rectangle(dis->hDC, r.left, r.top, r.right, r.bottom);
        SelectObject(dis->hDC, oldbrush);
        SelectObject(dis->hDC, oldpen);
        DeleteObject(pen);
    }
    SetTextColor(dis->hDC, fg);
    SetBkColor(dis->hDC, CLR_CONTROL);
    old_mode = SetBkMode(dis->hDC, TRANSPARENT);
    DrawTextW(dis->hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SetBkMode(dis->hDC, old_mode);
    if ((dis->itemState & ODS_FOCUS) && !(dis->itemState & ODS_DISABLED)) {
        InflateRect(&r, -3, -3);
        DrawFocusRect(dis->hDC, &r);
    }
}

static void draw_owner_combo(const DRAWITEMSTRUCT *dis) {
    wchar_t stack_text[256] = L"";
    wchar_t *text = stack_text;
    RECT r;
    BOOL selected;
    int old_mode;
    if (!dis || dis->CtlType != ODT_COMBOBOX) return;
    r = dis->rcItem;
    selected = (dis->itemState & ODS_SELECTED) != 0;
    FillRect(dis->hDC, &r, selected ? g_brush_gold_dark : g_brush_control);
    if (dis->itemID != (UINT)-1) {
        LRESULT len = SendMessageW(dis->hwndItem, CB_GETLBTEXTLEN, dis->itemID, 0);
        if (len >= 0) {
            if ((size_t)len + 1 > sizeof(stack_text)/sizeof(stack_text[0])) {
                text = (wchar_t *)calloc((size_t)len + 1, sizeof(wchar_t));
                if (!text) text = stack_text;
            }
            if ((size_t)len < sizeof(stack_text)/sizeof(stack_text[0]) || text != stack_text)
                SendMessageW(dis->hwndItem, CB_GETLBTEXT, dis->itemID, (LPARAM)text);
        }
    } else {
        GetWindowTextW(dis->hwndItem, text, (int)(sizeof(stack_text)/sizeof(stack_text[0])));
    }
    r.left += 7;
    SetTextColor(dis->hDC, CLR_TEXT);
    old_mode = SetBkMode(dis->hDC, TRANSPARENT);
    DrawTextW(dis->hDC, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SetBkMode(dis->hDC, old_mode);
    if (text != stack_text) free(text);
}

static LRESULT list_custom_draw(NMLVCUSTOMDRAW *cd) {
    if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
        BOOL selected = (ListView_GetItemState(g_list, (int)cd->nmcd.dwItemSpec, LVIS_SELECTED) & LVIS_SELECTED) != 0;
        cd->clrText = CLR_TEXT;
        cd->clrTextBk = selected ? CLR_GOLD_DARK : CLR_BG;
        return CDRF_DODEFAULT;
    }
    return CDRF_DODEFAULT;
}

static LRESULT header_custom_draw(NMCUSTOMDRAW *cd) {
    if (cd->dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    if (cd->dwDrawStage == CDDS_ITEMPREPAINT) {
        wchar_t text[128] = L"";
        HDITEMW hi;
        RECT r = cd->rc;
        int old_mode;
        ZeroMemory(&hi, sizeof(hi));
        hi.mask = HDI_TEXT;
        hi.pszText = text;
        hi.cchTextMax = (int)(sizeof(text)/sizeof(text[0]));
        Header_GetItem((HWND)cd->hdr.hwndFrom, (int)cd->dwItemSpec, &hi);
        FillRect(cd->hdc, &r, g_brush_panel);
        FrameRect(cd->hdc, &r, g_brush_border);
        r.left += 7;
        SetTextColor(cd->hdc, CLR_GOLD);
        old_mode = SetBkMode(cd->hdc, TRANSPARENT);
        DrawTextW(cd->hdc, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        SetBkMode(cd->hdc, old_mode);
        return CDRF_SKIPDEFAULT;
    }
    return CDRF_DODEFAULT;
}

static void enable_dark_titlebar(HWND hwnd) {
    typedef HRESULT (WINAPI *DwmSetWindowAttributeFn)(HWND, DWORD, LPCVOID, DWORD);
    HMODULE mod = LoadLibraryW(L"dwmapi.dll");
    if (mod) {
        DwmSetWindowAttributeFn fn;
        FARPROC address = GetProcAddress(mod, "DwmSetWindowAttribute");
        memcpy(&fn, &address, sizeof(fn));
        if (fn) {
            BOOL enabled = TRUE;
            HRESULT hr = fn(hwnd, 20, &enabled, sizeof(enabled)); /* Windows 10 20H1+ / Windows 11 */
            if (FAILED(hr)) fn(hwnd, 19, &enabled, sizeof(enabled)); /* older Windows 10 builds */
        }
        FreeLibrary(mod);
    }
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ERASEBKGND:
        if (g_brush_bg) {
            RECT r; GetClientRect(hwnd, &r); FillRect((HDC)wParam, &r, g_brush_bg); return 1;
        }
        break;
    case WM_CREATE:
        g_main = hwnd;
        g_brush_bg = CreateSolidBrush(CLR_BG);
        g_brush_panel = CreateSolidBrush(CLR_PANEL);
        g_brush_control = CreateSolidBrush(CLR_CONTROL);
        g_brush_gold_dark = CreateSolidBrush(CLR_GOLD_DARK);
        g_brush_border = CreateSolidBrush(CLR_BORDER);
        enable_dark_titlebar(hwnd);
        create_controls();
        return 0;
    case WM_SIZE:
        layout_controls(LOWORD(lParam), HIWORD(lParam));
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lParam;
        mmi->ptMinTrackSize.x = 1000;
        mmi->ptMinTrackSize.y = 600;
        return 0;
    }
    case WM_MOUSEWHEEL:
        if (g_list) { SendMessageW(g_list, WM_MOUSEWHEEL, wParam, lParam); return 0; }
        break;
    case WM_TIMER:
        if (wParam == TIMER_SEARCH_DEBOUNCE) {
            KillTimer(hwnd, TIMER_SEARCH_DEBOUNCE);
            populate_list();
            return 0;
        }
        break;
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wParam;
        HWND ctl = (HWND)lParam;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, ctl == g_editor_label ? CLR_GOLD : (ctl == g_status ? CLR_MUTED : CLR_TEXT));
        return (LRESULT)g_brush_bg;
    }
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)wParam;
        SetTextColor(dc, CLR_TEXT);
        SetBkColor(dc, CLR_CONTROL);
        return (LRESULT)g_brush_control;
    }
    case WM_CTLCOLORLISTBOX: {
        HDC dc = (HDC)wParam;
        SetTextColor(dc, CLR_TEXT);
        SetBkColor(dc, CLR_CONTROL);
        return (LRESULT)g_brush_control;
    }
    case WM_MEASUREITEM: {
        MEASUREITEMSTRUCT *mis = (MEASUREITEMSTRUCT *)lParam;
        if (mis && mis->CtlType == ODT_COMBOBOX) {
            mis->itemHeight = 24;
            return TRUE;
        }
        break;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *dis = (DRAWITEMSTRUCT *)lParam;
        if (dis && dis->CtlType == ODT_BUTTON) { draw_owner_button(dis); return TRUE; }
        if (dis && dis->CtlType == ODT_COMBOBOX) { draw_owner_combo(dis); return TRUE; }
        break;
    }
    case WM_NOTIFY: {
        NMHDR *hdr = (NMHDR *)lParam;
        if (hdr->hwndFrom == g_list && hdr->code == LVN_GETDISPINFOW) {
            NMLVDISPINFOW *di = (NMLVDISPINFOW *)lParam;
            int row = di->item.iItem;
            if ((di->item.mask & LVIF_TEXT) && row >= 0 && row < g_filtered_count) {
                BiosSetting *s = &g_settings[g_filtered_indices[row]];
                if (di->item.iSubItem == 0) di->item.pszText = s->name;
                else if (di->item.iSubItem == 1) di->item.pszText = (LPWSTR)setting_current_value(s);
                else if (di->item.iSubItem == 2) di->item.pszText = (LPWSTR)origin_name(s);
                else if (di->item.iSubItem == 3) di->item.pszText = (LPWSTR)type_name(s->type);
            }
            return 0;
        }
        if (hdr->hwndFrom == g_list && hdr->code == NM_CUSTOMDRAW)
            return list_custom_draw((NMLVCUSTOMDRAW *)lParam);
        if (hdr->hwndFrom == ListView_GetHeader(g_list) && hdr->code == NM_CUSTOMDRAW)
            return header_custom_draw((NMCUSTOMDRAW *)lParam);
        if (hdr->hwndFrom == g_list && hdr->code == LVN_ITEMCHANGED) {
            NMLISTVIEW *lv = (NMLISTVIEW *)lParam;
            if ((lv->uChanged & LVIF_STATE) && (lv->uNewState & LVIS_SELECTED)) on_list_selection();
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam), code = HIWORD(wParam);
        if (id == IDC_OPEN && code == BN_CLICKED) open_file_dialog();
        else if (id == IDC_APPLY_AUTO && code == BN_CLICKED) apply_preset();
        else if (id == IDC_UNDO_AUTO && code == BN_CLICKED) undo_auto();
        else if (id == IDC_UNDO_ALL && code == BN_CLICKED) undo_all();
        else if (id == IDC_REVERT_SELECTED && code == BN_CLICKED) revert_selected();
        else if (id == IDC_SAVE_FULL && code == BN_CLICKED) save_full_dialog();
        else if (id == IDC_SAVE_CHANGES && code == BN_CLICKED) save_changes_dialog();
        else if (id == IDC_SEARCH && code == EN_CHANGE) {
            /* Paint typed text now; filtering happens after a short idle period. */
            RedrawWindow(g_search, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW);
            KillTimer(hwnd, TIMER_SEARCH_DEBOUNCE);
            SetTimer(hwnd, TIMER_SEARCH_DEBOUNCE, SEARCH_DEBOUNCE_MS, NULL);
        }
        else if (id == IDC_QUICK_A && code == BN_CLICKED) handle_quick_button(g_quick_a);
        else if (id == IDC_QUICK_B && code == BN_CLICKED) handle_quick_button(g_quick_b);
        else if (id == IDC_COMBO && code == CBN_SELCHANGE && !g_updating_editor) {
            int sel = (int)SendMessageW(g_combo, CB_GETCURSEL, 0, 0);
            if (sel >= 0) apply_option_index(g_selected_setting, sel, ORIGIN_MANUAL);
        } else if (id == IDC_VALUE_APPLY && code == BN_CLICKED) {
            wchar_t buf[MAX_EDIT_VALUE + 4];
            GetWindowTextW(g_value_edit, buf, (int)(sizeof(buf)/sizeof(buf[0])));
            apply_value_text(g_selected_setting, buf, ORIGIN_MANUAL);
        }
        return 0;
    }
    case WM_CLOSE:
        if (!confirm_discard_if_needed()) return 0;
        DestroyWindow(hwnd); return 0;
    case WM_DESTROY:
        KillTimer(hwnd, TIMER_SEARCH_DEBOUNCE);
        free_document();
        if (g_brush_bg) DeleteObject(g_brush_bg);
        if (g_brush_panel) DeleteObject(g_brush_panel);
        if (g_brush_control) DeleteObject(g_brush_control);
        if (g_brush_gold_dark) DeleteObject(g_brush_gold_dark);
        if (g_brush_border) DeleteObject(g_brush_border);
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

/* Application entry */

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrev, PWSTR cmdLine, int showCmd) {
    WNDCLASSEXW wc;
    INITCOMMONCONTROLSEX icc;
    MSG msg = {0};
    (void)hPrev; (void)cmdLine;
    g_instance = hInstance;

    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.hInstance = hInstance;
    wc.lpfnWndProc = WndProc;
    wc.lpszClassName = L"VortexBiosEditorWindow";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    wc.hIconSm = wc.hIcon;
    wc.hbrBackground = NULL;
    if (!RegisterClassExW(&wc)) return 1;

    g_main = CreateWindowExW(0, wc.lpszClassName, APP_NAME,
                             WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             CW_USEDEFAULT, CW_USEDEFAULT, 1200, 760,
                             NULL, NULL, hInstance, NULL);
    if (!g_main) return 2;
    ShowWindow(g_main, showCmd);
    UpdateWindow(g_main);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}