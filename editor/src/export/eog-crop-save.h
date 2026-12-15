/*
 * Crop output, save-state, and local file replacement.
 *
 * Dialogs stay in the plugin. This module decides which rectangle is saved,
 * whether that result differs from the last successful save, and how the
 * bytes reach a local regular file.
 */

#pragma once

#include "eog-crop-edit.h"

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <glib.h>

G_BEGIN_DECLS

typedef enum {
  EOG_CROP_FORMAT_PNG = 0,
  EOG_CROP_FORMAT_JPEG
} EogCropFormat;

typedef enum {
  EOG_CROP_EXT_NONE = 0,
  EOG_CROP_EXT_PNG,
  EOG_CROP_EXT_JPEG,
  EOG_CROP_EXT_OTHER
} EogCropExtension;

typedef enum {
  EOG_CROP_SAVE_ERROR_UNSUPPORTED = 1,
  EOG_CROP_SAVE_ERROR_CHANGED,
  EOG_CROP_SAVE_ERROR_TYPE,
  EOG_CROP_SAVE_ERROR_IO
} EogCropSaveError;

#define EOG_CROP_SAVE_ERROR (eog_crop_save_error_quark ())

typedef struct {
  gboolean valid;
  gint64 size;
  gint64 mtime_sec;
  gint32 mtime_usec;
  char *etag;
} EogCropFileStamp;

typedef struct {
  gboolean has_saved_result;
  EogCropRect saved_bounds;
  char *original_path;
} EogCropDocument;

GQuark eog_crop_save_error_quark (void);

void eog_crop_document_init (EogCropDocument *document);
void eog_crop_document_clear (EogCropDocument *document);
void eog_crop_document_set_original (EogCropDocument *document,
                                    const EogCropRect *full,
                                    const char *path);
void eog_crop_document_note_pixels_replaced (EogCropDocument *document);
void eog_crop_document_commit_export (EogCropDocument *document, const EogCropRect *bounds);

/* Crop mode never writes back to a remembered destination. */
const char *eog_crop_document_automatic_destination (const EogCropDocument *document);

gboolean eog_crop_document_output (const EogCropEdit *edit,
                                  const EogCropRect *selection,
                                  gboolean has_selection,
                                  EogCropRect *absolute,
                                  gboolean *apply_selection);
gboolean eog_crop_document_is_dirty (const EogCropDocument *document,
                                    const EogCropEdit *edit,
                                    const EogCropRect *selection,
                                    gboolean has_selection);

char *eog_crop_save_default_filename (const char *original_basename);
char *eog_crop_save_suggest_filename (const char *original_basename,
                                     const char *directory,
                                     const char *original_path,
                                     EogCropFormat format);
char *eog_crop_save_suggest_marked (const char *original_basename,
                                   const char *directory,
                                   const char *original_path,
                                   EogCropFormat format,
                                   const char *marker);
gboolean eog_crop_save_identifies_original (const char *selected, const char *original);
EogCropExtension eog_crop_save_extension_kind (const char *filename);
gboolean eog_crop_save_extension_matches (EogCropFormat format, EogCropExtension kind);
char *eog_crop_save_filename_with_format (const char *filename, EogCropFormat format);

void eog_crop_file_stamp_clear (EogCropFileStamp *stamp);
gboolean eog_crop_file_stamp (const char *path, EogCropFileStamp *stamp);
gboolean eog_crop_file_stamp_equal (const EogCropFileStamp *first, const EogCropFileStamp *second);

gboolean eog_crop_save_has_transparency (GdkPixbuf *pixbuf);
GdkPixbuf *eog_crop_save_extract (GdkPixbuf *original, const EogCropRect *absolute);
GdkPixbuf *eog_crop_save_flatten_white (GdkPixbuf *source);
gboolean eog_crop_save_encode_buffer (GdkPixbuf *pixbuf,
                                     EogCropFormat format,
                                     gchar **buffer,
                                     gsize *length,
                                     GError **error);

/* expected is checked immediately before replacement. NULL skips that check.
 * protected_original, when set, is rejected again immediately before the
 * destination is replaced. NULL skips that check.
 * The complete buffer is written to a temporary file in the destination
 * directory before the destination is replaced. */
gboolean eog_crop_save_write_bytes (const char *path,
                                   const guint8 *data,
                                   gsize length,
                                   const EogCropFileStamp *expected,
                                   const char *protected_original,
                                   GError **error);

G_END_DECLS
