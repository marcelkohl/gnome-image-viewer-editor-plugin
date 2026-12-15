#include "eog-editor-line.h"

#include <glib.h>
#include <math.h>

double
eog_editor_line_length (double x1, double y1, double x2, double y2)
{
  return hypot (x2 - x1, y2 - y1);
}

double
eog_editor_line_angle_degrees (double x1, double y1, double x2, double y2)
{
  double degrees = atan2 (y2 - y1, x2 - x1) * 180.0 / G_PI;

  if (degrees < 0.0)
    degrees += 360.0;
  return degrees;
}

double
eog_editor_line_display_width (int stroke, double zoom)
{
  if (stroke < 1 || zoom <= 0.0)
    return 0.0;
  return (double) stroke * zoom;
}

bool
eog_editor_line_is_drawable (double x1, double y1, double x2, double y2)
{
  return eog_editor_line_length (x1, y1, x2, y2) >= EOG_EDITOR_LINE_MIN_LENGTH;
}

void
eog_editor_line_clamp_end (double x1,
                           double y1,
                           double *x2,
                           double *y2,
                           double image_width,
                           double image_height)
{
  double dx;
  double dy;
  double limit = 1.0;

  if (x2 == NULL || y2 == NULL)
    return;
  if (image_width < 0.0)
    image_width = 0.0;
  if (image_height < 0.0)
    image_height = 0.0;

  dx = *x2 - x1;
  dy = *y2 - y1;
  if (dx > 0.0)
    limit = fmin (limit, (image_width - x1) / dx);
  else if (dx < 0.0)
    limit = fmin (limit, (0.0 - x1) / dx);
  if (dy > 0.0)
    limit = fmin (limit, (image_height - y1) / dy);
  else if (dy < 0.0)
    limit = fmin (limit, (0.0 - y1) / dy);
  if (limit < 0.0)
    limit = 0.0;
  *x2 = x1 + dx * limit;
  *y2 = y1 + dy * limit;
}

void
eog_editor_line_constrain (double x1,
                           double y1,
                           double x2,
                           double y2,
                           double image_width,
                           double image_height,
                           double *out_x,
                           double *out_y)
{
  double length = hypot (x2 - x1, y2 - y1);
  double step = G_PI / 4.0;
  double snapped;
  double end_x;
  double end_y;

  if (out_x == NULL || out_y == NULL)
    return;
  if (length < EOG_EDITOR_LINE_MIN_LENGTH) {
    *out_x = x1;
    *out_y = y1;
    return;
  }

  snapped = round (atan2 (y2 - y1, x2 - x1) / step) * step;
  end_x = x1 + cos (snapped) * length;
  end_y = y1 + sin (snapped) * length;
  eog_editor_line_clamp_end (x1, y1, &end_x, &end_y, image_width, image_height);
  *out_x = end_x;
  *out_y = end_y;
}

void
eog_editor_line_translate (double *x1,
                           double *y1,
                           double *x2,
                           double *y2,
                           double dx,
                           double dy,
                           double image_width,
                           double image_height)
{
  double limit = 1.0;

  if (x1 == NULL || y1 == NULL || x2 == NULL || y2 == NULL)
    return;

  if (dx > 0.0) {
    limit = fmin (limit, (image_width - *x1) / dx);
    limit = fmin (limit, (image_width - *x2) / dx);
  } else if (dx < 0.0) {
    limit = fmin (limit, (0.0 - *x1) / dx);
    limit = fmin (limit, (0.0 - *x2) / dx);
  }
  if (dy > 0.0) {
    limit = fmin (limit, (image_height - *y1) / dy);
    limit = fmin (limit, (image_height - *y2) / dy);
  } else if (dy < 0.0) {
    limit = fmin (limit, (0.0 - *y1) / dy);
    limit = fmin (limit, (0.0 - *y2) / dy);
  }
  if (limit < 0.0)
    limit = 0.0;
  *x1 += dx * limit;
  *y1 += dy * limit;
  *x2 += dx * limit;
  *y2 += dy * limit;
}

void
eog_editor_line_to_original (const EogCropRect *working,
                             double local_x,
                             double local_y,
                             double *original_x,
                             double *original_y)
{
  if (original_x != NULL)
    *original_x = (working != NULL ? working->x : 0) + local_x;
  if (original_y != NULL)
    *original_y = (working != NULL ? working->y : 0) + local_y;
}

void
eog_editor_line_to_local (const EogCropRect *working,
                          double original_x,
                          double original_y,
                          double *local_x,
                          double *local_y)
{
  if (local_x != NULL)
    *local_x = original_x - (working != NULL ? working->x : 0);
  if (local_y != NULL)
    *local_y = original_y - (working != NULL ? working->y : 0);
}

static double
point_distance (double x1, double y1, double x2, double y2)
{
  return hypot (x2 - x1, y2 - y1);
}

static double
segment_distance (double px, double py, double x1, double y1, double x2, double y2)
{
  double dx = x2 - x1;
  double dy = y2 - y1;
  double length_sq = dx * dx + dy * dy;
  double t;
  double cx;
  double cy;

  if (length_sq < 0.000001)
    return point_distance (px, py, x1, y1);
  t = ((px - x1) * dx + (py - y1) * dy) / length_sq;
  if (t < 0.0)
    t = 0.0;
  if (t > 1.0)
    t = 1.0;
  cx = x1 + t * dx;
  cy = y1 + t * dy;
  return point_distance (px, py, cx, cy);
}

int
eog_editor_line_pick (const EogEditorLine *lines,
                      int count,
                      const EogCropFrame *frame,
                      int image_width,
                      int image_height,
                      double origin_x,
                      double origin_y,
                      double widget_x,
                      double widget_y,
                      EogEditorLineHit *hit)
{
  int index;

  if (hit != NULL)
    *hit = EOG_EDITOR_LINE_HIT_NONE;
  if (lines == NULL || frame == NULL || count < 1)
    return -1;

  for (index = count - 1; index >= 0; index--) {
    double local_x1 = lines[index].x1 - origin_x;
    double local_y1 = lines[index].y1 - origin_y;
    double local_x2 = lines[index].x2 - origin_x;
    double local_y2 = lines[index].y2 - origin_y;
    double sx1 = 0.0;
    double sy1 = 0.0;
    double sx2 = 0.0;
    double sy2 = 0.0;
    EogEditorLineHit found = EOG_EDITOR_LINE_HIT_NONE;

    eog_crop_image_to_widget (frame, image_width, image_height, local_x1, local_y1, &sx1, &sy1);
    eog_crop_image_to_widget (frame, image_width, image_height, local_x2, local_y2, &sx2, &sy2);
    if (point_distance (widget_x, widget_y, sx1, sy1) <= EOG_EDITOR_LINE_HANDLE_TOLERANCE)
      found = EOG_EDITOR_LINE_HIT_START;
    else if (point_distance (widget_x, widget_y, sx2, sy2) <= EOG_EDITOR_LINE_HANDLE_TOLERANCE)
      found = EOG_EDITOR_LINE_HIT_END;
    else if (segment_distance (widget_x, widget_y, sx1, sy1, sx2, sy2) <= EOG_EDITOR_LINE_HIT_TOLERANCE)
      found = EOG_EDITOR_LINE_HIT_BODY;
    if (found != EOG_EDITOR_LINE_HIT_NONE) {
      if (hit != NULL)
        *hit = found;
      return index;
    }
  }
  return -1;
}
