/*
 * Conversions between image pixels and overlay widget coordinates.
 *
 * The mapping follows Eye of GNOME 45.3's private scroll view:
 * the displayed size is floor(image_pixels * zoom + 0.5), the image is
 * centered when that size fits the viewport, and otherwise the widget
 * origin is the negative scroll offset. Scroll is not applied on top of
 * centering. Zoom is already in logical pixels, so the widget scale
 * factor is not applied again.
 */

#pragma once

#include "eog-crop-geometry.h"

#include <stdbool.h>

typedef struct {
  int image_width;
  int image_height;
  double zoom;
  int viewport_width;
  int viewport_height;
  double h_scroll;
  double v_scroll;
} EogCropViewGeom;

typedef struct {
  double origin_x;
  double origin_y;
  double scaled_width;
  double scaled_height;
  bool centered_x;
  bool centered_y;
} EogCropFrame;

typedef struct {
  double x;
  double y;
  double width;
  double height;
} EogCropBox;

void eog_crop_frame_from_view (const EogCropViewGeom *view, EogCropFrame *frame);

bool eog_crop_widget_to_image (const EogCropFrame *frame,
                              int image_width,
                              int image_height,
                              double widget_x,
                              double widget_y,
                              double *image_x,
                              double *image_y);

void eog_crop_image_to_widget (const EogCropFrame *frame,
                              int image_width,
                              int image_height,
                              double image_x,
                              double image_y,
                              double *widget_x,
                              double *widget_y);

bool eog_crop_selection_box (const EogCropFrame *frame,
                            int image_width,
                            int image_height,
                            const EogCropRect *rect,
                            EogCropBox *box);

bool eog_crop_widget_on_image (const EogCropFrame *frame, double widget_x, double widget_y);

/* Major tick spacing in image pixels. Targets about 60–100 logical pixels. */
int eog_crop_major_step (double pixels_per_image_pixel);

/* Minor step in image pixels, or 0 when there is no room for minor ticks. */
int eog_crop_minor_step (int major_step, double pixels_per_image_pixel);
