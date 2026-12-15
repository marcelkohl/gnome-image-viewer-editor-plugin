/*
 * Rectangle geometry in original-image pixels. The stored width and height
 * are the outer bounds. The stroke is painted inside those bounds.
 */

#pragma once

#include "eog-crop-geometry.h"

#include <cairo.h>
#include <stdbool.h>

#define EOG_EDITOR_RECT_MIN_SIZE 1.0

typedef enum {
  EOG_EDITOR_RECT_OUTLINE = 0,
  EOG_EDITOR_RECT_FILL = 1,
  EOG_EDITOR_RECT_BOTH = 2
} EogEditorRectMode;

typedef enum {
  EOG_EDITOR_RECT_HIT_NONE = 0,
  EOG_EDITOR_RECT_HIT_BODY,
  EOG_EDITOR_RECT_HIT_N,
  EOG_EDITOR_RECT_HIT_S,
  EOG_EDITOR_RECT_HIT_E,
  EOG_EDITOR_RECT_HIT_W,
  EOG_EDITOR_RECT_HIT_NW,
  EOG_EDITOR_RECT_HIT_NE,
  EOG_EDITOR_RECT_HIT_SE,
  EOG_EDITOR_RECT_HIT_SW
} EogEditorRectHit;

typedef struct {
  unsigned id;
  double x;
  double y;
  double width;
  double height;
  unsigned border_rgb;
  unsigned fill_rgb;
  int stroke;
  int mode;
  double radius;
} EogEditorRect;

bool eog_editor_rect_is_drawable (double width, double height);
double eog_editor_rect_effective_radius (double radius, double width, double height);

/* First corner stays the press point. All four drag directions are normalized. */
void eog_editor_rect_from_corners (double x1,
                                  double y1,
                                  double x2,
                                  double y2,
                                  double *x,
                                  double *y,
                                  double *width,
                                  double *height);

/* Equal width and height from the anchored corner. A boundary shortens both. */
void eog_editor_rect_square (double anchor_x,
                            double anchor_y,
                            double pointer_x,
                            double pointer_y,
                            double image_width,
                            double image_height,
                            double *out_x,
                            double *out_y);

void eog_editor_rect_translate (EogEditorRect *rect,
                               double dx,
                               double dy,
                               double image_width,
                               double image_height);

/* Opposite edges stay put. Shift makes a corner drag a square. */
void eog_editor_rect_resize (const EogEditorRect *origin,
                            EogEditorRectHit handle,
                            double dx,
                            double dy,
                            bool square,
                            double image_width,
                            double image_height,
                            EogEditorRect *result);

bool eog_editor_rect_contains (const EogEditorRect *rect,
                              double image_x,
                              double image_y,
                              double tolerance);

EogEditorRectHit eog_editor_rect_hit_handle (double widget_x,
                                            double widget_y,
                                            double sel_x,
                                            double sel_y,
                                            double sel_w,
                                            double sel_h,
                                            double viewport_w,
                                            double viewport_h);

void eog_editor_rect_paint (cairo_t *cr,
                           double x,
                           double y,
                           double width,
                           double height,
                           double radius,
                           double stroke,
                           int mode,
                           unsigned border_rgb,
                           unsigned fill_rgb);
