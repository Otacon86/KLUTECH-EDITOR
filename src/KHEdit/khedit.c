/* ============================================================================
 * Projekt:  KLUTECH EDITOR v0.2701 (KHEDIT.EXE)
 * Datei:    khedit.c
 * Autor:    Otacon86
 * Lizenz:   Open Source / Freeware (MIT License)
 * Zweck:    Hauptprogramm in 16-Bit C (Open Watcom 16-Bit MS-DOS).
 *           - CUA-Oberflaeche "KLUTECH EDITOR v0.2701"
 *           - Menueleiste: Datei, Bearbeiten, Suchen, Optionen
 *           - Textbearbeitung, Dateiverwaltung, Zwischenablage, Suchen
 *           - Cursor-Navigation, INT 24h Critical-Error-Schutz & sauberes Ende
 * ============================================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dos.h>
#include <direct.h>
#include "ui.h"

#ifndef SCAN_ALT_V
#define SCAN_ALT_V        0x2F
#endif
#ifndef SCAN_ALT_O
#define SCAN_ALT_O        0x18
#endif
#ifndef SCAN_ALT_A
#define SCAN_ALT_A        0x1E
#endif

#define APP_TITLE         "KLUTECH EDITOR v0.2701"
#define APP_AUTHOR        "Otacon86"
#define APP_LICENSE       "Open Source / Freeware (MIT License)"
#define HELP_FILENAME     "KHEDIT.HLP"

#define MAX_LINES         200
#define MAX_LINE_LEN      128
#define MAX_MENU_ITEMS    6
#define TAB_WIDTH         4

/* Menueeintrag-Definition */
typedef struct {
    const char *label;      /* Beschriftung ("---" = Trennlinie) */
    const char *shortcut;   /* Rechtsbuendige Tastenanzeige */
    unsigned char hotkey;   /* Grossbuchstabe fuer Schnelltaste */
    int cmd_id;             /* Aktions-ID */
} MenuItem;

typedef struct {
    int x;                  /* Linke Spalte des Dropdowns */
    int width;              /* Gesamtbreite inklusive Rahmen */
    int count;              /* Anzahl der Menueeintraege */
    MenuItem items[MAX_MENU_ITEMS];
} MenuDef;

/* Kommando-IDs */
enum {
    CMD_NONE = 0,
    CMD_FILE_NEW,
    CMD_FILE_OPEN,
    CMD_FILE_SAVE,
    CMD_FILE_SAVEAS,
    CMD_FILE_EXIT,
    CMD_EDIT_CUT,
    CMD_EDIT_COPY,
    CMD_EDIT_PASTE,
    CMD_EDIT_CLEAR,
    CMD_SEARCH_FIND,
    CMD_SEARCH_NEXT,
    CMD_HELP_INFO
};

/* Globaler Editor-Zustand */
typedef struct {
    char filename[128];
    char lines[MAX_LINES][MAX_LINE_LEN];
    int  line_count;
    int  cur_line;          /* 0-basierter Zeilenindex im Puffer */
    int  cur_col;           /* 0-basierter Spaltenindex in Zeile */
    int  scroll_y;          /* Erste sichtbare Textzeile */
    int  scroll_x;          /* Erste sichtbare Spalte */
    int  insert_mode;       /* 1 = Einfuegen, 0 = Ueberschreiben */
    int  dirty;             /* 1 = ungespeicherte Aenderungen */
    int  running;           /* 1 = Hauptschleife aktiv */
    int  active_menu;       /* MENU_NONE oder 0..3 */
    int  selected_item;     /* Aktiver Menueeintrag im Dropdown */
    int  menu_open;         /* 1 = Dropdown aufgeklappt */
    char clipboard[MAX_LINE_LEN];
    int  has_clipboard;
    char search_term[64];
    char status_msg[64];
} EditorState;

static EditorState g_ed;

/* ============================================================================
 * INT 24h Critical-Error-Handler (verhindert DOS-Abort-Prompt im VRAM)
 * ============================================================================ */
static void (__interrupt __far *g_old_int24)(void) = NULL;
static volatile int g_crit_error_flag = 0;

static void __interrupt __far kh_int24_handler(union INTPACK r)
{
    g_crit_error_flag = 1;
    /* AL = 3 => DOS "Fail" ueber INTPACK auf dem Stack (kein manueller iret!) */
    r.h.al = 3;
}

static void install_crit_handler(void)
{
    if (g_old_int24 == NULL) {
        g_old_int24 = _dos_getvect(0x24);
        _dos_setvect(0x24, (void (__interrupt __far *)(void))kh_int24_handler);
    }
}

static void remove_crit_handler(void)
{
    if (g_old_int24 != NULL) {
        _dos_setvect(0x24, g_old_int24);
        g_old_int24 = NULL;
    }
}

/* ============================================================================
 * Datei-Dialog: Globale Instanz und Bildschirm-Save/Restore
 * ============================================================================ */
FileDialog g_filedlg;

/* Puffer zum Speichern des Dialog-Bildschirmbereichs */
static unsigned char g_dlg_savebuf[2600];
static int g_dlg_save_x, g_dlg_save_y, g_dlg_save_w, g_dlg_save_h;

static void dlg_save_region(int x, int y, int w, int h)
{
    unsigned char far *vram = MK_FP(ui_video_seg, 0);
    int i, j;
    unsigned char *p = g_dlg_savebuf;

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x + w > SCREEN_COLS) w = SCREEN_COLS - x;
    if (y + h > SCREEN_ROWS) h = SCREEN_ROWS - y;
    if ((long)w * (long)h * 2L > (long)sizeof(g_dlg_savebuf)) {
        g_dlg_save_w = 0;
        g_dlg_save_h = 0;
        return;
    }

    g_dlg_save_x = x;
    g_dlg_save_y = y;
    g_dlg_save_w = w;
    g_dlg_save_h = h;

    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            unsigned int off = ((unsigned int)(y + j) * 80u + (unsigned int)(x + i)) * 2u;
            *p++ = vram[off];
            *p++ = vram[off + 1];
        }
    }
}

static void dlg_restore_region(void)
{
    unsigned char far *vram = MK_FP(ui_video_seg, 0);
    int i, j;
    unsigned char *p = g_dlg_savebuf;

    if (g_dlg_save_w <= 0 || g_dlg_save_h <= 0) {
        return;
    }

    for (j = 0; j < g_dlg_save_h; j++) {
        for (i = 0; i < g_dlg_save_w; i++) {
            unsigned int off = ((unsigned int)(g_dlg_save_y + j) * 80u + (unsigned int)(g_dlg_save_x + i)) * 2u;
            vram[off]     = *p++;
            vram[off + 1] = *p++;
        }
    }
}

/* CUA-Menueleiste: Datei, Bearbeiten, Suchen, Optionen */
static const MenuDef g_menus[MENU_COUNT] = {
    /* MENU_DATEI */
    {
        1, 24, 6,
        {
            { "Neu",               "",      'N', CMD_FILE_NEW    },
            { "Oeffnen...",        "",      'O', CMD_FILE_OPEN   },
            { "Speichern",         "F2",    'S', CMD_FILE_SAVE   },
            { "Speichern unter..", "",      'U', CMD_FILE_SAVEAS },
            { "---",               "",       0,  CMD_NONE        },
            { "Beenden",           "ESC",   'B', CMD_FILE_EXIT   }
        }
    },
    /* MENU_BEARBEITEN */
    {
        9, 25, 4,
        {
            { "Ausschneiden",      "Zeile", 'A', CMD_EDIT_CUT    },
            { "Kopieren",          "Zeile", 'K', CMD_EDIT_COPY   },
            { "Einfuegen",         "Zeile", 'E', CMD_EDIT_PASTE  },
            { "Loeschen",          "Entf",  'L', CMD_EDIT_CLEAR  }
        }
    },
    /* MENU_SUCHEN */
    {
        22, 23, 2,
        {
            { "Suchen...",         "",      'S', CMD_SEARCH_FIND },
            { "Weitersuchen",      "F3",    'W', CMD_SEARCH_NEXT }
        }
    },
    /* MENU_OPTIONEN */
    {
        31, 24, 1,
        {
            { "Info / Hilfe",      "F1",    'I', CMD_HELP_INFO   }
        }
    }
};

static unsigned char attr_for(unsigned char color_attr, unsigned char mono_attr)
{
    return ui_is_mono ? mono_attr : color_attr;
}

static void init_buffer_welcome(void)
{
    int i;
    for (i = 0; i < MAX_LINES; i++) {
        g_ed.lines[i][0] = '\0';
    }

    strcpy(g_ed.lines[0], "KLUTECH EDITOR v0.2701 (KHEDIT.EXE)");
    strcpy(g_ed.lines[1], "Autor: Otacon86 | Open Source / Freeware (MIT-Lizenz)");
    strcpy(g_ed.lines[2], "");
    strcpy(g_ed.lines[3], "Bereit fuer Eingabe. Tipps:");
    strcpy(g_ed.lines[4], " - Tippen Sie direkt Text ein oder nutzen Sie F10 / ALT+D fuer Menues.");
    strcpy(g_ed.lines[5], " - Datei -> Neu leert diesen Puffer fuer ein neues Dokument.");
    strcpy(g_ed.lines[6], " - Druecken Sie F1 fuer Info & Lizenz oder ESC zum Beenden.");

    g_ed.line_count = 7;
    g_ed.cur_line   = 2;
    g_ed.cur_col    = 0;
    g_ed.scroll_y   = 0;
    g_ed.scroll_x   = 0;
    g_ed.dirty      = 0;
}

static void clear_buffer(void)
{
    int i;
    for (i = 0; i < MAX_LINES; i++) {
        g_ed.lines[i][0] = '\0';
    }
    g_ed.line_count = 1;
    g_ed.cur_line   = 0;
    g_ed.cur_col    = 0;
    g_ed.scroll_y   = 0;
    g_ed.scroll_x   = 0;
    g_ed.dirty      = 0;
}

static void ensure_cursor_visible(void)
{
    if (g_ed.cur_line < 0) {
        g_ed.cur_line = 0;
    }
    if (g_ed.cur_col < 0) {
        g_ed.cur_col = 0;
    }
    if (g_ed.cur_line < g_ed.scroll_y) {
        g_ed.scroll_y = g_ed.cur_line;
    }
    if (g_ed.cur_line >= g_ed.scroll_y + EDITOR_HEIGHT) {
        g_ed.scroll_y = g_ed.cur_line - EDITOR_HEIGHT + 1;
    }
    if (g_ed.cur_col < g_ed.scroll_x) {
        g_ed.scroll_x = g_ed.cur_col;
    }
    if (g_ed.cur_col >= g_ed.scroll_x + EDITOR_WIDTH) {
        g_ed.scroll_x = g_ed.cur_col - EDITOR_WIDTH + 1;
    }
}

static void draw_text_area(void)
{
    int row;
    unsigned char text_attr = attr_for(ATTR_EDITOR_TEXT, MONO_NORMAL);

    for (row = 0; row < EDITOR_HEIGHT; row++) {
        int line_idx = g_ed.scroll_y + row;
        int screen_row = EDITOR_TOP + row;

        if (line_idx < g_ed.line_count) {
            const char *line = g_ed.lines[line_idx];
            int len = (int)strlen(line);
            if (len > g_ed.scroll_x) {
                char vis[EDITOR_WIDTH + 1];
                int copy_len = len - g_ed.scroll_x;
                if (copy_len > EDITOR_WIDTH) {
                    copy_len = EDITOR_WIDTH;
                }
                memcpy(vis, line + g_ed.scroll_x, (size_t)copy_len);
                vis[copy_len] = '\0';
                ui_put_str(EDITOR_LEFT, screen_row, vis, text_attr);
            }
        }
    }
}

static void draw_dropdown(int menu_idx)
{
    const MenuDef *m;
    int i;
    unsigned char attr_bg;
    unsigned char attr_sel;
    unsigned char attr_hk;
    unsigned char attr_sel_hk;

    if (menu_idx < 0 || menu_idx >= MENU_COUNT) {
        return;
    }

    m = &g_menus[menu_idx];
    attr_bg     = attr_for(ATTR_DIALOG_BG, MONO_REVERSE);
    attr_sel    = attr_for(ATTR_MENU_ACTIVE, MONO_NORMAL);
    attr_hk     = attr_for(ATTR_MENU_HOTKEY, MONO_REVERSE);
    attr_sel_hk = attr_for(ATTR_MENU_ACT_HK, MONO_BRIGHT);

    ui_mouse_hide();
    ui_draw_box(m->x, 1, m->width, m->count + 2, attr_bg, 0, 1);

    for (i = 0; i < m->count; i++) {
        int row = 2 + i;
        const MenuItem *item = &m->items[i];

        if (strcmp(item->label, "---") == 0) {
            int c;
            ui_put_char(m->x, row, 0xC3, attr_bg);
            for (c = 1; c < m->width - 1; c++) {
                ui_put_char(m->x + c, row, 0xC4, attr_bg);
            }
            ui_put_char(m->x + m->width - 1, row, 0xB4, attr_bg);
        } else {
            int is_sel = (i == g_ed.selected_item);
            unsigned char row_attr = is_sel ? attr_sel : attr_bg;
            unsigned char hk_attr  = is_sel ? attr_sel_hk : attr_hk;
            int sc_len = (int)strlen(item->shortcut);

            ui_fill_rect(m->x + 1, row, m->width - 2, 1, ' ', row_attr);
            ui_put_str(m->x + 2, row, item->label, row_attr);
            if (item->label[0] != '\0') {
                ui_put_char(m->x + 2, row, (unsigned char)item->label[0], hk_attr);
            }
            if (sc_len > 0) {
                ui_put_str(m->x + m->width - 2 - sc_len, row, item->shortcut, row_attr);
            }
        }
    }

    ui_mouse_show();
}

static const char *base_filename(const char *path)
{
    const char *p = path;
    const char *last = path;
    while (*p != '\0') {
        if (*p == '\\' || *p == '/' || *p == ':') {
            last = p + 1;
        }
        p++;
    }
    return (*last != '\0') ? last : path;
}

static void render_screen(void)
{
    char title_bar[80];
    char status_right[40];
    int  cur_screen_col;
    int  cur_screen_row;
    const char *status_left;

    ensure_cursor_visible();

    sprintf(title_bar, "%s - %s%s",
            APP_TITLE, base_filename(g_ed.filename), g_ed.dirty ? "*" : "");
    sprintf(status_right, "%05d:%03d",
            g_ed.cur_line + 1, g_ed.cur_col + 1);

    status_left = (g_ed.status_msg[0] != '\0')
        ? g_ed.status_msg
        : "F1=Hilfe  ALT=Menue aktivieren";

    ui_draw_frame(title_bar, status_left, status_right, g_ed.active_menu);
    draw_text_area();

    if (g_ed.menu_open && g_ed.active_menu != MENU_NONE) {
        ui_cursor_visible(CURSOR_HIDE);
        draw_dropdown(g_ed.active_menu);
    } else {
        cur_screen_col = EDITOR_LEFT + (g_ed.cur_col - g_ed.scroll_x);
        cur_screen_row = EDITOR_TOP  + (g_ed.cur_line - g_ed.scroll_y);
        ui_set_cursor(cur_screen_col, cur_screen_row);
        ui_cursor_visible(g_ed.insert_mode ? CURSOR_INSERT : CURSOR_OVERWRITE);
    }
}

/* ----------------------------------------------------------------------------
 * Hilfe-Dialog (liest KHEDIT.HLP als Zusatzdatei, mit Fallback auf Intern-Hilfe)
 * ---------------------------------------------------------------------------- */
static void show_info_dialog(void)
{
    UIEvent ev;
    FILE *fp;
    char help_lines[12][72];
    int help_count = 0;
    int from_file = 0;
    int i;
    int dx = 4;
    int dy = 4;
    int dw = 72;
    int dh = 16;
    unsigned char bg  = attr_for(ATTR_DIALOG_BG, MONO_REVERSE);
    unsigned char btn = attr_for(ATTR_DIALOG_BTN, MONO_NORMAL);

    g_crit_error_flag = 0;
    fp = fopen(HELP_FILENAME, "rt");
    if (fp != NULL && !g_crit_error_flag) {
        char buf[128];
        while (help_count < 11 && fgets(buf, sizeof(buf), fp) != NULL) {
            int l = (int)strlen(buf);
            while (l > 0 && (buf[l - 1] == '\n' || buf[l - 1] == '\r')) {
                buf[--l] = '\0';
            }
            if (l > 66) {
                buf[66] = '\0';
            }
            strcpy(help_lines[help_count], buf);
            help_count++;
        }
        fclose(fp);
        if (help_count > 0) {
            from_file = 1;
        }
    } else if (fp != NULL) {
        fclose(fp);
    }

    if (!from_file) {
        strcpy(help_lines[0],  "Autor: Otacon86 | Lizenz: Open Source / Freeware (MIT)");
        strcpy(help_lines[1],  "System: 16-Bit MS-DOS Real Mode (.EXE)");
        strcpy(help_lines[2],  "");
        strcpy(help_lines[3],  "Steuerung im Editor:");
        strcpy(help_lines[4],  "  Pfeile / POS1 / ENDE / BILD : Cursor und Seite bewegen");
        strcpy(help_lines[5],  "  EINFG / ENTF / RUECKTASTE   : Einfuegen/Ueberschreiben & Loeschen");
        strcpy(help_lines[6],  "  F1 / F2 / F3 / F10 / ALT+D  : Hilfe / Speichern / Suchen / Menue");
        strcpy(help_lines[7],  "  ESC                         : Programm beenden");
        strcpy(help_lines[8],  "");
        strcpy(help_lines[9],  "Dialoge: TAB=Feld  Pfeile+EINGABE=Auswahl  ALT+O/A/H=OK/Abbr/Hilfe");
        strcpy(help_lines[10], "Hinweis: Zusatzdatei KHEDIT.HLP neben KHEDIT.EXE fuer eigene Hilfe.");
        help_count = 11;
    }

    ui_cursor_visible(CURSOR_HIDE);
    dlg_save_region(dx, dy, dw + 2, dh + 2);
    ui_draw_box(dx, dy, dw, dh, bg, 1, 1);

    ui_put_str(dx + 2, dy, from_file ? " Hilfe (KHEDIT.HLP) " : " Info & Steuerung ", bg);

    for (i = 0; i < help_count; i++) {
        ui_put_str(dx + 3, dy + 2 + i, help_lines[i], bg);
    }

    ui_put_str(dx + (dw - 10) / 2, dy + dh - 2, "   OK   ", btn);

    for (;;) {
        if (ui_poll_event(&ev) != EVT_NONE) {
            if (ev.type == EVT_KEY) {
                if (ev.ascii == KEY_ENTER || ev.ascii == KEY_ESC || ev.ascii == ' ') {
                    break;
                }
            } else if (ev.type == EVT_MOUSE_DOWN) {
                break;
            }
        }
    }

    dlg_restore_region();
}

static int prompt_input_dialog(const char *caption, const char *label,
                               char *buf, int max_len)
{
    UIEvent ev;
    int dx = 15;
    int dy = 8;
    int dw = 50;
    int dh = 7;
    int len = (int)strlen(buf);
    unsigned char bg  = attr_for(ATTR_DIALOG_BG, MONO_REVERSE);
    unsigned char inp = attr_for(ATTR_MENU_ACTIVE, MONO_NORMAL);

    for (;;) {
        ui_cursor_visible(CURSOR_HIDE);
        ui_draw_box(dx, dy, dw, dh, bg, 1, 1);
        ui_put_str(dx + 2, dy + 1, caption, bg);
        ui_put_str(dx + 2, dy + 3, label, bg);
        ui_fill_rect(dx + 2, dy + 4, dw - 4, 1, ' ', inp);
        ui_put_str(dx + 2, dy + 4, buf, inp);
        ui_set_cursor(dx + 2 + (len < dw - 5 ? len : dw - 5), dy + 4);
        ui_cursor_visible(CURSOR_INSERT);

        for (;;) {
            if (ui_poll_event(&ev) == EVT_KEY) {
                if (ev.ascii == KEY_ESC) {
                    return 0;
                }
                if (ev.ascii == KEY_ENTER) {
                    return 1;
                }
                if (ev.ascii == KEY_BACKSPACE) {
                    if (len > 0) {
                        len--;
                        buf[len] = '\0';
                    }
                    break;
                }
                if (ev.ascii >= 0x20 && ev.ascii <= 0x7E && len < max_len - 1) {
                    buf[len++] = (char)ev.ascii;
                    buf[len]   = '\0';
                    break;
                }
            }
        }
    }
}

/* ----------------------------------------------------------------------------
 * Datei laden und speichern (DOS-Dateisystem via stdio)
 * ---------------------------------------------------------------------------- */
static int load_file(const char *path)
{
    FILE *fp;
    char line_buf[MAX_LINE_LEN + 4];
    int count = 0;

    g_crit_error_flag = 0;
    fp = fopen(path, "rt");
    if (fp == NULL || g_crit_error_flag) {
        if (fp != NULL) fclose(fp);
        return 0;
    }

    clear_buffer();
    while (count < MAX_LINES && fgets(line_buf, sizeof(line_buf), fp) != NULL) {
        int l = (int)strlen(line_buf);
        while (l > 0 && (line_buf[l - 1] == '\n' || line_buf[l - 1] == '\r')) {
            line_buf[--l] = '\0';
        }
        if (l >= MAX_LINE_LEN) {
            line_buf[MAX_LINE_LEN - 1] = '\0';
        }
        strcpy(g_ed.lines[count], line_buf);
        count++;
    }
    fclose(fp);

    g_ed.line_count = (count > 0) ? count : 1;
    g_ed.cur_line   = 0;
    g_ed.cur_col    = 0;
    g_ed.scroll_y   = 0;
    g_ed.scroll_x   = 0;
    g_ed.dirty      = 0;
    return 1;
}

static int save_file(const char *path)
{
    FILE *fp;
    int i;

    if (path == NULL || path[0] == '\0') {
        strcpy(g_ed.status_msg, "Fehler: Kein Dateiname angegeben.");
        return 0;
    }

    g_crit_error_flag = 0;
    fp = fopen(path, "wt");
    if (fp == NULL || g_crit_error_flag) {
        if (fp != NULL) fclose(fp);
        sprintf(g_ed.status_msg, "Fehler: Kann %s nicht oeffnen.", base_filename(path));
        return 0;
    }

    for (i = 0; i < g_ed.line_count; i++) {
        if (fputs(g_ed.lines[i], fp) == EOF || g_crit_error_flag) {
            fclose(fp);
            sprintf(g_ed.status_msg, "Fehler beim Schreiben (Zeile %d).", i + 1);
            return 0;
        }
        if (fputc('\n', fp) == EOF || g_crit_error_flag) {
            fclose(fp);
            sprintf(g_ed.status_msg, "Fehler beim Zeilenende (Zeile %d).", i + 1);
            return 0;
        }
    }

    if (fclose(fp) != 0 || g_crit_error_flag) {
        strcpy(g_ed.status_msg, "Fehler beim Schliessen der Datei.");
        return 0;
    }

    g_ed.dirty = 0;
    sprintf(g_ed.status_msg, "Gespeichert: %s", base_filename(path));
    return 1;
}

static void find_next_occurrence(void)
{
    int start_line;
    int i;

    if (g_ed.search_term[0] == '\0' || g_ed.line_count <= 0) {
        strcpy(g_ed.status_msg, "Kein Suchbegriff eingegeben.");
        return;
    }

    start_line = g_ed.cur_line;
    for (i = 0; i < g_ed.line_count; i++) {
        int idx = (start_line + i) % g_ed.line_count;
        const char *hay = g_ed.lines[idx];
        int offset = 0;
        const char *hit;

        if (i == 0) {
            int len = (int)strlen(hay);
            offset = (g_ed.cur_col + 1 <= len) ? (g_ed.cur_col + 1) : len;
        }
        hit = strstr(hay + offset, g_ed.search_term);
        if (hit != NULL) {
            g_ed.cur_line = idx;
            g_ed.cur_col  = (int)(hit - hay);
            sprintf(g_ed.status_msg, "Treffer in Zeile %d.", idx + 1);
            return;
        }
    }

    strcpy(g_ed.status_msg, "Suchbegriff nicht gefunden.");
}

static void editor_insert_char(unsigned char ch)
{
    char *line = g_ed.lines[g_ed.cur_line];
    int len = (int)strlen(line);

    if (g_ed.insert_mode) {
        if (len >= MAX_LINE_LEN - 1) {
            return;
        }
        memmove(&line[g_ed.cur_col + 1], &line[g_ed.cur_col],
                (size_t)(len - g_ed.cur_col + 1));
        line[g_ed.cur_col] = (char)ch;
        g_ed.cur_col++;
    } else {
        if (g_ed.cur_col >= MAX_LINE_LEN - 1) {
            return;
        }
        if (g_ed.cur_col >= len) {
            line[g_ed.cur_col] = (char)ch;
            line[g_ed.cur_col + 1] = '\0';
        } else {
            line[g_ed.cur_col] = (char)ch;
        }
        g_ed.cur_col++;
    }
    g_ed.dirty = 1;
}

static void editor_newline(void)
{
    int i;
    char *cur;

    if (g_ed.line_count >= MAX_LINES) {
        strcpy(g_ed.status_msg, "Maximale Zeilenanzahl erreicht.");
        return;
    }

    for (i = g_ed.line_count; i > g_ed.cur_line + 1; i--) {
        strcpy(g_ed.lines[i], g_ed.lines[i - 1]);
    }
    g_ed.line_count++;

    cur = g_ed.lines[g_ed.cur_line];
    strcpy(g_ed.lines[g_ed.cur_line + 1], &cur[g_ed.cur_col]);
    cur[g_ed.cur_col] = '\0';

    g_ed.cur_line++;
    g_ed.cur_col = 0;
    g_ed.dirty   = 1;
}

static void editor_backspace(void)
{
    if (g_ed.cur_col > 0) {
        char *line = g_ed.lines[g_ed.cur_line];
        int len = (int)strlen(line);
        memmove(&line[g_ed.cur_col - 1], &line[g_ed.cur_col],
                (size_t)(len - g_ed.cur_col + 1));
        g_ed.cur_col--;
        g_ed.dirty = 1;
    } else if (g_ed.cur_line > 0) {
        char *prev = g_ed.lines[g_ed.cur_line - 1];
        char *cur  = g_ed.lines[g_ed.cur_line];
        int prev_len = (int)strlen(prev);
        int cur_len  = (int)strlen(cur);
        int i;

        if (prev_len + cur_len < MAX_LINE_LEN) {
            strcat(prev, cur);
            for (i = g_ed.cur_line; i < g_ed.line_count - 1; i++) {
                strcpy(g_ed.lines[i], g_ed.lines[i + 1]);
            }
            g_ed.lines[g_ed.line_count - 1][0] = '\0';
            g_ed.line_count--;
            g_ed.cur_line--;
            g_ed.cur_col = prev_len;
            g_ed.dirty   = 1;
        }
    }
}

static void editor_delete_char(void)
{
    char *line = g_ed.lines[g_ed.cur_line];
    int len = (int)strlen(line);

    if (g_ed.cur_col < len) {
        memmove(&line[g_ed.cur_col], &line[g_ed.cur_col + 1],
                (size_t)(len - g_ed.cur_col));
        g_ed.dirty = 1;
    } else if (g_ed.cur_line + 1 < g_ed.line_count) {
        char *next = g_ed.lines[g_ed.cur_line + 1];
        if (len + (int)strlen(next) < MAX_LINE_LEN) {
            int i;
            strcat(line, next);
            for (i = g_ed.cur_line + 1; i < g_ed.line_count - 1; i++) {
                strcpy(g_ed.lines[i], g_ed.lines[i + 1]);
            }
            g_ed.lines[g_ed.line_count - 1][0] = '\0';
            g_ed.line_count--;
            g_ed.dirty = 1;
        }
    }
}

static void editor_delete_line(int line_idx)
{
    int i;
    if (g_ed.line_count <= 1) {
        g_ed.lines[0][0] = '\0';
        g_ed.cur_col = 0;
        g_ed.dirty = 1;
        return;
    }
    for (i = line_idx; i < g_ed.line_count - 1; i++) {
        strcpy(g_ed.lines[i], g_ed.lines[i + 1]);
    }
    g_ed.lines[g_ed.line_count - 1][0] = '\0';
    g_ed.line_count--;
    if (g_ed.cur_line >= g_ed.line_count) {
        g_ed.cur_line = g_ed.line_count - 1;
    }
    if (g_ed.cur_col > (int)strlen(g_ed.lines[g_ed.cur_line])) {
        g_ed.cur_col = (int)strlen(g_ed.lines[g_ed.cur_line]);
    }
    g_ed.dirty = 1;
}

/* ----------------------------------------------------------------------------
 * DOS-Dateisystem-Hilfsfunktionen (16-Bit Real Mode ueber Open Watcom C)
 * ---------------------------------------------------------------------------- */
static int has_wildcard(const char *s)
{
    while (*s != '\0') {
        if (*s == '*' || *s == '?') {
            return 1;
        }
        s++;
    }
    return 0;
}

static void build_full_path(const char *dir, const char *name, char *out, int out_size)
{
    int dlen;
    char tmp[128];

    if (name == NULL || name[0] == '\0') {
        out[0] = '\0';
        return;
    }

    if (name[1] == ':' || name[0] == '\\' || name[0] == '/') {
        strncpy(tmp, name, sizeof(tmp) - 1);
        tmp[sizeof(tmp) - 1] = '\0';
    } else {
        strncpy(tmp, dir, sizeof(tmp) - 1);
        tmp[sizeof(tmp) - 1] = '\0';
        dlen = (int)strlen(tmp);
        if (dlen > 0 && tmp[dlen - 1] != '\\' && tmp[dlen - 1] != '/' &&
            dlen < (int)sizeof(tmp) - 2) {
            tmp[dlen++] = '\\';
            tmp[dlen] = '\0';
        }
        strncat(tmp, name, sizeof(tmp) - 1 - strlen(tmp));
    }

    strncpy(out, tmp, (size_t)(out_size - 1));
    out[out_size - 1] = '\0';
}

int fd_scan_files(const char *wildcard, char file_list[][13], int max_files)
{
    struct find_t ffblk;
    int result;
    int count = 0;
    const char *pattern = (wildcard != NULL && wildcard[0] != '\0') ? wildcard : "*.*";

    g_crit_error_flag = 0;
    result = _dos_findfirst((char *)pattern, _A_NORMAL | _A_RDONLY | _A_ARCH, &ffblk);
    while (result == 0 && !g_crit_error_flag && count < max_files) {
        if (!(ffblk.attrib & _A_SUBDIR)) {
            strncpy(file_list[count], ffblk.name, 12);
            file_list[count][12] = '\0';
            count++;
        }
        result = _dos_findnext(&ffblk);
    }
    return count;
}

static int fd_dos_drive_exists(unsigned char drive)
{
    union REGS r;
    memset(&r, 0, sizeof(r));
    r.x.ax = 0x4409;
    r.h.bl = drive;
    intdos(&r, &r);
    return (r.x.cflag & 1) ? 0 : 1;
}

int fd_scan_dirs_drives(char list[][16], int max_entries)
{
    struct find_t ffblk;
    int result;
    int count = 0;
    unsigned int cur_drive, total;
    int i;

    g_crit_error_flag = 0;
    result = _dos_findfirst("*.*", _A_SUBDIR, &ffblk);
    while (result == 0 && !g_crit_error_flag && count < max_entries) {
        if ((ffblk.attrib & _A_SUBDIR) && strcmp(ffblk.name, ".") != 0) {
            strncpy(list[count], ffblk.name, 14);
            list[count][14] = '\0';
            count++;
        }
        result = _dos_findnext(&ffblk);
    }

    _dos_getdrive(&cur_drive);
    _dos_setdrive(cur_drive, &total);
    if (total > 26u) {
        total = 26u;
    }

    for (i = 1; i <= (int)total && count < max_entries; i++) {
        if (fd_dos_drive_exists((unsigned char)i)) {
            sprintf(list[count], "[-%c-]", 'A' + i - 1);
            count++;
        }
    }

    return count;
}

void fd_get_curdir(char *buf, int size)
{
    if (getcwd(buf, size - 1) == NULL) {
        unsigned int d = 1;
        _dos_getdrive(&d);
        sprintf(buf, "%c:\\", 'A' + (int)((d > 0u) ? (d - 1u) : 0u));
    }
    buf[size - 1] = '\0';
}

void fd_chdir(const char *path)
{
    g_crit_error_flag = 0;
    chdir(path);
}

unsigned char fd_getdrive(void)
{
    unsigned int d;
    _dos_getdrive(&d);
    return (unsigned char)d;
}

static int fd_bios_floppy_present(unsigned char drive)
{
    union REGS r;
    unsigned char num_floppies;

    if (drive < 1u || drive > 2u) {
        return 1;
    }

    /* 1. BIOS Equipment Word (INT 11h): Bit 0 = Floppy da, Bits 7..6 = Anzahl - 1 */
    memset(&r, 0, sizeof(r));
    int86(0x11, &r, &r);
    if ((r.x.ax & 0x0001u) == 0u) {
        return 0;
    }
    num_floppies = (unsigned char)(((r.x.ax >> 6) & 0x03u) + 1u);
    if (drive > num_floppies) {
        return 0;
    }

    /* 2. BIOS INT 13h AH=08h (Laufwerksparameter abfragen) */
    memset(&r, 0, sizeof(r));
    r.h.ah = 0x08;
    r.h.dl = (unsigned char)(drive - 1u);
    int86(0x13, &r, &r);
    if (r.x.cflag & 1) {
        return 0;
    }
    if (r.h.dl < drive) {
        return 0;
    }
    return 1;
}

static int fd_try_setdrive(unsigned char drive)
{
    union REGS r;
    unsigned int old_drive, check_drive, total;
    int is_remote = 0;
    int is_removable = 1;

    if (drive < 1u || drive > 26u) {
        return 0;
    }

    /* Existiert das Laufwerk in DOS (kein Hardware-Zugriff)? */
    memset(&r, 0, sizeof(r));
    r.x.ax = 0x4409;
    r.h.bl = drive;
    intdos(&r, &r);
    if (r.x.cflag & 1) {
        return 0;
    }
    is_remote = (r.x.dx & 0x1000u) ? 1 : 0;

    if (!is_remote && drive <= 2u) {
        memset(&r, 0, sizeof(r));
        r.x.ax = 0x4408;
        r.h.bl = drive;
        intdos(&r, &r);
        if ((r.x.cflag & 1) && r.x.ax == 0x000Fu) {
            return 0;
        }
        if ((r.x.cflag & 1) == 0 && r.x.ax == 1u) {
            is_removable = 0;
        }

        if (is_removable) {
            /* Single-Floppy-Alias (z.B. B: -> A:) abfangen, verhindert DOS-Prompt */
            memset(&r, 0, sizeof(r));
            r.x.ax = 0x440Eu;
            r.h.bl = drive;
            intdos(&r, &r);
            if ((r.x.cflag & 1) == 0 && r.h.al != 0 && r.h.al != drive) {
                return 0;
            }
            if (!fd_bios_floppy_present(drive)) {
                return 0;
            }
        }
    }

    _dos_getdrive(&old_drive);
    g_crit_error_flag = 0;
    _dos_setdrive(drive, &total);
    _dos_getdrive(&check_drive);

    if (g_crit_error_flag || check_drive != drive) {
        g_crit_error_flag = 0;
        _dos_setdrive(old_drive, &total);
        return 0;
    }

    /* Medienbereitschaft ueber INT 21h AH=36h fuer alle Laufwerke pruefen */
    memset(&r, 0, sizeof(r));
    r.h.ah = 0x36;
    r.h.dl = drive;
    g_crit_error_flag = 0;
    intdos(&r, &r);
    if (g_crit_error_flag || r.x.ax == 0xFFFFu) {
        g_crit_error_flag = 0;
        _dos_setdrive(old_drive, &total);
        return 0;
    }

    return 1;
}

void fd_setdrive(unsigned char drive)
{
    unsigned int dummy;
    if (!fd_try_setdrive(drive)) {
        _dos_getdrive(&dummy);
        _dos_setdrive(dummy, &dummy);
    }
}

static void fd_refresh_lists(void)
{
    fd_get_curdir(g_filedlg.path, sizeof(g_filedlg.path));
    if (g_filedlg.mode == DLG_MODE_OPEN) {
        const char *pat = has_wildcard(g_filedlg.filename) ? g_filedlg.filename : "*.TXT";
        g_filedlg.file_count = fd_scan_files(pat, g_filedlg.file_list, DLG_MAX_FILES);
        g_filedlg.file_sel = (g_filedlg.file_count > 0) ? 0 : -1;
    } else {
        g_filedlg.file_count = 0;
        g_filedlg.file_sel = -1;
    }
    g_filedlg.dir_count = fd_scan_dirs_drives(g_filedlg.dir_list, DLG_MAX_DIRS);
    g_filedlg.dir_sel = (g_filedlg.dir_count > 0) ? 0 : -1;
}

static void fd_draw_list(int x, int y, int w, int h,
                         const char *list, int stride, int count, int sel,
                         int focus, const char *title, char hotkey_ch)
{
    int i, row;
    unsigned char bg = attr_for(ATTR_DIALOG_BG, MONO_REVERSE);
    unsigned char sel_attr = attr_for(ATTR_MENU_ACTIVE, MONO_NORMAL);
    unsigned char title_attr = attr_for(ATTR_DIALOG_TITLE, MONO_BRIGHT);
    unsigned char hk_attr = attr_for(ATTR_MENU_HOTKEY, MONO_BRIGHT);
    int visible = h - 2;
    int start = 0;

    if (visible < 1) {
        return;
    }
    if (sel >= visible) {
        start = sel - visible + 1;
    }

    ui_draw_box(x, y, w, h, bg, 0, 0);
    if (title != NULL) {
        int tlen = (int)strlen(title);
        int tx = x + (w - tlen) / 2;
        if (tx < x + 1) tx = x + 1;
        ui_put_str(tx, y - 1, title, title_attr);
        if (hotkey_ch != '\0') {
            int k;
            for (k = 0; k < tlen; k++) {
                if (title[k] == hotkey_ch ||
                    (title[k] >= 'a' && title[k] <= 'z' && (char)(title[k] - 32) == hotkey_ch)) {
                    ui_put_char(tx + k, y - 1, (unsigned char)title[k], hk_attr);
                    break;
                }
            }
        }
    }

    for (i = 0; i < visible; i++) {
        int idx = start + i;
        row = y + 1 + i;
        if (idx < count) {
            int is_sel = (idx == sel && focus);
            unsigned char rattr = is_sel ? sel_attr : bg;
            char item_buf[32];
            int maxc = w - 4;
            if (maxc > (int)sizeof(item_buf) - 1) {
                maxc = (int)sizeof(item_buf) - 1;
            }
            strncpy(item_buf, list + idx * stride, (size_t)maxc);
            item_buf[maxc] = '\0';
            ui_fill_rect(x + 1, row, w - 2, 1, ' ', rattr);
            ui_put_str(x + 2, row, item_buf, rattr);
        } else {
            ui_fill_rect(x + 1, row, w - 2, 1, ' ', bg);
        }
    }
}

static void fd_draw_button(int x, int y, const char *label, char hotkey_ch, int focus)
{
    unsigned char attr = focus
        ? attr_for(ATTR_MENU_ACTIVE, MONO_BRIGHT)
        : attr_for(ATTR_DIALOG_BTN, MONO_NORMAL);
    unsigned char hk_attr = focus
        ? attr_for(ATTR_MENU_ACT_HK, MONO_BRIGHT)
        : attr_for(ATTR_MENU_HOTKEY, MONO_BRIGHT);
    int total = (int)strlen(label) + 6;
    int i, len = (int)strlen(label);

    ui_fill_rect(x, y, total, 1, ' ', attr);
    ui_put_char(x + 1, y, '<', attr);
    ui_put_str(x + 3, y, label, attr);
    ui_put_char(x + total - 2, y, '>', attr);

    if (hotkey_ch != '\0') {
        for (i = 0; i < len; i++) {
            if (label[i] == hotkey_ch ||
                (label[i] >= 'a' && label[i] <= 'z' && (char)(label[i] - 32) == hotkey_ch)) {
                ui_put_char(x + 3 + i, y, (unsigned char)label[i], hk_attr);
                break;
            }
        }
    }
}

static void fd_draw_dialog(int dx, int dy, int dw, int dh, int selected_all)
{
    unsigned char bg = attr_for(ATTR_DIALOG_BG, MONO_REVERSE);
    unsigned char title_attr = attr_for(ATTR_DIALOG_TITLE, MONO_BRIGHT);
    unsigned char inp_sel = attr_for(ATTR_MENU_ACTIVE, MONO_NORMAL);
    const char *caption = (g_filedlg.mode == DLG_MODE_OPEN) ? " Oeffnen " : " Speichern unter ";
    int cap_x = dx + (dw - (int)strlen(caption)) / 2;
    int inp_x = dx + 14;
    int inp_w = dw - 17;
    int y_btn = dy + dh - 2;
    char disp[64];
    int dlen;

    if (inp_w < 12) inp_w = 12;
    if (inp_w > (int)sizeof(disp) - 1) inp_w = (int)sizeof(disp) - 1;

    ui_draw_box(dx, dy, dw, dh, bg, 0, 1);
    ui_put_str(cap_x, dy, caption, title_attr);

    /* Eingabefeld Dateiname: */
    ui_put_str(dx + 2, dy + 2, "Dateiname:", bg);
    ui_draw_box(inp_x, dy + 1, inp_w + 2, 3, bg, 0, 0);

    dlen = (int)strlen(g_filedlg.filename);
    if (dlen > inp_w) {
        strncpy(disp, g_filedlg.filename + (dlen - inp_w), (size_t)inp_w);
        disp[inp_w] = '\0';
    } else {
        strcpy(disp, g_filedlg.filename);
    }

    ui_fill_rect(inp_x + 1, dy + 2, inp_w, 1, ' ', bg);
    if (disp[0] != '\0') {
        unsigned char text_attr = (g_filedlg.focus == DLG_FOCUS_FILENAME && selected_all)
            ? inp_sel : bg;
        ui_put_str(inp_x + 1, dy + 2, disp, text_attr);
    }

    /* Aktuelles Verzeichnis */
    {
        char pbuf[60];
        int maxp = dw - 4;
        if (maxp > (int)sizeof(pbuf) - 1) maxp = (int)sizeof(pbuf) - 1;
        strncpy(pbuf, g_filedlg.path, (size_t)maxp);
        pbuf[maxp] = '\0';
        ui_put_str(dx + 2, dy + 4, pbuf, bg);
    }

    if (g_filedlg.mode == DLG_MODE_OPEN) {
        fd_draw_list(dx + 2, dy + 6, 36, 9,
                     (const char *)g_filedlg.file_list, 13, g_filedlg.file_count,
                     g_filedlg.file_sel,
                     g_filedlg.focus == DLG_FOCUS_FILELIST, "Dateien", 'D');

        fd_draw_list(dx + 41, dy + 6, 18, 9,
                     (const char *)g_filedlg.dir_list, 16, g_filedlg.dir_count,
                     g_filedlg.dir_sel,
                     g_filedlg.focus == DLG_FOCUS_DIRLIST, "Verz./Laufw.", 'V');
    } else {
        int lw = 20;
        int lx = dx + (dw - lw) / 2;
        fd_draw_list(lx, dy + 6, lw, 9,
                     (const char *)g_filedlg.dir_list, 16, g_filedlg.dir_count,
                     g_filedlg.dir_sel,
                     g_filedlg.focus == DLG_FOCUS_DIRLIST, "Verz./Laufw.", 'V');
    }

    /* Trennlinie und Schaltflaechen */
    {
        int c;
        ui_put_char(dx, y_btn - 1, 0xC3, bg);
        for (c = dx + 1; c < dx + dw - 1; c++) {
            ui_put_char(c, y_btn - 1, 0xC4, bg);
        }
        ui_put_char(dx + dw - 1, y_btn - 1, 0xB4, bg);
    }

    fd_draw_button(dx + 6,  y_btn, "OK",        'O', g_filedlg.focus == DLG_FOCUS_OK);
    fd_draw_button(dx + 21, y_btn, "Abbrechen", 'A', g_filedlg.focus == DLG_FOCUS_CANCEL);
    fd_draw_button(dx + 41, y_btn, "Hilfe",     'H', g_filedlg.focus == DLG_FOCUS_HELP);

    if (g_filedlg.focus == DLG_FOCUS_FILENAME) {
        int cur = (int)strlen(disp);
        if (cur >= inp_w) cur = inp_w - 1;
        ui_set_cursor(inp_x + 1 + cur, dy + 2);
        ui_cursor_visible(CURSOR_INSERT);
    } else {
        ui_cursor_visible(CURSOR_HIDE);
    }
}

static void fd_show_status(const char *msg)
{
    unsigned char st = attr_for(ATTR_STATUS_BAR, MONO_NORMAL);
    ui_fill_rect(0, 24, 80, 1, ' ', st);
    ui_put_str(1, 24, (msg != NULL && msg[0] != '\0')
        ? msg
        : "ALT+O/A/H=OK/Abbr/Hilfe ALT+V=Verz. EINGB=OK ESC=Abbr TAB=Feld", st);
}

static int fd_next_focus(int cur, int reverse)
{
    int order_open[6] = {
        DLG_FOCUS_FILENAME, DLG_FOCUS_FILELIST, DLG_FOCUS_DIRLIST,
        DLG_FOCUS_OK, DLG_FOCUS_CANCEL, DLG_FOCUS_HELP
    };
    int order_save[5] = {
        DLG_FOCUS_FILENAME, DLG_FOCUS_DIRLIST,
        DLG_FOCUS_OK, DLG_FOCUS_CANCEL, DLG_FOCUS_HELP
    };
    int *order = (g_filedlg.mode == DLG_MODE_OPEN) ? order_open : order_save;
    int count  = (g_filedlg.mode == DLG_MODE_OPEN) ? 6 : 5;
    int i, pos = 0;

    for (i = 0; i < count; i++) {
        if (order[i] == cur) {
            pos = i;
            break;
        }
    }
    pos = reverse ? ((pos + count - 1) % count) : ((pos + 1) % count);
    return order[pos];
}

static int fd_confirm_filename(void)
{
    if (g_filedlg.filename[0] == '\0') {
        return 0;
    }
    if (g_filedlg.mode == DLG_MODE_OPEN && has_wildcard(g_filedlg.filename)) {
        fd_refresh_lists();
        return 0;
    }
    build_full_path(g_filedlg.path, g_filedlg.filename,
                    g_filedlg.status_msg, sizeof(g_filedlg.status_msg));
    strncpy(g_filedlg.filename, g_filedlg.status_msg, sizeof(g_filedlg.filename) - 1);
    g_filedlg.filename[sizeof(g_filedlg.filename) - 1] = '\0';
    g_filedlg.result = DLG_RESULT_OK;
    return 1;
}

static int fd_run_dialog(int dx, int dy, int dw, int dh)
{
    UIEvent ev;
    int done = 0;
    int redraw = 1;
    int selected_all = 1;
    char dlg_status[78];

    dlg_status[0] = '\0';
    dlg_save_region(dx, dy, dw + 2, dh + 2);
    fd_refresh_lists();
    g_filedlg.focus = DLG_FOCUS_FILENAME;
    g_filedlg.result = DLG_RESULT_CANCEL;
    ui_cursor_visible(CURSOR_HIDE);

    while (!done) {
        if (redraw) {
            fd_draw_dialog(dx, dy, dw, dh, selected_all);
            fd_show_status(dlg_status);
            redraw = 0;
        }

        if (ui_poll_event(&ev) == EVT_KEY) {
            if (ev.ascii == KEY_ESC) {
                g_filedlg.result = DLG_RESULT_CANCEL;
                done = 1;
            } else if (ev.ascii == KEY_TAB) {
                g_filedlg.focus = fd_next_focus(g_filedlg.focus, (ev.shift & 0x03) != 0);
                selected_all = 0;
                dlg_status[0] = '\0';
                redraw = 1;
            } else if (ev.ascii == KEY_ENTER) {
                if (g_filedlg.focus == DLG_FOCUS_CANCEL) {
                    g_filedlg.result = DLG_RESULT_CANCEL;
                    done = 1;
                } else if (g_filedlg.focus == DLG_FOCUS_HELP) {
                    show_info_dialog();
                    redraw = 1;
                } else if (g_filedlg.focus == DLG_FOCUS_OK ||
                           g_filedlg.focus == DLG_FOCUS_FILENAME) {
                    if (fd_confirm_filename()) {
                        done = 1;
                    } else {
                        redraw = 1;
                    }
                } else if (g_filedlg.focus == DLG_FOCUS_FILELIST &&
                           g_filedlg.file_sel >= 0) {
                    strcpy(g_filedlg.filename, g_filedlg.file_list[g_filedlg.file_sel]);
                    if (fd_confirm_filename()) {
                        done = 1;
                    }
                } else if (g_filedlg.focus == DLG_FOCUS_DIRLIST &&
                           g_filedlg.dir_sel >= 0) {
                    const char *sel = g_filedlg.dir_list[g_filedlg.dir_sel];
                    if (sel[0] == '[' && sel[1] == '-' && sel[3] == '-') {
                        unsigned char drv = (unsigned char)(sel[2] - 'A' + 1);
                        if (!fd_try_setdrive(drv)) {
                            sprintf(dlg_status, "Laufwerk %c: nicht vorhanden oder nicht bereit.", sel[2]);
                            fd_show_status(dlg_status);
                        } else {
                            dlg_status[0] = '\0';
                            fd_refresh_lists();
                        }
                    } else {
                        fd_chdir(sel);
                        dlg_status[0] = '\0';
                        fd_refresh_lists();
                    }
                    redraw = 1;
                }
            } else if (ev.ascii == KEY_BACKSPACE) {
                if (g_filedlg.focus == DLG_FOCUS_FILENAME) {
                    int len = (int)strlen(g_filedlg.filename);
                    if (selected_all) {
                        g_filedlg.filename[0] = '\0';
                        selected_all = 0;
                        redraw = 1;
                    } else if (len > 0) {
                        g_filedlg.filename[len - 1] = '\0';
                        redraw = 1;
                    }
                }
            } else if (ev.ascii >= 0x20 && ev.ascii <= 0x7E) {
                if (g_filedlg.focus == DLG_FOCUS_FILENAME) {
                    int len;
                    if (selected_all) {
                        g_filedlg.filename[0] = '\0';
                        selected_all = 0;
                    }
                    len = (int)strlen(g_filedlg.filename);
                    if (len < (int)sizeof(g_filedlg.filename) - 1) {
                        g_filedlg.filename[len] = (char)ev.ascii;
                        g_filedlg.filename[len + 1] = '\0';
                        redraw = 1;
                    }
                }
            } else if (ev.ascii == 0 || ev.ascii == 0xE0) {
                switch (ev.scan) {
                case SCAN_ALT_O:
                    g_filedlg.focus = DLG_FOCUS_OK;
                    selected_all = 0;
                    redraw = 1;
                    break;
                case SCAN_ALT_A:
                    g_filedlg.focus = DLG_FOCUS_CANCEL;
                    selected_all = 0;
                    redraw = 1;
                    break;
                case SCAN_ALT_H:
                    g_filedlg.focus = DLG_FOCUS_HELP;
                    selected_all = 0;
                    redraw = 1;
                    break;
                case SCAN_ALT_V:
                    g_filedlg.focus = DLG_FOCUS_DIRLIST;
                    selected_all = 0;
                    redraw = 1;
                    break;
                case SCAN_ALT_D:
                    if (g_filedlg.mode == DLG_MODE_OPEN) {
                        g_filedlg.focus = DLG_FOCUS_FILELIST;
                        selected_all = 0;
                        redraw = 1;
                    }
                    break;
                case SCAN_UP:
                    if (g_filedlg.focus == DLG_FOCUS_FILELIST && g_filedlg.file_sel > 0) {
                        g_filedlg.file_sel--;
                        redraw = 1;
                    } else if (g_filedlg.focus == DLG_FOCUS_DIRLIST && g_filedlg.dir_sel > 0) {
                        g_filedlg.dir_sel--;
                        redraw = 1;
                    }
                    break;
                case SCAN_DOWN:
                    if (g_filedlg.focus == DLG_FOCUS_FILELIST &&
                        g_filedlg.file_sel < g_filedlg.file_count - 1) {
                        g_filedlg.file_sel++;
                        redraw = 1;
                    } else if (g_filedlg.focus == DLG_FOCUS_DIRLIST &&
                               g_filedlg.dir_sel < g_filedlg.dir_count - 1) {
                        g_filedlg.dir_sel++;
                        redraw = 1;
                    }
                    break;
                case SCAN_PGUP:
                    if (g_filedlg.focus == DLG_FOCUS_FILELIST && g_filedlg.file_sel > 0) {
                        g_filedlg.file_sel = (g_filedlg.file_sel > 5) ?
                            g_filedlg.file_sel - 5 : 0;
                        redraw = 1;
                    } else if (g_filedlg.focus == DLG_FOCUS_DIRLIST && g_filedlg.dir_sel > 0) {
                        g_filedlg.dir_sel = (g_filedlg.dir_sel > 5) ?
                            g_filedlg.dir_sel - 5 : 0;
                        redraw = 1;
                    }
                    break;
                case SCAN_PGDN:
                    if (g_filedlg.focus == DLG_FOCUS_FILELIST &&
                        g_filedlg.file_sel < g_filedlg.file_count - 1) {
                        g_filedlg.file_sel = (g_filedlg.file_sel < g_filedlg.file_count - 6) ?
                            g_filedlg.file_sel + 5 : g_filedlg.file_count - 1;
                        redraw = 1;
                    } else if (g_filedlg.focus == DLG_FOCUS_DIRLIST &&
                               g_filedlg.dir_sel < g_filedlg.dir_count - 1) {
                        g_filedlg.dir_sel = (g_filedlg.dir_sel < g_filedlg.dir_count - 6) ?
                            g_filedlg.dir_sel + 5 : g_filedlg.dir_count - 1;
                        redraw = 1;
                    }
                    break;
                case SCAN_F1:
                    show_info_dialog();
                    redraw = 1;
                    break;
                }
            }
        }
    }

    ui_cursor_visible(CURSOR_HIDE);
    dlg_restore_region();
    return g_filedlg.result;
}

int file_dialog_open(void)
{
    g_filedlg.mode = DLG_MODE_OPEN;
    strcpy(g_filedlg.filename, "*.TXT");
    return fd_run_dialog(9, 3, 62, 18);
}

int file_dialog_saveas(void)
{
    g_filedlg.mode = DLG_MODE_SAVEAS;
    return fd_run_dialog(12, 3, 56, 18);
}

static void execute_command(int cmd_id)
{
    char tmp_name[64];

    g_ed.menu_open   = 0;
    g_ed.active_menu = MENU_NONE;

    switch (cmd_id) {
        case CMD_FILE_NEW:
            strcpy(g_ed.filename, "UNBENANN.TXT");
            clear_buffer();
            strcpy(g_ed.status_msg, "Neues Dokument geoeffnet.");
            break;

        case CMD_FILE_OPEN:
            render_screen();
            if (file_dialog_open() == DLG_RESULT_OK) {
                if (load_file(g_filedlg.filename)) {
                    strcpy(g_ed.filename, g_filedlg.filename);
                    sprintf(g_ed.status_msg, "Geladen: %s", base_filename(g_ed.filename));
                } else {
                    strcpy(g_ed.status_msg, "Fehler: Datei konnte nicht geoeffnet werden.");
                }
            }
            break;

        case CMD_FILE_SAVE:
            if (strcmp(base_filename(g_ed.filename), "UNBENANN.TXT") == 0 ||
                g_ed.filename[0] == '\0') {
                render_screen();
                strcpy(g_filedlg.filename, base_filename(g_ed.filename));
                if (file_dialog_saveas() == DLG_RESULT_OK) {
                    if (save_file(g_filedlg.filename)) {
                        strcpy(g_ed.filename, g_filedlg.filename);
                    }
                }
            } else {
                save_file(g_ed.filename);
            }
            break;

        case CMD_FILE_SAVEAS:
            render_screen();
            strcpy(g_filedlg.filename, base_filename(g_ed.filename));
            if (file_dialog_saveas() == DLG_RESULT_OK) {
                if (save_file(g_filedlg.filename)) {
                    strcpy(g_ed.filename, g_filedlg.filename);
                }
            }
            break;

        case CMD_FILE_EXIT:
            g_ed.running = 0;
            break;

        case CMD_EDIT_COPY:
            strcpy(g_ed.clipboard, g_ed.lines[g_ed.cur_line]);
            g_ed.has_clipboard = 1;
            strcpy(g_ed.status_msg, "Zeile in Zwischenablage kopiert.");
            break;

        case CMD_EDIT_CUT:
            strcpy(g_ed.clipboard, g_ed.lines[g_ed.cur_line]);
            g_ed.has_clipboard = 1;
            editor_delete_line(g_ed.cur_line);
            strcpy(g_ed.status_msg, "Zeile ausgeschnitten.");
            break;

        case CMD_EDIT_PASTE:
            if (g_ed.has_clipboard && g_ed.line_count < MAX_LINES) {
                int i;
                for (i = g_ed.line_count; i > g_ed.cur_line + 1; i--) {
                    strcpy(g_ed.lines[i], g_ed.lines[i - 1]);
                }
                g_ed.line_count++;
                strcpy(g_ed.lines[g_ed.cur_line + 1], g_ed.clipboard);
                g_ed.cur_line++;
                g_ed.cur_col = 0;
                g_ed.dirty   = 1;
                strcpy(g_ed.status_msg, "Zeile eingefuegt.");
            }
            break;

        case CMD_EDIT_CLEAR:
            editor_delete_char();
            break;

        case CMD_SEARCH_FIND:
            strcpy(tmp_name, g_ed.search_term);
            render_screen();
            if (prompt_input_dialog("Suchen", "Suchbegriff:", tmp_name, sizeof(tmp_name))) {
                strcpy(g_ed.search_term, tmp_name);
                find_next_occurrence();
            }
            break;

        case CMD_SEARCH_NEXT:
            find_next_occurrence();
            break;

        case CMD_HELP_INFO:
            render_screen();
            show_info_dialog();
            strcpy(g_ed.status_msg, "F1=Hilfe  ALT=Menue aktivieren  ESC=Beenden");
            break;
    }
}

static void move_menu_selection(int delta)
{
    const MenuDef *m = &g_menus[g_ed.active_menu];
    int next = g_ed.selected_item;
    int tries = 0;

    if (m->count <= 0) {
        return;
    }

    do {
        next = (next + delta + m->count) % m->count;
        tries++;
    } while (strcmp(m->items[next].label, "---") == 0 && tries < m->count);

    g_ed.selected_item = next;
}

static void handle_key(const UIEvent *ev)
{
    int cur_len;

    if (g_ed.menu_open) {
        if (ev->ascii == KEY_ESC) {
            g_ed.menu_open   = 0;
            g_ed.active_menu = MENU_NONE;
            strcpy(g_ed.status_msg, "F1=Hilfe  ALT=Menue aktivieren  ESC=Beenden");
            return;
        }
        if (ev->ascii == KEY_ENTER) {
            execute_command(g_menus[g_ed.active_menu].items[g_ed.selected_item].cmd_id);
            return;
        }
        switch (ev->scan) {
            case SCAN_LEFT:
                g_ed.active_menu   = (g_ed.active_menu + MENU_COUNT - 1) % MENU_COUNT;
                g_ed.selected_item = 0;
                return;
            case SCAN_RIGHT:
                g_ed.active_menu   = (g_ed.active_menu + 1) % MENU_COUNT;
                g_ed.selected_item = 0;
                return;
            case SCAN_UP:
                move_menu_selection(-1);
                return;
            case SCAN_DOWN:
                move_menu_selection(1);
                return;
        }
        if (ev->ascii >= 'a' && ev->ascii <= 'z') {
            unsigned char up = (unsigned char)(ev->ascii - 32);
            const MenuDef *m = &g_menus[g_ed.active_menu];
            int i;
            for (i = 0; i < m->count; i++) {
                if (m->items[i].hotkey == up) {
                    execute_command(m->items[i].cmd_id);
                    return;
                }
            }
        } else if (ev->ascii >= 'A' && ev->ascii <= 'Z') {
            const MenuDef *m = &g_menus[g_ed.active_menu];
            int i;
            for (i = 0; i < m->count; i++) {
                if (m->items[i].hotkey == ev->ascii) {
                    execute_command(m->items[i].cmd_id);
                    return;
                }
            }
        }
        return;
    }

    if (ev->ascii == KEY_ESC) {
        g_ed.running = 0;
        return;
    }

    if (ev->ascii == 0 || ev->ascii == 0xE0) {
        switch (ev->scan) {
            case SCAN_F1:
                execute_command(CMD_HELP_INFO);
                break;
            case SCAN_F2:
                execute_command(CMD_FILE_SAVE);
                break;
            case SCAN_F3:
                execute_command(CMD_SEARCH_NEXT);
                break;
            case SCAN_F10:
                g_ed.active_menu   = MENU_DATEI;
                g_ed.selected_item = 0;
                g_ed.menu_open     = 1;
                strcpy(g_ed.status_msg, "Menue aktiv - ENTER waehlen, ESC schliesst");
                break;
            case SCAN_ALT_D:
                g_ed.active_menu   = MENU_DATEI;
                g_ed.selected_item = 0;
                g_ed.menu_open     = 1;
                break;
            case SCAN_ALT_B:
                g_ed.active_menu   = MENU_BEARBEITEN;
                g_ed.selected_item = 0;
                g_ed.menu_open     = 1;
                break;
            case SCAN_ALT_S:
                g_ed.active_menu   = MENU_SUCHEN;
                g_ed.selected_item = 0;
                g_ed.menu_open     = 1;
                break;
            case SCAN_ALT_H:
            case SCAN_ALT_O:
                g_ed.active_menu   = MENU_HILFE;
                g_ed.selected_item = 0;
                g_ed.menu_open     = 1;
                break;
            case SCAN_ALT_X:
                g_ed.running = 0;
                break;
            case SCAN_UP:
                if (g_ed.cur_line > 0) {
                    g_ed.cur_line--;
                    cur_len = (int)strlen(g_ed.lines[g_ed.cur_line]);
                    if (g_ed.cur_col > cur_len) g_ed.cur_col = cur_len;
                }
                break;
            case SCAN_DOWN:
                if (g_ed.cur_line + 1 < g_ed.line_count) {
                    g_ed.cur_line++;
                    cur_len = (int)strlen(g_ed.lines[g_ed.cur_line]);
                    if (g_ed.cur_col > cur_len) g_ed.cur_col = cur_len;
                }
                break;
            case SCAN_LEFT:
                if (g_ed.cur_col > 0) {
                    g_ed.cur_col--;
                } else if (g_ed.cur_line > 0) {
                    g_ed.cur_line--;
                    g_ed.cur_col = (int)strlen(g_ed.lines[g_ed.cur_line]);
                }
                break;
            case SCAN_RIGHT:
                cur_len = (int)strlen(g_ed.lines[g_ed.cur_line]);
                if (g_ed.cur_col < cur_len) {
                    g_ed.cur_col++;
                } else if (g_ed.cur_line + 1 < g_ed.line_count) {
                    g_ed.cur_line++;
                    g_ed.cur_col = 0;
                }
                break;
            case SCAN_HOME:
                g_ed.cur_col = 0;
                break;
            case SCAN_END:
                g_ed.cur_col = (int)strlen(g_ed.lines[g_ed.cur_line]);
                break;
            case SCAN_PGUP:
                g_ed.cur_line -= EDITOR_HEIGHT;
                if (g_ed.cur_line < 0) g_ed.cur_line = 0;
                cur_len = (int)strlen(g_ed.lines[g_ed.cur_line]);
                if (g_ed.cur_col > cur_len) g_ed.cur_col = cur_len;
                break;
            case SCAN_PGDN:
                g_ed.cur_line += EDITOR_HEIGHT;
                if (g_ed.cur_line >= g_ed.line_count) g_ed.cur_line = g_ed.line_count - 1;
                cur_len = (int)strlen(g_ed.lines[g_ed.cur_line]);
                if (g_ed.cur_col > cur_len) g_ed.cur_col = cur_len;
                break;
            case SCAN_INS:
                g_ed.insert_mode = !g_ed.insert_mode;
                break;
            case SCAN_DEL:
                editor_delete_char();
                break;
        }
        return;
    }

    if (ev->ascii == KEY_ENTER) {
        editor_newline();
    } else if (ev->ascii == KEY_BACKSPACE) {
        editor_backspace();
    } else if (ev->ascii == KEY_TAB) {
        int spaces = (TAB_WIDTH > 0) ? (TAB_WIDTH - (g_ed.cur_col % TAB_WIDTH)) : 4;
        int i;
        if (g_ed.cur_col + spaces > MAX_LINE_LEN - 1) {
            spaces = MAX_LINE_LEN - 1 - g_ed.cur_col;
        }
        for (i = 0; i < spaces; i++) {
            editor_insert_char(' ');
        }
    } else if (ev->ascii >= 0x20 && ev->ascii <= 0x7E) {
        editor_insert_char(ev->ascii);
    }
}

static void handle_mouse(const UIEvent *ev)
{
    int mx = (int)ev->mouse_x;
    int my = (int)ev->mouse_y;

    if (ev->type != EVT_MOUSE_DOWN) {
        return;
    }

    if (my == 0) {
        int clicked = MENU_NONE;
        if (mx >= 1  && mx <= 7)  clicked = MENU_DATEI;
        if (mx >= 9  && mx <= 20) clicked = MENU_BEARBEITEN;
        if (mx >= 22 && mx <= 29) clicked = MENU_SUCHEN;
        if (mx >= 31 && mx <= 42) clicked = MENU_HILFE;

        if (clicked != MENU_NONE) {
            if (g_ed.menu_open && g_ed.active_menu == clicked) {
                g_ed.menu_open   = 0;
                g_ed.active_menu = MENU_NONE;
            } else {
                g_ed.active_menu   = clicked;
                g_ed.selected_item = 0;
                g_ed.menu_open     = 1;
            }
        }
        return;
    }

    if (g_ed.menu_open && g_ed.active_menu != MENU_NONE) {
        const MenuDef *m = &g_menus[g_ed.active_menu];
        int item_idx = my - 2;
        if (mx > m->x && mx < m->x + m->width - 1 &&
            item_idx >= 0 && item_idx < m->count) {
            if (strcmp(m->items[item_idx].label, "---") != 0) {
                execute_command(m->items[item_idx].cmd_id);
            }
        } else {
            g_ed.menu_open   = 0;
            g_ed.active_menu = MENU_NONE;
        }
        return;
    }

    if (mx >= EDITOR_LEFT && mx <= EDITOR_RIGHT &&
        my >= EDITOR_TOP  && my <= EDITOR_BOTTOM) {
        int target_line = g_ed.scroll_y + (my - EDITOR_TOP);
        int target_col  = g_ed.scroll_x + (mx - EDITOR_LEFT);
        int line_len;

        if (target_line >= g_ed.line_count) {
            target_line = g_ed.line_count - 1;
        }
        line_len = (int)strlen(g_ed.lines[target_line]);
        if (target_col > line_len) {
            target_col = line_len;
        }
        g_ed.cur_line = target_line;
        g_ed.cur_col  = target_col;
    }
}

int main(int argc, char *argv[])
{
    UIEvent ev;
    int dirty_render = 1;

    install_crit_handler();

    memset(&g_ed, 0, sizeof(g_ed));
    g_ed.insert_mode = 1;
    g_ed.running     = 1;
    g_ed.active_menu = MENU_NONE;
    strcpy(g_ed.status_msg, "F1=Hilfe  ALT+Menue aktivieren  ESC=Beenden");

    if (argc > 1 && argv[1] != NULL && argv[1][0] != '\0') {
        strncpy(g_ed.filename, argv[1], sizeof(g_ed.filename) - 1);
        if (!load_file(g_ed.filename)) {
            clear_buffer();
            strcpy(g_ed.status_msg, "Neue Datei erstellt.");
        }
    } else {
        strcpy(g_ed.filename, "UNBENANN.TXT");
        init_buffer_welcome();
    }

    if (ui_init() != 0) {
        remove_crit_handler();
        fprintf(stderr, "Fehler bei der TUI-Initialisierung.\n");
        return 1;
    }

    while (g_ed.running) {
        if (dirty_render) {
            render_screen();
            dirty_render = 0;
        }

        if (ui_poll_event(&ev) != EVT_NONE) {
            if (ev.type == EVT_KEY) {
                handle_key(&ev);
                dirty_render = 1;
            } else if (ev.type == EVT_MOUSE_DOWN) {
                handle_mouse(&ev);
                dirty_render = 1;
            }
        }
    }

    ui_shutdown();
    remove_crit_handler();
    printf("%s - Autor: %s (%s)\n", APP_TITLE, APP_AUTHOR, APP_LICENSE);
    return 0;
}