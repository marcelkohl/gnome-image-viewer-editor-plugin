#include "eog-editor-rect.h"

#include <math.h>
#include <string.h>

#define EOG_EDITOR_PI 3.141592653589793

bool
eog_editor_rect_is_drawable (double width, double height)
{
  return width >= EOG_EDITOR_RECT_MIN_SIZE && height >= EOG_EDITOR_RECT_MIN_SIZE;
}

double
eog_editor_rect_effective_radius (double radius, double width, double height)
{
  double limit;

  if (radius < 0.0 || width <= 0.0 || height <= 0.0)
    return 0.0;
  limit = width < height ? width * 0.5 : height * 0.5;
  if (radius > limit)
    return limit;
  return radius;
}

void
eog_editor_rect_from_corners (double x1,
                             double y1,
                             double x2,
                             double y2,
                             double *x,
                             double *y,
                             double *width,
                             double *height)
{
  double left = x1 < x2 ? x1 : x2;
  double top = y1 < y2 ? y1 : y2;

  if (x != NULL)
    *x = left;
  if (y != NULL)
    *y = top;
  if (width != NULL)
    *width = fabs (x2 - x1);
  if (height != NULL)
    *height = fabs (y2 - y1);
}

void
eog_editor_rect_square (double anchor_x,
                       double anchor_y,
                       double pointer_x,
                       double pointer_y,
                       double image_width,
                       double image_height,
                       double *out_x,
                       double *out_y)
{
  double adx = fabs (pointer_x - anchor_x);
  double ady = fabs (pointer_y - anchor_y);
  double side = adx > ady ? adx : ady;
  double sx = pointer_x >= anchor_x ? 1.0 : -1.0;
  double sy = pointer_y >= anchor_y ? 1.0 : -1.0;
  double room_x = sx > 0.0 ? image_width - anchor_x : anchor_x;
  double room_y = sy > 0.0 ? image_height - anchor_y : anchor_y;

  if (room_x < 0.0)
    room_x = 0.0;
  if (room_y < 0.0)
    room_y = 0.0;
  if (side > room_x)
    side = room_x;
  if (side > room_y)
    side = room_y;
  if (out_x != NULL)
    *out_x = anchor_x + sx * side;
  if (out_y != NULL)
    *out_y = anchor_y + sy * side;
}

void
eog_editor_rect_translate (EogEditorRect *rect,
                          double dx,
                          double dy,
                          double image_width,
                          double image_height)
{
  double max_x;
  double max_y;

  if (rect == NULL)
    return;
  max_x = image_width - rect->width;
  max_y = image_height - rect->height;
  if (max_x < 0.0)
    max_x = 0.0;
  if (max_y < 0.0)
    max_y = 0.0;
  rect->x += dx;
  rect->y += dy;
  if (rect->x < 0.0)
    rect->x = 0.0;
  if (rect->y < 0.0)
    rect->y = 0.0;
  if (rect->x > max_x)
    rect->x = max_x;
  if (rect->y > max_y)
    rect->y = max_y;
}

static double
clamp_edge (double value, double minimum, double maximum)
{
  if (value < minimum)
    return minimum;
  if (value > maximum)
    return maximum;
  return value;
}

void
eog_editor_rect_resize (const EogEditorRect *origin,
                       EogEditorRectHit handle,
                       double dx,
                       double dy,
                       bool square,
                       double image_width,
                       double image_height,
                       EogEditorRect *result)
{
  double left;
  double top;
  double right;
  double bottom;
  bool move_left = false;
  bool move_right = false;
  bool move_top = false;
  bool move_bottom = false;

  if (result == NULL)
    return;
  if (origin == NULL) {
    memset (result, 0, sizeof *result);
    return;
  }
  *result = *origin;
  left = origin->x;
  top = origin->y;
  right = origin->x + origin->width;
  bottom = origin->y + origin->height;

  switch (handle) {
    case EOG_EDITOR_RECT_HIT_N:
      move_top = true;
      break;
    case EOG_EDITOR_RECT_HIT_S:
      move_bottom = true;
      break;
    case EOG_EDITOR_RECT_HIT_E:
      move_right = true;
      break;
    case EOG_EDITOR_RECT_HIT_W:
      move_left = true;
      break;
    case EOG_EDITOR_RECT_HIT_NW:
      move_top = true;
      move_left = true;
      break;
    case EOG_EDITOR_RECT_HIT_NE:
      move_top = true;
      move_right = true;
      break;
    case EOG_EDITOR_RECT_HIT_SE:
      move_bottom = true;
      move_right = true;
      break;
    case EOG_EDITOR_RECT_HIT_SW:
      move_bottom = true;
      move_left = true;
      break;
    default:
      return;
  }

  if (move_left)
    left = clamp_edge (origin->x + dx, 0.0, right - EOG_EDITOR_RECT_MIN_SIZE);
  if (move_right)
    right = clamp_edge (origin->x + origin->width + dx, left + EOG_EDITOR_RECT_MIN_SIZE, image_width);
  if (move_top)
    top = clamp_edge (origin->y + dy, 0.0, bottom - EOG_EDITOR_RECT_MIN_SIZE);
  if (move_bottom)
    bottom = clamp_edge (origin->y + origin->height + dy, top + EOG_EDITOR_RECT_MIN_SIZE, image_height);

  if (square && (move_left || move_right) && (move_top || move_bottom)) {
    double anchor_x = move_left ? right : left;
    double anchor_y = move_top ? bottom : top;
    double pointer_x = move_left ? left : right;
    double pointer_y = move_top ? top : bottom;
    eog_editor_rect_square (anchor_x, anchor_y, pointer_x, pointer_y,
                            image_width, image_height, &pointer_x, &pointer_y);
    left = anchor_x < pointer_x ? anchor_x : pointer_x;
    right = anchor_x < pointer_x ? pointer_x : anchor_x;
    top = anchor_y < pointer_y ? anchor_y : pointer_y;
    bottom = anchor_y < pointer_y ? pointer_y : anchor_y;
  }

  result->x = left;
  result->y = top;
  result->width = right - left;
  result->height = bottom - top;
}

static bool
inside_round (double px, double py, double x, double y, double width, double height, double radius)
{
  double right;
  double bottom;

  radius = eog_editor_rect_effective_radius (radius, width, height);
  if (px < x || py < y || px > x + width || py > y + height)
    return false;
  right = x + width;
  bottom = y + height;
  if (px < x + radius && py < y + radius)
    return hypot (px - (x + radius), py - (y + radius)) <= radius;
  if (px > right - radius && py < y + radius)
    return hypot (px - (right - radius), py - (y + radius)) <= radius;
  if (px > right - radius && py > bottom - radius)
    return hypot (px - (right - radius), py - (bottom - radius)) <= radius;
  if (px < x + radius && py > bottom - radius)
    return hypot (px - (x + radius), py - (bottom - radius)) <= radius;
  return true;
}

bool
eog_editor_rect_contains (const EogEditorRect *rect,
                         double image_x,
                         double image_y,
                         double tolerance)
{
  EogEditorRect outer;
  double inset;
  double inner_radius;

  if (rect == NULL || !eog_editor_rect_is_drawable (rect->width, rect->height))
    return false;
  if (tolerance < 0.0)
    tolerance = 0.0;
  outer = *rect;
  outer.x -= tolerance;
  outer.y -= tolerance;
  outer.width += tolerance * 2.0;
  outer.height += tolerance * 2.0;
  if (!inside_round (image_x, image_y, outer.x, outer.y, outer.width, outer.height,
                     rect->radius + tolerance))
    return false;
  if (rect->mode != EOG_EDITOR_RECT_OUTLINE)
    return true;

  inset = (double) rect->stroke + tolerance;
  if (inset * 2.0 >= rect->width || inset * 2.0 >= rect->height)
    return true;
  inner_radius = rect->radius - (double) rect->stroke;
  if (inner_radius < 0.0)
    inner_radius = 0.0;
  return !inside_round (image_x,
                        image_y,
                        rect->x + inset,
                        rect->y + inset,
                        rect->width - inset * 2.0,
                        rect->height - inset * 2.0,
                        inner_radius);
}

EogEditorRectHit
eog_editor_rect_hit_handle (double widget_x,
                           double widget_y,
                           double sel_x,
                           double sel_y,
                           double sel_w,
                           double sel_h,
                           double viewport_w,
                           double viewport_h)
{
  EogCropHit hit = eog_crop_hit_test (widget_x, widget_y, viewport_w, viewport_h,
                                      true, true, sel_x, sel_y, sel_w, sel_h);

  switch (hit) {
    case EOG_CROP_HIT_N:
      return EOG_EDITOR_RECT_HIT_N;
    case EOG_CROP_HIT_S:
      return EOG_EDITOR_RECT_HIT_S;
    case EOG_CROP_HIT_E:
      return EOG_EDITOR_RECT_HIT_E;
    case EOG_CROP_HIT_W:
      return EOG_EDITOR_RECT_HIT_W;
    case EOG_CROP_HIT_NW:
      return EOG_EDITOR_RECT_HIT_NW;
    case EOG_CROP_HIT_NE:
      return EOG_EDITOR_RECT_HIT_NE;
    case EOG_CROP_HIT_SE:
      return EOG_EDITOR_RECT_HIT_SE;
    case EOG_CROP_HIT_SW:
      return EOG_EDITOR_RECT_HIT_SW;
    default:
      return EOG_EDITOR_RECT_HIT_NONE;
  }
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

static void
add_round_rect (cairo_t *cr, double x, double y, double width, double height, double radius)
{
  radius = eog_editor_rect_effective_radius (radius, width, height);
  if (width <= 0.0 || height <= 0.0)
    return;
  if (radius < 0.5) {
    cairo_rectangle (cr, x, y, width, height);
    return;
  }
  cairo_new_sub_path (cr);
  cairo_arc (cr, x + width - radius, y + radius, radius, -EOG_EDITOR_PI * 0.5, 0.0);
  cairo_arc (cr, x + width - radius, y + height - radius, radius, 0.0, EOG_EDITOR_PI * 0.5);
  cairo_arc (cr, x + radius, y + height - radius, radius, EOG_EDITOR_PI * 0.5, EOG_EDITOR_PI);
  cairo_arc (cr, x + radius, y + radius, radius, EOG_EDITOR_PI, EOG_EDITOR_PI * 1.5);
  cairo_close_path (cr);
}

void
eog_editor_rect_paint (cairo_t *cr,
                      double x,
                      double y,
                      double width,
                      double height,
                      double radius,
                      double stroke,
                      int mode,
                      unsigned border_rgb,
                      unsigned fill_rgb)
{
  double inset;

  if (cr == NULL || width <= 0.0 || height <= 0.0)
    return;
  if (stroke < 1.0)
    stroke = 1.0;
  cairo_save (cr);
  cairo_set_antialias (cr, CAIRO_ANTIALIAS_DEFAULT);
  if (mode == EOG_EDITOR_RECT_FILL || stroke * 2.0 >= width || stroke * 2.0 >= height) {
    if (mode == EOG_EDITOR_RECT_FILL)
      set_rgb (cr, fill_rgb);
    else
      set_rgb (cr, border_rgb);
    add_round_rect (cr, x, y, width, height, radius);
    cairo_fill (cr);
    if (mode == EOG_EDITOR_RECT_BOTH && stroke * 2.0 < width && stroke * 2.0 < height) {
      /* The collapsed branch above already returned a solid border. */
    }
    cairo_restore (cr);
    return;
  }

  inset = stroke * 0.5;
  if (mode == EOG_EDITOR_RECT_BOTH) {
    double inner = stroke;
    double inner_w = width - inner * 2.0;
    double inner_h = height - inner * 2.0;
    if (inner_w > 0.0 && inner_h > 0.0) {
      set_rgb (cr, fill_rgb);
      add_round_rect (cr, x + inner, y + inner, inner_w, inner_h, radius - inner);
      cairo_fill (cr);
    }
  }
  if (mode == EOG_EDITOR_RECT_OUTLINE || mode == EOG_EDITOR_RECT_BOTH) {
    set_rgb (cr, border_rgb);
    cairo_set_line_width (cr, stroke);
    cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
    add_round_rect (cr, x + inset, y + inset, width - stroke, height - stroke, radius - inset);
    cairo_stroke (cr);
  }
  cairo_restore (cr);
}
