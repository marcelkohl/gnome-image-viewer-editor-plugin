/*
 * Last crop rectangle, shared by every window in this process and stored
 * in the user's config directory. The file records only x, y, width, and
 * height in image pixels.
 */

#pragma once

#include "eog-crop-geometry.h"

#include <glib.h>

G_BEGIN_DECLS

typedef enum {
  EOG_CROP_REMEMBER_DRAG = 0,
  EOG_CROP_REMEMBER_MOVE,
  EOG_CROP_REMEMBER_RESIZE,
  EOG_CROP_REMEMBER_NUDGE,
  EOG_CROP_REMEMBER_COPY,
  EOG_CROP_REMEMBER_APPLY,
  EOG_CROP_REMEMBER_EXPORT,
  EOG_CROP_REMEMBER_RESTORE,
  EOG_CROP_REMEMBER_REDRAW,
  EOG_CROP_REMEMBER_ZOOM,
  EOG_CROP_REMEMBER_SCROLL,
  EOG_CROP_REMEMBER_WINDOW,
  EOG_CROP_REMEMBER_ESCAPE,
  EOG_CROP_REMEMBER_LEAVE,
  EOG_CROP_REMEMBER_UNDO,
  EOG_CROP_REMEMBER_REDO,
  EOG_CROP_REMEMBER_INCOMPATIBLE,
  EOG_CROP_REMEMBER_SELECT_ALL
} EogCropRememberReason;

typedef enum {
  EOG_CROP_RESTORE_ENTER = 0,
  EOG_CROP_RESTORE_APPLY,
  EOG_CROP_RESTORE_UNDO,
  EOG_CROP_RESTORE_REDO,
  EOG_CROP_RESTORE_EXPORT,
  EOG_CROP_RESTORE_ESCAPE,
  EOG_CROP_RESTORE_ZOOM,
  EOG_CROP_RESTORE_WINDOW
} EogCropRestoreWhen;

gboolean eog_crop_memory_should_store (EogCropRememberReason reason,
                                      const EogCropRect *rect,
                                      int image_width,
                                      int image_height);
gboolean eog_crop_memory_should_restore (EogCropRestoreWhen when);
gboolean eog_crop_selection_fits (const EogCropRect *rect, int image_width, int image_height);

/* NULL uses $XDG_CONFIG_HOME/image-viewer-plugins or ~/.config/image-viewer-plugins.
 * Tests pass a repository-local directory and must not leave this NULL. */
void eog_crop_memory_set_directory (const char *directory);
char *eog_crop_memory_config_path (void);

gboolean eog_crop_memory_get (EogCropRect *rect);
void eog_crop_memory_remember (const EogCropRect *rect);
void eog_crop_memory_flush (void);
void eog_crop_memory_reset_for_tests (void);
void eog_crop_memory_set_pending_for_test (const EogCropRect *rect, gint64 changed_usec);

G_END_DECLS
