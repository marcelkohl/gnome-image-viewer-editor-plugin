/*
 * Shared Editor preferences. Crop selection memory, per-tool style, and
 * the global recent-color list live in one key file.
 */

#pragma once

#include <glib.h>

G_BEGIN_DECLS

#define EOG_EDITOR_RECENT_LIMIT 5
#define EOG_EDITOR_LINE_COLOR_DEFAULT 0xE53935u
#define EOG_EDITOR_LINE_WIDTH_DEFAULT 2
#define EOG_EDITOR_RECT_BORDER_DEFAULT 0xE53935u
#define EOG_EDITOR_RECT_FILL_DEFAULT 0xFDD835u
#define EOG_EDITOR_RECT_WIDTH_DEFAULT 2
#define EOG_EDITOR_RECT_RADIUS_MAX 512
#define EOG_EDITOR_ELLIPSE_BORDER_DEFAULT 0xE53935u
#define EOG_EDITOR_ELLIPSE_FILL_DEFAULT 0xFDD835u
#define EOG_EDITOR_ELLIPSE_WIDTH_DEFAULT 2
#define EOG_EDITOR_PENCIL_COLOR_DEFAULT 0xE53935u
#define EOG_EDITOR_PENCIL_WIDTH_DEFAULT 4
#define EOG_EDITOR_PENCIL_SMOOTH_DEFAULT 1
#define EOG_EDITOR_TEXT_FONT_PREF_DEFAULT "Sans"
#define EOG_EDITOR_TEXT_SIZE_PREF_DEFAULT 32
#define EOG_EDITOR_TEXT_COLOR_PREF_DEFAULT 0x000000u
#define EOG_EDITOR_TEXT_OUTLINE_COLOR_PREF_DEFAULT 0xFFFFFFu
#define EOG_EDITOR_TEXT_BACKGROUND_COLOR_PREF_DEFAULT 0xFDD835u
#define EOG_EDITOR_TEXT_OUTLINE_WIDTH_PREF_DEFAULT 2

typedef struct {
  const char *name;
  guint32 rgb;
} EogEditorSwatch;

typedef struct {
  char font_family[128];
  int font_size;
  gboolean bold;
  gboolean italic;
  gboolean underline;
  int align;
  guint32 color;
  gboolean outline_enabled;
  int outline_width;
  guint32 outline_color;
  gboolean background_enabled;
  guint32 background_color;
} EogEditorTextPrefs;

const EogEditorSwatch *eog_editor_palette (int *count);
gboolean eog_editor_color_parse (const char *text, guint32 *color);
char *eog_editor_color_format (guint32 color);
void eog_editor_colors_push (guint32 *colors, int *count, guint32 color);

void eog_editor_prefs_get_style (const char *tool, guint32 *color, int *stroke);
void eog_editor_prefs_set_style (const char *tool, guint32 color, int stroke);
void eog_editor_prefs_get_rectangle (guint32 *border,
                                    guint32 *fill,
                                    int *stroke,
                                    int *mode,
                                    int *radius);
void eog_editor_prefs_set_rectangle (guint32 border,
                                    guint32 fill,
                                    int stroke,
                                    int mode,
                                    int radius);
void eog_editor_prefs_get_ellipse (guint32 *border,
                                  guint32 *fill,
                                  int *stroke,
                                  int *mode);
void eog_editor_prefs_set_ellipse (guint32 border,
                                  guint32 fill,
                                  int stroke,
                                  int mode);
void eog_editor_prefs_get_pencil (guint32 *color, int *stroke, int *smoothing);
void eog_editor_prefs_set_pencil (guint32 color, int stroke, int smoothing);
void eog_editor_prefs_get_text (EogEditorTextPrefs *prefs);
void eog_editor_prefs_set_text (const EogEditorTextPrefs *prefs);
int eog_editor_prefs_recent (guint32 *colors, int max_count);
void eog_editor_prefs_push_recent (guint32 color);

G_END_DECLS
