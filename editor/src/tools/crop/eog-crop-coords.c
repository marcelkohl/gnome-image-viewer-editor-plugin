#include "eog-crop-coords.h"

#include <math.h>

static int
scaled_length (int image_length, double zoom)
{
  if (image_length <= 0 || zoom <= 0.0)
    return 0;
  return (int) floor ((double) image_length * zoom + 0.5);
}

void
eog_crop_frame_from_view (const EogCropViewGeom *view, EogCropFrame *frame)
{
  int scaled_w = scaled_length (view->image_width, view->zoom);
  int scaled_h = scaled_length (view->image_height, view->zoom);

  frame->scaled_width = scaled_w;
  frame->scaled_height = scaled_h;
  frame->centered_x = scaled_w <= view->viewport_width;
  frame->centered_y = scaled_h <= view->viewport_height;

  if (frame->centered_x)
    frame->origin_x = (view->viewport_width - scaled_w) / 2;
  else
    frame->origin_x = -view->h_scroll;

  if (frame->centered_y)
    frame->origin_y = (view->viewport_height - scaled_h) / 2;
  else
    frame->origin_y = -view->v_scroll;
}

bool
eog_crop_widget_to_image (const EogCropFrame *frame,
                          int image_width,
                          int image_height,
                          double widget_x,
                          double widget_y,
                          double *image_x,
                          double *image_y)
{
  if (frame->scaled_width <= 0.0 || frame->scaled_height <= 0.0 ||
      image_width < 1 || image_height < 1)
    return false;

  *image_x = (widget_x - frame->origin_x) * (double) image_width / frame->scaled_width;
  *image_y = (widget_y - frame->origin_y) * (double) image_height / frame->scaled_height;
  return true;
}

void
eog_crop_image_to_widget (const EogCropFrame *frame,
                          int image_width,
                          int image_height,
                          double image_x,
                          double image_y,
                          double *widget_x,
                          double *widget_y)
{
  if (image_width < 1 || image_height < 1 ||
      frame->scaled_width <= 0.0 || frame->scaled_height <= 0.0) {
    *widget_x = frame->origin_x;
    *widget_y = frame->origin_y;
    return;
  }

  *widget_x = frame->origin_x + image_x * frame->scaled_width / (double) image_width;
  *widget_y = frame->origin_y + image_y * frame->scaled_height / (double) image_height;
}

bool
eog_crop_selection_box (const EogCropFrame *frame,
                        int image_width,
                        int image_height,
                        const EogCropRect *rect,
                        EogCropBox *box)
{
  double x0, y0, x1, y1;

  if (!eog_crop_rect_is_valid (rect, image_width, image_height))
    return false;

  eog_crop_image_to_widget (frame, image_width, image_height, rect->x, rect->y, &x0, &y0);
  eog_crop_image_to_widget (frame,
                            image_width,
                            image_height,
                            rect->x + rect->width,
                            rect->y + rect->height,
                            &x1,
                            &y1);
  box->x = x0;
  box->y = y0;
  box->width = x1 - x0;
  box->height = y1 - y0;
  return box->width > 0.0 && box->height > 0.0;
}

bool
eog_crop_widget_on_image (const EogCropFrame *frame, double widget_x, double widget_y)
{
  if (frame->scaled_width <= 0.0 || frame->scaled_height <= 0.0)
    return false;

  return widget_x >= frame->origin_x &&
         widget_y >= frame->origin_y &&
         widget_x < frame->origin_x + frame->scaled_width &&
         widget_y < frame->origin_y + frame->scaled_height;
}

int
eog_crop_major_step (double pixels_per_image_pixel)
{
  static const int steps[] = {
    1, 2, 5, 10, 20, 50, 100, 200, 500,
    1000, 2000, 5000, 10000, 20000, 50000, 100000
  };
  int index;
  int best = 1;
  double best_distance = 1.0e9;

  if (pixels_per_image_pixel <= 0.0)
    return 1;

  for (index = 0; index < (int) (sizeof steps / sizeof steps[0]); index++) {
    double spacing = (double) steps[index] * pixels_per_image_pixel;
    double distance;

    if (spacing >= 60.0 && spacing <= 100.0)
      return steps[index];

    distance = spacing > 80.0 ? spacing - 80.0 : 80.0 - spacing;
    if (distance < best_distance) {
      best = steps[index];
      best_distance = distance;
    }
    if (spacing > 100.0)
      break;
  }

  return best;
}

int
eog_crop_minor_step (int major_step, double pixels_per_image_pixel)
{
  int fifth;
  int half;

  if (major_step <= 1 || pixels_per_image_pixel <= 0.0)
    return 0;

  if (major_step % 5 == 0) {
    fifth = major_step / 5;
    if (fifth >= 1 && (double) fifth * pixels_per_image_pixel >= 6.0)
      return fifth;
  }

  if (major_step % 2 == 0) {
    half = major_step / 2;
    if (half >= 1 && (double) half * pixels_per_image_pixel >= 6.0)
      return half;
  }

  return 0;
}
