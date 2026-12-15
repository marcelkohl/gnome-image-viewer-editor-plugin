/*
 * Image-space color sampling for the Eyedropper. Samples composed working
 * pixels (original + committed annotations), never overlay decorations.
 */

#pragma once

#include "eog-crop-geometry.h"
#include "eog-editor-sheet.h"

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <stdbool.h>

typedef struct {
  guint32 rgb;
  guint8 alpha;
  bool outside_image;
  bool fully_transparent;
} EogEditorSample;

/* Sample one original-image pixel after crop and annotation composition.
 * image_x/image_y are in original-image coordinates. */
bool eog_editor_sample_pixel (GdkPixbuf *original,
                             const EogCropRect *working,
                             const EogEditorItem *items,
                             int count,
                             double image_x,
                             double image_y,
                             EogEditorSample *out);

/* Nearest-neighbor magnifier tile centered on image_x/image_y.
 * Caller owns the returned pixbuf. size must be odd (9 or 11). */
GdkPixbuf *eog_editor_sample_neighborhood (GdkPixbuf *original,
                                          const EogCropRect *working,
                                          const EogEditorItem *items,
                                          int count,
                                          double image_x,
                                          double image_y,
                                          int size);
