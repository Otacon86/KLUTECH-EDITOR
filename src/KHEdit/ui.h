/* ============================================================================
 * Projekt:  KLUTECH EDITOR v0.2701 (KHEDIT.COM)
 * Datei:    ui.h
 * Autor:    Otacon86
 * Lizenz:   Open Source / Freeware (MIT License)
 * Zweck:    C-Header mit Farbkonstanten, Scancodes, UIEvent-Struktur und
 *           __cdecl-Prototypen fuer das 16-Bit x86-Assembler-Modul (ui.asm).
 * ============================================================================ */

#ifndef KH_UI_H
#define KH_UI_H

#define KH_CDECL __cdecl

/* Bildschirm-Geometrie (Standard 80x25 Textmodus) */
#define SCREEN_COLS       80
#define SCREEN_ROWS       25
#define EDITOR_LEFT       1
#define EDITOR_TOP        2
#define EDITOR_RIGHT      78
#define EDITOR_BOTTOM     22
#define EDITOR_WIDTH      78
#define EDITOR_HEIGHT     21

/* Textmodus-Videosegmente (Farbe & Monochrom) */
#define VRAM_COLOR_SEG    0xB800
#define VRAM_MONO_SEG     0xB000

/* Klassische MS-DOS EDIT / CUA Farbpalette (Attribut-Byte: BG<<4 | FG) */
#define ATTR_MENU_BAR     0x70
#define ATTR_MENU_HOTKEY  0x74
#define ATTR_MENU_ACTIVE  0x0F
#define ATTR_MENU_ACT_HK  0x0E
#define ATTR_EDITOR_BG    0x17
#define ATTR_EDITOR_TEXT  0x1F
#define ATTR_EDITOR_HINT  0x1E
#define ATTR_EDITOR_FRAME 0x1B
#define ATTR_EDITOR_TITLE 0x71
#define ATTR_SCROLLBAR    0x31
#define ATTR_STATUS_BAR   0x30
#define ATTR_STATUS_KEY   0x34
#define ATTR_DIALOG_BG    0x70
#define ATTR_DIALOG_TITLE 0x7F
#define ATTR_DIALOG_BTN   0x2F
#define ATTR_SHADOW       0x08

/* Monochrom-Fallback (MDA / Hercules 0xB000) */
#define MONO_NORMAL       0x07
#define MONO_BRIGHT       0x0F
#define MONO_REVERSE      0x70

/* Cursor-Darstellung fuer ui_cursor_visible() */
#define CURSOR_HIDE       0
#define CURSOR_INSERT     1
#define CURSOR_OVERWRITE  2

/* Ereignistypen fuer ui_poll_event() */
#define EVT_NONE          0
#define EVT_KEY           1
#define EVT_MOUSE_DOWN    2
#define EVT_MOUSE_UP      3

/* ASCII- und BIOS-Scancodes (INT 16h) */
#define KEY_BACKSPACE     0x08
#define KEY_TAB           0x09
#define KEY_ENTER         0x0D
#define KEY_ESC           0x1B

#define SCAN_ESC          0x01
#define SCAN_F1           0x3B
#define SCAN_F2           0x3C
#define SCAN_F3           0x3D
#define SCAN_F10          0x44
#define SCAN_HOME         0x47
#define SCAN_UP           0x48
#define SCAN_PGUP         0x49
#define SCAN_LEFT         0x4B
#define SCAN_RIGHT        0x4D
#define SCAN_END          0x4F
#define SCAN_DOWN         0x50
#define SCAN_PGDN         0x51
#define SCAN_INS          0x52
#define SCAN_DEL          0x53

/* ALT-Tastenkombinationen fuer CUA-Menueleiste */
#define SCAN_ALT_D        0x20
#define SCAN_ALT_B        0x30
#define SCAN_ALT_S        0x1F
#define SCAN_ALT_H        0x23
#define SCAN_ALT_O        0x18
#define SCAN_ALT_X        0x2D

/* Menue-Indizes */
#define MENU_NONE         -1
#define MENU_DATEI        0
#define MENU_BEARBEITEN   1
#define MENU_SUCHEN       2
#define MENU_HILFE        3
#define MENU_COUNT        4

/* Eingabe-Ereignisstruktur (ausgefuellt durch ui.asm) */
typedef struct {
    unsigned char type;
    unsigned char ascii;
    unsigned char scan;
    unsigned char shift;
    unsigned char mouse_x;
    unsigned char mouse_y;
    unsigned char buttons;
    unsigned char reserved;
} UIEvent;

extern unsigned int  KH_CDECL ui_video_seg;
extern unsigned char KH_CDECL ui_is_mono;
extern unsigned char KH_CDECL ui_has_mouse;

int  KH_CDECL ui_init(void);
void KH_CDECL ui_shutdown(void);

void KH_CDECL ui_mouse_show(void);
void KH_CDECL ui_mouse_hide(void);

void KH_CDECL ui_set_cursor(int col, int row);
void KH_CDECL ui_cursor_visible(int mode);

void KH_CDECL ui_clear_screen(unsigned char attr);
void KH_CDECL ui_put_char(int col, int row, unsigned char ch, unsigned char attr);
void KH_CDECL ui_put_str(int col, int row, const char *str, unsigned char attr);
void KH_CDECL ui_fill_rect(int x, int y, int w, int h, unsigned char ch, unsigned char attr);
void KH_CDECL ui_draw_box(int x, int y, int w, int h, unsigned char attr, int double_border, int shadow);

void KH_CDECL ui_draw_frame(const char *title, const char *status_left, const char *status_right, int active_menu);

int  KH_CDECL ui_poll_event(UIEvent *ev);

/* Dialog-Fokus-Felder */
#define DLG_FOCUS_FILENAME  0
#define DLG_FOCUS_FILELIST  1
#define DLG_FOCUS_DIRLIST   2
#define DLG_FOCUS_OK        3
#define DLG_FOCUS_CANCEL    4
#define DLG_FOCUS_HELP      5
#define DLG_NUM_FIELDS      6

/* Dialog-Modi */
#define DLG_MODE_OPEN       0
#define DLG_MODE_SAVEAS     1

/* Dialog-Ergebnis */
#define DLG_RESULT_OK       1
#define DLG_RESULT_CANCEL   0

#define DLG_MAX_FILES       50
#define DLG_MAX_DIRS        40

typedef struct {
    int  mode;
    char filename[128];
    char path[128];
    unsigned char drive;
    char file_list[DLG_MAX_FILES][13];
    int  file_count;
    int  file_sel;
    char dir_list[DLG_MAX_DIRS][16];
    int  dir_count;
    int  dir_sel;
    int  focus;
    int  result;
    char status_msg[128];
} FileDialog;

extern FileDialog g_filedlg;

int  KH_CDECL file_dialog_open(void);
int  KH_CDECL file_dialog_saveas(void);

int  fd_scan_files(const char *wildcard, char file_list[][13], int max_files);
int  fd_scan_dirs_drives(char list[][16], int max_entries);
void fd_get_curdir(char *buf, int size);
void fd_chdir(const char *path);
unsigned char fd_getdrive(void);
void fd_setdrive(unsigned char drive);

#endif /* KH_UI_H */

