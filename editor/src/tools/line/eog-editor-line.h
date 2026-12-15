/*
 * Line geometry in image pixels. Endpoints use subpixel precision.
 * Stroke width is stored in image pixels and scaled only for display.
 */

#pragma once

#include "eog-crop-coords.h"

#include <stdbool.h>

#define EOG_EDITOR_LINE_MIN_LENGTH 0.5
#define EOG_EDITOR_LINE_HIT_TOLERANCE 8.0
#define EOG_EDITOR_LINE_HANDLE_TOLERANCE 10.0

typedef struct {
  unsigned id;
  double x1;
  double y1;
  double x2;
  double y2;
  unsigned rgb;
  int stroke;
} EogEditorLine;

typedef enum {
  EOG_EDITOR_LINE_HIT_NONE = 0,
  EOG_EDITOR_LINE_HIT_BODY,
  EOG_EDITOR_LINE_HIT_START,
  EOG_EDITOR_LINE_HIT_END
} EogEditorLineHit;

double eog_editor_line_length (double x1, double y1, double x2, double y2);
double eog_editor_line_angle_degrees (double x1, double y1, double x2, double y2);
double eog_editor_line_display_width (int stroke, double zoom);

bool eog_editor_line_is_drawable (double x1, double y1, double x2, double y2);

/* Shift constraint. The start point stays put. The result is then shortened
 * so the end stays inside the working image without changing the angle. */
void eog_editor_line_constrain (double x1,
                               double y1,
                               double x2,
                               double y2,
                               double image_width,
                               double image_height,
                               double *out_x,
                               double *out_y);

void eog_editor_line_clamp_end (double x1,
                               double y1,
                               double *x2,
                               double *y2,
                               double image_width,
                               double image_height);

/* Move both endpoints by the same delta, shortened so both stay inside. */
void eog_editor_line_translate (double *x1,
                               double *y1,
                               double *x2,
                               double *y2,
                               double dx,
                               double dy,
                               double image_width,
                               double image_height);

void eog_editor_line_to_original (const EogCropRect *working,
                                 double local_x,
                                 double local_y,
                                 double *original_x,
                                 double *original_y);

void eog_editor_line_to_local (const EogCropRect *working,
                              double original_x,
                              double original_y,
                              double *local_x,
                              double *local_y);

/* Topmost match wins. Coordinates are original-image pixels. */
int eog_editor_line_pick (const EogEditorLine *lines,
                         int count,
                         const EogCropFrame *frame,
                         int image_width,
                         int image_height,
                         double origin_x,
                         double origin_y,
                         double widget_x,
                         double widget_y,
                         EogEditorLineHit *hit);
