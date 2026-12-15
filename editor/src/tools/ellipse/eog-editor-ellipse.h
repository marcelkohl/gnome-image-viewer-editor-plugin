/*
 * Ellipse geometry in original-image pixels. The stored width and height
 * are the outer bounds of the ellipse. The stroke is painted inside those
 * bounds with a uniform thickness in image pixels.
 *
 * Bounding-box operations reuse the rectangle helpers. This file does not
 * introduce another coordinate system.
 */

#pragma once

#include "eog-editor-rect.h"

#include <cairo.h>
#include <stdbool.h>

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
} EogEditorEllipse;

bool eog_editor_ellipse_is_drawable (double width, double height);

/* First corner stays the press point. All four drag directions are normalized. */
void eog_editor_ellipse_from_corners (double x1,
                                     double y1,
                                     double x2,
                                     double y2,
                                     double *x,
                                     double *y,
                                     double *width,
                                     double *height);

/* Equal width and height from the anchored corner. A boundary shortens both. */
void eog_editor_ellipse_square (double anchor_x,
                               double anchor_y,
                               double pointer_x,
                               double pointer_y,
                               double image_width,
                               double image_height,
                               double *out_x,
                               double *out_y);

void eog_editor_ellipse_translate (EogEditorEllipse *ellipse,
                                  double dx,
                                  double dy,
                                  double image_width,
                                  double image_height);

/* Opposite edges stay put. Shift makes a corner drag a circle. */
void eog_editor_ellipse_resize (const EogEditorEllipse *origin,
                               EogEditorRectHit handle,
                               double dx,
                               double dy,
                               bool square,
                               double image_width,
                               double image_height,
                               EogEditorEllipse *result);

bool eog_editor_ellipse_contains (const EogEditorEllipse *ellipse,
                                 double image_x,
                                 double image_y,
                                 double tolerance);

/* Appends the elliptical path used by painting. Radii are the path radii. */
void eog_editor_ellipse_path (cairo_t *cr,
                             double center_x,
                             double center_y,
                             double radius_x,
                             double radius_y);

void eog_editor_ellipse_paint (cairo_t *cr,
                              double x,
                              double y,
                              double width,
                              double height,
                              double stroke,
                              int mode,
                              unsigned border_rgb,
                              unsigned fill_rgb);
