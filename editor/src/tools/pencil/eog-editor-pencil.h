/*
 * Freehand pencil strokes in original-image pixels. Sampled points are
 * immutable after commit and shared by reference. Visual geometry uses an
 * origin and scale relative to the original sample bounding box.
 *
 * Ownership model:
 * - EogEditorPencilPoints is heap-allocated and refcounted (refs starts at 1).
 * - Each EogEditorPencil that references a buffer holds one ref via init/copy/
 *   assign. clear/unref releases that ref; the buffer frees at refs == 0.
 * - Live drawing: plugin->pencil_live_points owns the collecting buffer.
 *   pencil_preview holds an additional ref to the same buffer. Commit copies
 *   into a sheet item (another ref) and into undo history (another ref).
 *   Releasing live points and clearing the preview must leave the sheet/history
 *   refs intact.
 * - Sheet insert_item / push_op call item_ref so structure assignment of items
 *   that contain pencil pointers remains balanced with matching item_unref.
 * - eog_editor_pencil_init must not read pencil->points: the destination may be
 *   an uninitialized stack object. Callers zero or clear first.
 * - eog_editor_sheet_find_pencil returns a non-owning view; do not clear it.
 */

#pragma once

#include "eog-editor-rect.h"

#include <cairo.h>
#include <stdbool.h>

typedef enum {
  EOG_EDITOR_PENCIL_SMOOTH_NONE = 0,
  EOG_EDITOR_PENCIL_SMOOTH_LOW,
  EOG_EDITOR_PENCIL_SMOOTH_MEDIUM,
  EOG_EDITOR_PENCIL_SMOOTH_HIGH
} EogEditorPencilSmoothing;

typedef struct EogEditorPencilPoints EogEditorPencilPoints;

struct EogEditorPencilPoints {
  int refs;
  int count;
  int capacity;
  int subpath_count;
  int subpath_capacity;
  double *xy;
  int *breaks;
};

typedef struct {
  unsigned id;
  EogEditorPencilPoints *points;
  double origin_x;
  double origin_y;
  double scale_x;
  double scale_y;
  double sample_min_x;
  double sample_min_y;
  double sample_max_x;
  double sample_max_y;
  unsigned rgb;
  int stroke;
  int smoothing;
} EogEditorPencil;

EogEditorPencilPoints *eog_editor_pencil_points_new (void);
EogEditorPencilPoints *eog_editor_pencil_points_ref (EogEditorPencilPoints *points);
void eog_editor_pencil_points_unref (EogEditorPencilPoints *points);

bool eog_editor_pencil_points_append (EogEditorPencilPoints *points, double x, double y);
bool eog_editor_pencil_points_begin_subpath (EogEditorPencilPoints *points);
bool eog_editor_pencil_points_equal (const EogEditorPencilPoints *first,
                                    const EogEditorPencilPoints *second);

/* Initializes pencil. The destination must be zeroed or previously cleared —
 * this function does not release a prior points pointer. Call
 * eog_editor_pencil_clear first when replacing an existing pencil. */
void eog_editor_pencil_init (EogEditorPencil *pencil,
                            EogEditorPencilPoints *points,
                            unsigned rgb,
                            int stroke,
                            int smoothing);
void eog_editor_pencil_clear (EogEditorPencil *pencil);
void eog_editor_pencil_copy (EogEditorPencil *destination, const EogEditorPencil *source);
void eog_editor_pencil_assign (EogEditorPencil *destination, const EogEditorPencil *source);

bool eog_editor_pencil_is_drawable (const EogEditorPencil *pencil);
bool eog_editor_pencil_is_dot (const EogEditorPencil *pencil);
void eog_editor_pencil_bounds (const EogEditorPencil *pencil,
                              double *x,
                              double *y,
                              double *width,
                              double *height);

void eog_editor_pencil_translate (EogEditorPencil *pencil,
                                 double dx,
                                 double dy,
                                 double image_width,
                                 double image_height);

/* Shift on corners locks aspect. Stroke width is unchanged. */
void eog_editor_pencil_resize (const EogEditorPencil *origin,
                              EogEditorRectHit handle,
                              double dx,
                              double dy,
                              bool proportional,
                              double image_width,
                              double image_height,
                              EogEditorPencil *result);

void eog_editor_pencil_build_path (cairo_t *cr, const EogEditorPencil *pencil);
void eog_editor_pencil_paint (cairo_t *cr, const EogEditorPencil *pencil, double display_width);

bool eog_editor_pencil_contains (const EogEditorPencil *pencil,
                                double image_x,
                                double image_y,
                                double tolerance);

int eog_editor_pencil_smoothing_from_text (const char *text);
const char *eog_editor_pencil_smoothing_text (int smoothing);
