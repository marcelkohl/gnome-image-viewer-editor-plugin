/*
 * Full-resolution composition of committed lines over a crop of the
 * original pixbuf. Screen overlays are not drawn here.
 */

#pragma once

#include "eog-crop-geometry.h"
#include "eog-editor-line.h"
#include "eog-editor-sheet.h"

#include <cairo.h>
#include <gdk-pixbuf/gdk-pixbuf.h>

GdkPixbuf *eog_editor_compose (GdkPixbuf *original,
                              const EogCropRect *bounds,
                              const EogEditorLine *lines,
                              int count);

/* Paints lines, rectangles, ellipses, and pencil strokes in stacking order. Handles are not drawn. */
GdkPixbuf *eog_editor_compose_items (GdkPixbuf *original,
                                    const EogCropRect *bounds,
                                    const EogEditorItem *items,
                                    int count);

void eog_editor_compose_stroke (cairo_t *cr,
                               double x1,
                               double y1,
                               double x2,
                               double y2,
                               double width,
                               unsigned rgb);
