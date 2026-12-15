/*
 * In-memory crop history.
 *
 * Every applied crop is a rectangle in the original image. The working
 * image is the rectangle at the current history position. Undo and redo
 * only move that position. Pixel storage stays with the caller.
 */

#pragma once

#include "eog-crop-coords.h"

#include <stdbool.h>

typedef struct {
  int original_width;
  int original_height;
  EogCropRect *history;
  int length;
  int capacity;
  int position;
  bool fit_mode;
  double zoom;
  double h_scroll;
  double v_scroll;
} EogCropEdit;

void eog_crop_edit_init (EogCropEdit *edit, int original_width, int original_height);
void eog_crop_edit_clear (EogCropEdit *edit);

EogCropRect eog_crop_edit_working (const EogCropEdit *edit);
bool eog_crop_edit_is_modified (const EogCropEdit *edit);
bool eog_crop_edit_can_undo (const EogCropEdit *edit);
bool eog_crop_edit_can_redo (const EogCropEdit *edit);
bool eog_crop_edit_selection_is_entire (const EogCropEdit *edit, const EogCropRect *local);

/* local is relative to the current working image. A full-image selection
 * is a no-op and returns false. A successful apply clears the redo branch. */
bool eog_crop_edit_apply (EogCropEdit *edit, const EogCropRect *local);
bool eog_crop_edit_undo (EogCropEdit *edit);
bool eog_crop_edit_redo (EogCropEdit *edit);
void eog_crop_edit_discard_redo (EogCropEdit *edit);

bool eog_crop_edit_to_original (const EogCropEdit *edit,
                               const EogCropRect *local,
                               EogCropRect *absolute);

void eog_crop_edit_begin_manual_zoom (EogCropEdit *edit);
void eog_crop_edit_zoom_by (EogCropEdit *edit,
                           double factor,
                           double widget_x,
                           double widget_y,
                           int viewport_width,
                           int viewport_height);
void eog_crop_edit_pan (EogCropEdit *edit,
                       double widget_dx,
                       double widget_dy,
                       int viewport_width,
                       int viewport_height);

/* Viewport size must already exclude ruler margins. */
void eog_crop_edit_view (const EogCropEdit *edit,
                        int viewport_width,
                        int viewport_height,
                        EogCropViewGeom *geom);

double eog_crop_fit_zoom (int image_width,
                         int image_height,
                         int viewport_width,
                         int viewport_height);
