/*
 * Shared color palette controls for Editor drawing tools.
 * Supports optional None, recent colors, eyedropper and custom chooser.
 */

#pragma once

#include "eog-editor-icons.h"

#include <gtk/gtk.h>
#include <stdbool.h>

G_BEGIN_DECLS

typedef enum {
  EOG_EDITOR_COLOR_TARGET_NONE = 0,
  EOG_EDITOR_COLOR_TARGET_LINE,
  EOG_EDITOR_COLOR_TARGET_PENCIL,
  EOG_EDITOR_COLOR_TARGET_RECT_BORDER,
  EOG_EDITOR_COLOR_TARGET_RECT_FILL,
  EOG_EDITOR_COLOR_TARGET_ELLIPSE_BORDER,
  EOG_EDITOR_COLOR_TARGET_ELLIPSE_FILL,
  EOG_EDITOR_COLOR_TARGET_TEXT_FG,
  EOG_EDITOR_COLOR_TARGET_TEXT_OUTLINE,
  EOG_EDITOR_COLOR_TARGET_TEXT_BACKGROUND
} EogEditorColorTarget;

typedef void (*EogEditorColorPicked) (gpointer user_data,
                                     guint32 color,
                                     gboolean enable);
typedef void (*EogEditorEyedropperRequested) (gpointer user_data);

typedef struct {
  GtkWidget *box;
  GtkWidget *palette[8];
  GtkWidget *recent[5];
  GtkWidget *none;
  GtkWidget *eyedropper;
  GtkWidget *add;
  gboolean allow_none;
  gboolean none_sensitive;
  guint32 current_color;
  gboolean enabled;
} EogEditorColorPalette;

/* Two-row palette: predefined colors, then fixed recent slots + "+" + eyedropper. */
void eog_editor_color_palette_init (EogEditorColorPalette *palette,
                                   gboolean allow_none,
                                   EogEditorColorPicked on_color,
                                   EogEditorEyedropperRequested on_eyedropper,
                                   gpointer user_data);

void eog_editor_color_palette_refresh (EogEditorColorPalette *palette,
                                      guint32 current_color,
                                      gboolean enabled,
                                      gboolean none_sensitive);

void eog_editor_color_palette_refresh_recents (EogEditorColorPalette *palette);

/* Refresh every live palette instance after a confirmed color change. */
void eog_editor_color_palettes_refresh_all_recents (void);

gboolean eog_editor_color_swatch_draw (GtkWidget *widget,
                                      cairo_t *cr,
                                      guint32 color,
                                      gboolean selected,
                                      gboolean is_none);

G_END_DECLS
