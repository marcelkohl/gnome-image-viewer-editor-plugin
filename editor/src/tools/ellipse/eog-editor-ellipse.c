/*
 * The ellipse is built in image space and stroked with a uniform line
 * width. Scaling a circle by unequal factors and then stroking it would
 * make the horizontal and vertical thicknesses differ, so the path is a
 * cubic approximation of the ellipse and the stroke is applied without a
 * non-uniform transform.
 */

#include "eog-editor-ellipse.h"

#include <math.h>
#include <string.h>

/* Cubic approximation of a quarter circle. */
#define EOG_EDITOR_ELLIPSE_KAPPA 0.5522847498307936

bool
eog_editor_ellipse_is_drawable (double width, double height)
{
  return eog_editor_rect_is_drawable (width, height);
}

void
eog_editor_ellipse_from_corners (double x1,
                                double y1,
                                double x2,
                                double y2,
                                double *x,
                                double *y,
                                double *width,
                                double *height)
{
  eog_editor_rect_from_corners (x1, y1, x2, y2, x, y, width, height);
}

void
eog_editor_ellipse_square (double anchor_x,
                          double anchor_y,
                          double pointer_x,
                          double pointer_y,
                          double image_width,
                          double image_height,
                          double *out_x,
                          double *out_y)
{
  eog_editor_rect_square (anchor_x, anchor_y, pointer_x, pointer_y,
                          image_width, image_height, out_x, out_y);
}

static void
as_rect (const EogEditorEllipse *ellipse, EogEditorRect *rect)
{
  memset (rect, 0, sizeof *rect);
  rect->id = ellipse->id;
  rect->x = ellipse->x;
  rect->y = ellipse->y;
  rect->width = ellipse->width;
  rect->height = ellipse->height;
  rect->border_rgb = ellipse->border_rgb;
  rect->fill_rgb = ellipse->fill_rgb;
  rect->stroke = ellipse->stroke;
  rect->mode = ellipse->mode;
}

static void
copy_style (const EogEditorEllipse *style, EogEditorEllipse *ellipse)
{
  ellipse->id = style->id;
  ellipse->border_rgb = style->border_rgb;
  ellipse->fill_rgb = style->fill_rgb;
  ellipse->stroke = style->stroke;
  ellipse->mode = style->mode;
}

void
eog_editor_ellipse_translate (EogEditorEllipse *ellipse,
                             double dx,
                             double dy,
                             double image_width,
                             double image_height)
{
  EogEditorRect rect;

  if (ellipse == NULL)
    return;
  as_rect (ellipse, &rect);
  eog_editor_rect_translate (&rect, dx, dy, image_width, image_height);
  ellipse->x = rect.x;
  ellipse->y = rect.y;
}

void
eog_editor_ellipse_resize (const EogEditorEllipse *origin,
                          EogEditorRectHit handle,
                          double dx,
                          double dy,
                          bool square,
                          double image_width,
                          double image_height,
                          EogEditorEllipse *result)
{
  EogEditorRect box;
  EogEditorRect resized;

  if (origin == NULL || result == NULL)
    return;
  as_rect (origin, &box);
  eog_editor_rect_resize (&box, handle, dx, dy, square, image_width, image_height, &resized);
  result->x = resized.x;
  result->y = resized.y;
  result->width = resized.width;
  result->height = resized.height;
  copy_style (origin, result);
}

void
eog_editor_ellipse_path (cairo_t *cr,
                        double center_x,
                        double center_y,
                        double radius_x,
                        double radius_y)
{
  double kx;
  double ky;

  if (cr == NULL || radius_x <= 0.0 || radius_y <= 0.0)
    return;
  kx = radius_x * EOG_EDITOR_ELLIPSE_KAPPA;
  ky = radius_y * EOG_EDITOR_ELLIPSE_KAPPA;
  cairo_new_sub_path (cr);
  cairo_move_to (cr, center_x + radius_x, center_y);
  cairo_curve_to (cr,
                  center_x + radius_x, center_y + ky,
                  center_x + kx, center_y + radius_y,
                  center_x, center_y + radius_y);
  cairo_curve_to (cr,
                  center_x - kx, center_y + radius_y,
                  center_x - radius_x, center_y + ky,
                  center_x - radius_x, center_y);
  cairo_curve_to (cr,
                  center_x - radius_x, center_y - ky,
                  center_x - kx, center_y - radius_y,
                  center_x, center_y - radius_y);
  cairo_curve_to (cr,
                  center_x + kx, center_y - radius_y,
                  center_x + radius_x, center_y - ky,
                  center_x + radius_x, center_y);
  cairo_close_path (cr);
}

static void
set_rgb (cairo_t *cr, unsigned rgb)
{
  cairo_set_source_rgba (cr,
                         ((rgb >> 16) & 255) / 255.0,
                         ((rgb >> 8) & 255) / 255.0,
                         (rgb & 255) / 255.0,
                         1.0);
}

static bool
ray_metrics (double px,
             double py,
             double x,
             double y,
             double width,
             double height,
             double *unit,
             double *radial)
{
  double radius_x = width * 0.5;
  double radius_y = height * 0.5;
  double dx;
  double dy;
  double distance;

  if (radius_x <= 0.0 || radius_y <= 0.0 || unit == NULL || radial == NULL)
    return false;
  dx = (px - (x + radius_x)) / radius_x;
  dy = (py - (y + radius_y)) / radius_y;
  distance = sqrt (dx * dx + dy * dy);
  *unit = distance;
  if (distance > 0.000001) {
    double ux = dx / distance;
    double uy = dy / distance;
    *radial = hypot (ux * radius_x, uy * radius_y);
  } else {
    *radial = radius_x < radius_y ? radius_x : radius_y;
  }
  return true;
}

/* Pad stays inside the bounding-box corners. A corner of a circle is about
 * 0.414 radii outside the curve, so a pad below 0.25 radii cannot select it. */
static double
hit_pad (double tolerance, double width, double height)
{
  double limit = width < height ? width : height;
  double capped;

  if (tolerance < 0.0)
    tolerance = 0.0;
  limit *= 0.25;
  capped = tolerance < limit ? tolerance : limit;
  if (capped < 0.0)
    return 0.0;
  return capped;
}

static bool
inside_or_near (double px,
                double py,
                double x,
                double y,
                double width,
                double height,
                double pad,
                bool *deep_inside)
{
  double unit = 0.0;
  double radial = 0.0;

  if (!ray_metrics (px, py, x, y, width, height, &unit, &radial))
    return false;
  if (deep_inside != NULL)
    *deep_inside = unit < 1.0 && (1.0 - unit) * radial > pad;
  if (unit <= 1.0)
    return true;
  return (unit - 1.0) * radial <= pad;
}

bool
eog_editor_ellipse_contains (const EogEditorEllipse *ellipse,
                            double image_x,
                            double image_y,
                            double tolerance)
{
  double pad;
  double inner_width;
  double inner_height;
  bool deep_inside = false;
  bool stroke_consumes;

  if (ellipse == NULL || !eog_editor_ellipse_is_drawable (ellipse->width, ellipse->height))
    return false;
  pad = hit_pad (tolerance, ellipse->width, ellipse->height);
  stroke_consumes = ellipse->mode != EOG_EDITOR_RECT_FILL &&
                    (ellipse->stroke * 2.0 >= ellipse->width ||
                     ellipse->stroke * 2.0 >= ellipse->height);
  if (ellipse->mode == EOG_EDITOR_RECT_FILL || stroke_consumes)
    return inside_or_near (image_x, image_y, ellipse->x, ellipse->y,
                           ellipse->width, ellipse->height, pad, NULL);

  if (!inside_or_near (image_x, image_y, ellipse->x, ellipse->y,
                       ellipse->width, ellipse->height, pad, NULL))
    return false;
  if (ellipse->mode != EOG_EDITOR_RECT_OUTLINE)
    return true;

  inner_width = ellipse->width - (double) ellipse->stroke * 2.0 - pad * 2.0;
  inner_height = ellipse->height - (double) ellipse->stroke * 2.0 - pad * 2.0;
  if (inner_width <= 0.0 || inner_height <= 0.0)
    return true;
  inside_or_near (image_x, image_y,
                  ellipse->x + (double) ellipse->stroke + pad,
                  ellipse->y + (double) ellipse->stroke + pad,
                  inner_width, inner_height, 0.0, &deep_inside);
  return !deep_inside;
}

void
eog_editor_ellipse_paint (cairo_t *cr,
                         double x,
                         double y,
                         double width,
                         double height,
                         double stroke,
                         int mode,
                         unsigned border_rgb,
                         unsigned fill_rgb)
{
  double center_x;
  double center_y;
  double radius_x;
  double radius_y;
  double inset;
  int paint_mode = mode;

  if (cr == NULL || width <= 0.0 || height <= 0.0)
    return;
  if (paint_mode < EOG_EDITOR_RECT_OUTLINE || paint_mode > EOG_EDITOR_RECT_BOTH)
    paint_mode = EOG_EDITOR_RECT_OUTLINE;
  if (stroke < 0.0)
    stroke = 0.0;

  center_x = x + width * 0.5;
  center_y = y + height * 0.5;
  cairo_save (cr);
  cairo_new_path (cr);
  cairo_set_antialias (cr, CAIRO_ANTIALIAS_DEFAULT);
  cairo_set_fill_rule (cr, CAIRO_FILL_RULE_WINDING);
  cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);

  if (paint_mode == EOG_EDITOR_RECT_FILL ||
      stroke * 2.0 >= width ||
      stroke * 2.0 >= height) {
    unsigned rgb = paint_mode == EOG_EDITOR_RECT_FILL ? fill_rgb : border_rgb;
    set_rgb (cr, rgb);
    eog_editor_ellipse_path (cr, center_x, center_y, width * 0.5, height * 0.5);
    cairo_fill (cr);
    cairo_restore (cr);
    return;
  }

  inset = stroke * 0.5;
  radius_x = width * 0.5 - inset;
  radius_y = height * 0.5 - inset;
  if (radius_x <= 0.0 || radius_y <= 0.0) {
    set_rgb (cr, border_rgb);
    eog_editor_ellipse_path (cr, center_x, center_y, width * 0.5, height * 0.5);
    cairo_fill (cr);
    cairo_restore (cr);
    return;
  }

  if (paint_mode == EOG_EDITOR_RECT_BOTH) {
    double inner_x = radius_x - inset;
    double inner_y = radius_y - inset;
    if (inner_x > 0.0 && inner_y > 0.0) {
      set_rgb (cr, fill_rgb);
      eog_editor_ellipse_path (cr, center_x, center_y, inner_x, inner_y);
      cairo_fill (cr);
    }
  }

  set_rgb (cr, border_rgb);
  cairo_set_line_width (cr, stroke);
  eog_editor_ellipse_path (cr, center_x, center_y, radius_x, radius_y);
  cairo_stroke (cr);
  cairo_restore (cr);
}
