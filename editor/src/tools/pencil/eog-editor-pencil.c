#include "eog-editor-pencil.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EOG_EDITOR_PENCIL_MIN_SAMPLE 0.25
#define EOG_EDITOR_PENCIL_DOT_EPSILON 0.5
#define EOG_EDITOR_PENCIL_PI 3.14159265358979323846

static void
pencil_debug (const char *format, ...)
{
  const char *value;
  va_list args;

  value = getenv ("EOG_EDITOR_DEBUG");
  if (value == NULL || strcmp (value, "1") != 0)
    return;
  fputs ("[Editor][Pencil] ", stderr);
  va_start (args, format);
  vfprintf (stderr, format, args);
  va_end (args);
  fputc ('\n', stderr);
}

static double
distance (double x1, double y1, double x2, double y2)
{
  double dx = x2 - x1;
  double dy = y2 - y1;
  return sqrt (dx * dx + dy * dy);
}

static bool
finite_point (double x, double y)
{
  return isfinite (x) && isfinite (y);
}

static void
sample_bounds (const EogEditorPencilPoints *points,
               double *min_x,
               double *min_y,
               double *max_x,
               double *max_y)
{
  int index;

  if (min_x == NULL || min_y == NULL || max_x == NULL || max_y == NULL)
    return;
  *min_x = 0.0;
  *min_y = 0.0;
  *max_x = 0.0;
  *max_y = 0.0;
  if (points == NULL || points->count < 1)
    return;
  *min_x = points->xy[0];
  *min_y = points->xy[1];
  *max_x = *min_x;
  *max_y = *min_y;
  for (index = 1; index < points->count; index++) {
    double x = points->xy[index * 2];
    double y = points->xy[index * 2 + 1];
    if (x < *min_x)
      *min_x = x;
    if (y < *min_y)
      *min_y = y;
    if (x > *max_x)
      *max_x = x;
    if (y > *max_y)
      *max_y = y;
  }
}

static void
map_point (const EogEditorPencil *pencil, double sample_x, double sample_y, double *x, double *y)
{
  if (x != NULL)
    *x = pencil->origin_x + (sample_x - pencil->sample_min_x) * pencil->scale_x;
  if (y != NULL)
    *y = pencil->origin_y + (sample_y - pencil->sample_min_y) * pencil->scale_y;
}

EogEditorPencilPoints *
eog_editor_pencil_points_new (void)
{
  EogEditorPencilPoints *points = calloc (1, sizeof (EogEditorPencilPoints));

  if (points == NULL)
    return NULL;
  points->refs = 1;
  return points;
}

EogEditorPencilPoints *
eog_editor_pencil_points_ref (EogEditorPencilPoints *points)
{
  if (points == NULL)
    return NULL;
  points->refs++;
  return points;
}

void
eog_editor_pencil_points_unref (EogEditorPencilPoints *points)
{
  if (points == NULL)
    return;
  points->refs--;
  if (points->refs > 0)
    return;
  pencil_debug ("point buffer destroyed count=%d subpaths=%d",
                points->count,
                points->subpath_count);
  free (points->xy);
  free (points->breaks);
  free (points);
}

bool
eog_editor_pencil_points_begin_subpath (EogEditorPencilPoints *points)
{
  int *grown;

  if (points == NULL)
    return false;
  if (points->subpath_count == points->subpath_capacity) {
    int next = points->subpath_capacity < 1 ? 4 : points->subpath_capacity * 2;
    grown = realloc (points->breaks, (size_t) next * sizeof (int));
    if (grown == NULL)
      return false;
    points->breaks = grown;
    points->subpath_capacity = next;
  }
  points->breaks[points->subpath_count++] = points->count;
  return true;
}

bool
eog_editor_pencil_points_append (EogEditorPencilPoints *points, double x, double y)
{
  double *grown;

  if (points == NULL || !finite_point (x, y))
    return false;
  if (points->count > 0) {
    double last_x = points->xy[(points->count - 1) * 2];
    double last_y = points->xy[(points->count - 1) * 2 + 1];
    if (distance (last_x, last_y, x, y) < EOG_EDITOR_PENCIL_MIN_SAMPLE)
      return true;
  }
  if (points->subpath_count < 1 && !eog_editor_pencil_points_begin_subpath (points))
    return false;
  if (points->count == points->capacity) {
    int next = points->capacity < 1 ? 32 : points->capacity * 2;
    grown = realloc (points->xy, (size_t) next * 2 * sizeof (double));
    if (grown == NULL)
      return false;
    points->xy = grown;
    points->capacity = next;
    pencil_debug ("point collection grew to capacity=%d (count=%d)",
                  points->capacity,
                  points->count);
  }
  points->xy[points->count * 2] = x;
  points->xy[points->count * 2 + 1] = y;
  points->count++;
  return true;
}

bool
eog_editor_pencil_points_equal (const EogEditorPencilPoints *first,
                               const EogEditorPencilPoints *second)
{
  int index;

  if (first == second)
    return true;
  if (first == NULL || second == NULL)
    return false;
  if (first->count != second->count || first->subpath_count != second->subpath_count)
    return false;
  for (index = 0; index < first->subpath_count; index++) {
    if (first->breaks[index] != second->breaks[index])
      return false;
  }
  for (index = 0; index < first->count * 2; index++) {
    if (fabs (first->xy[index] - second->xy[index]) > 0.001)
      return false;
  }
  return true;
}

void
eog_editor_pencil_init (EogEditorPencil *pencil,
                       EogEditorPencilPoints *points,
                       unsigned rgb,
                       int stroke,
                       int smoothing)
{
  if (pencil == NULL)
    return;
  /* Do not read pencil->points here. An uninitialized stack pencil can
   * contain a garbage pointer; unreffing it crashes Eye of GNOME on
   * stroke commit. Callers must zero or clear the destination first. */
  memset (pencil, 0, sizeof *pencil);
  pencil->points = eog_editor_pencil_points_ref (points);
  pencil->rgb = rgb & 0xFFFFFFu;
  pencil->stroke = stroke < 1 ? 1 : stroke;
  pencil->smoothing = smoothing;
  if (pencil->smoothing < EOG_EDITOR_PENCIL_SMOOTH_NONE)
    pencil->smoothing = EOG_EDITOR_PENCIL_SMOOTH_NONE;
  if (pencil->smoothing > EOG_EDITOR_PENCIL_SMOOTH_HIGH)
    pencil->smoothing = EOG_EDITOR_PENCIL_SMOOTH_HIGH;
  pencil->scale_x = 1.0;
  pencil->scale_y = 1.0;
  if (points != NULL && points->count > 0) {
    sample_bounds (points,
                   &pencil->sample_min_x,
                   &pencil->sample_min_y,
                   &pencil->sample_max_x,
                   &pencil->sample_max_y);
    pencil->origin_x = pencil->sample_min_x;
    pencil->origin_y = pencil->sample_min_y;
  }
}

void
eog_editor_pencil_clear (EogEditorPencil *pencil)
{
  if (pencil == NULL)
    return;
  if (pencil->points != NULL)
    pencil_debug ("pencil clear id=%u points=%p refs_before_unref=%d",
                  pencil->id,
                  (void *) pencil->points,
                  pencil->points->refs);
  eog_editor_pencil_points_unref (pencil->points);
  memset (pencil, 0, sizeof *pencil);
}

void
eog_editor_pencil_copy (EogEditorPencil *destination, const EogEditorPencil *source)
{
  if (destination == NULL)
    return;
  if (source == NULL) {
    memset (destination, 0, sizeof *destination);
    return;
  }
  *destination = *source;
  destination->points = eog_editor_pencil_points_ref (source->points);
}

void
eog_editor_pencil_assign (EogEditorPencil *destination, const EogEditorPencil *source)
{
  EogEditorPencilPoints *previous;

  if (destination == NULL || source == NULL)
    return;
  previous = destination->points;
  *destination = *source;
  destination->points = eog_editor_pencil_points_ref (source->points);
  eog_editor_pencil_points_unref (previous);
}

bool
eog_editor_pencil_is_drawable (const EogEditorPencil *pencil)
{
  return pencil != NULL &&
         pencil->points != NULL &&
         pencil->points->count > 0 &&
         pencil->stroke >= 1 &&
         finite_point (pencil->origin_x, pencil->origin_y) &&
         finite_point (pencil->scale_x, pencil->scale_y);
}

bool
eog_editor_pencil_is_dot (const EogEditorPencil *pencil)
{
  double sample_w;
  double sample_h;

  if (!eog_editor_pencil_is_drawable (pencil))
    return false;
  if (pencil->points->count == 1)
    return true;
  sample_w = (pencil->sample_max_x - pencil->sample_min_x) * fabs (pencil->scale_x);
  sample_h = (pencil->sample_max_y - pencil->sample_min_y) * fabs (pencil->scale_y);
  return sample_w < EOG_EDITOR_PENCIL_DOT_EPSILON && sample_h < EOG_EDITOR_PENCIL_DOT_EPSILON;
}

void
eog_editor_pencil_bounds (const EogEditorPencil *pencil,
                         double *x,
                         double *y,
                         double *width,
                         double *height)
{
  double min_x;
  double min_y;
  double max_x;
  double max_y;
  double sx;
  double sy;

  if (x != NULL)
    *x = 0.0;
  if (y != NULL)
    *y = 0.0;
  if (width != NULL)
    *width = 0.0;
  if (height != NULL)
    *height = 0.0;
  if (!eog_editor_pencil_is_drawable (pencil))
    return;

  if (eog_editor_pencil_is_dot (pencil)) {
    double radius = pencil->stroke * 0.5;
    double cx;
    double cy;
    map_point (pencil, pencil->points->xy[0], pencil->points->xy[1], &cx, &cy);
    min_x = cx - radius;
    min_y = cy - radius;
    max_x = cx + radius;
    max_y = cy + radius;
  } else {
    sx = fabs (pencil->scale_x);
    sy = fabs (pencil->scale_y);
    min_x = pencil->origin_x;
    min_y = pencil->origin_y;
    max_x = pencil->origin_x + (pencil->sample_max_x - pencil->sample_min_x) * sx;
    max_y = pencil->origin_y + (pencil->sample_max_y - pencil->sample_min_y) * sy;
    if (pencil->scale_x < 0.0) {
      double swap = min_x;
      min_x = max_x;
      max_x = swap;
    }
    if (pencil->scale_y < 0.0) {
      double swap = min_y;
      min_y = max_y;
      max_y = swap;
    }
  }
  if (x != NULL)
    *x = min_x;
  if (y != NULL)
    *y = min_y;
  if (width != NULL)
    *width = max_x - min_x;
  if (height != NULL)
    *height = max_y - min_y;
}

void
eog_editor_pencil_translate (EogEditorPencil *pencil,
                            double dx,
                            double dy,
                            double image_width,
                            double image_height)
{
  double x;
  double y;
  double width;
  double height;
  double max_x;
  double max_y;

  if (pencil == NULL)
    return;
  eog_editor_pencil_bounds (pencil, &x, &y, &width, &height);
  max_x = image_width - width;
  max_y = image_height - height;
  if (max_x < 0.0)
    max_x = 0.0;
  if (max_y < 0.0)
    max_y = 0.0;
  pencil->origin_x += dx;
  pencil->origin_y += dy;
  eog_editor_pencil_bounds (pencil, &x, &y, &width, &height);
  if (x < 0.0)
    pencil->origin_x -= x;
  if (y < 0.0)
    pencil->origin_y -= y;
  if (x > max_x)
    pencil->origin_x -= (x - max_x);
  if (y > max_y)
    pencil->origin_y -= (y - max_y);
  if (!finite_point (pencil->origin_x, pencil->origin_y)) {
    pencil->origin_x = 0.0;
    pencil->origin_y = 0.0;
  }
}

static void
apply_resized_box (const EogEditorPencil *origin,
                   const EogEditorRect *box,
                   EogEditorPencil *result)
{
  double sample_w = origin->sample_max_x - origin->sample_min_x;
  double sample_h = origin->sample_max_y - origin->sample_min_y;

  *result = *origin;
  result->origin_x = box->x;
  result->origin_y = box->y;
  if (sample_w < EOG_EDITOR_PENCIL_DOT_EPSILON)
    result->scale_x = 1.0;
  else
    result->scale_x = box->width / sample_w;
  if (sample_h < EOG_EDITOR_PENCIL_DOT_EPSILON)
    result->scale_y = 1.0;
  else
    result->scale_y = box->height / sample_h;
  if (!finite_point (result->scale_x, result->scale_y)) {
    result->scale_x = 1.0;
    result->scale_y = 1.0;
  }
}

void
eog_editor_pencil_resize (const EogEditorPencil *origin,
                         EogEditorRectHit handle,
                         double dx,
                         double dy,
                         bool proportional,
                         double image_width,
                         double image_height,
                         EogEditorPencil *result)
{
  EogEditorRect box;
  EogEditorRect resized;
  double sample_w;
  double sample_h;
  bool use_proportional;

  if (result == NULL)
    return;
  if (origin == NULL || eog_editor_pencil_is_dot (origin)) {
    if (origin != NULL)
      *result = *origin;
    else
      memset (result, 0, sizeof *result);
    return;
  }

  eog_editor_pencil_bounds (origin, &box.x, &box.y, &box.width, &box.height);
  sample_w = origin->sample_max_x - origin->sample_min_x;
  sample_h = origin->sample_max_y - origin->sample_min_y;
  use_proportional = proportional &&
                     sample_w >= EOG_EDITOR_PENCIL_DOT_EPSILON &&
                     sample_h >= EOG_EDITOR_PENCIL_DOT_EPSILON &&
                     box.width >= EOG_EDITOR_PENCIL_DOT_EPSILON &&
                     box.height >= EOG_EDITOR_PENCIL_DOT_EPSILON;
  box.id = 0;
  box.border_rgb = 0;
  box.fill_rgb = 0;
  box.stroke = 1;
  box.mode = 0;
  box.radius = 0.0;
  eog_editor_rect_resize (&box, handle, dx, dy, use_proportional,
                          image_width, image_height, &resized);
  if (sample_w < EOG_EDITOR_PENCIL_DOT_EPSILON) {
    resized.x = box.x;
    resized.width = box.width > EOG_EDITOR_RECT_MIN_SIZE ? box.width : EOG_EDITOR_RECT_MIN_SIZE;
  }
  if (sample_h < EOG_EDITOR_PENCIL_DOT_EPSILON) {
    resized.y = box.y;
    resized.height = box.height > EOG_EDITOR_RECT_MIN_SIZE ? box.height : EOG_EDITOR_RECT_MIN_SIZE;
  }
  apply_resized_box (origin, &resized, result);
}

static double
turn_degrees (double ax, double ay, double bx, double by, double cx, double cy)
{
  double abx = bx - ax;
  double aby = by - ay;
  double bcx = cx - bx;
  double bcy = cy - by;
  double ab = sqrt (abx * abx + aby * aby);
  double bc = sqrt (bcx * bcx + bcy * bcy);
  double dot;
  double cross;
  double angle;

  if (ab < 1e-9 || bc < 1e-9)
    return 0.0;
  abx /= ab;
  aby /= ab;
  bcx /= bc;
  bcy /= bc;
  dot = abx * bcx + aby * bcy;
  if (dot > 1.0)
    dot = 1.0;
  if (dot < -1.0)
    dot = -1.0;
  cross = abx * bcy - aby * bcx;
  angle = acos (dot) * 180.0 / EOG_EDITOR_PENCIL_PI;
  if (cross < 0.0)
    angle = -angle;
  return fabs (angle);
}

static void
smoothing_params (int smoothing, double *spacing, double *corner, double *tension)
{
  switch (smoothing) {
  case EOG_EDITOR_PENCIL_SMOOTH_LOW:
    *spacing = 0.75;
    *corner = 45.0;
    *tension = 0.12;
    break;
  case EOG_EDITOR_PENCIL_SMOOTH_MEDIUM:
    *spacing = 1.75;
    *corner = 65.0;
    *tension = 0.16;
    break;
  case EOG_EDITOR_PENCIL_SMOOTH_HIGH:
    *spacing = 3.5;
    *corner = 90.0;
    *tension = 0.20;
    break;
  default:
    *spacing = 0.0;
    *corner = 180.0;
    *tension = 0.0;
    break;
  }
}

static int
filter_subpath (const double *xy,
                int start,
                int end,
                double spacing,
                double corner,
                int *keep,
                int keep_capacity)
{
  int count = 0;
  int index;
  int last = start;

  if (end - start < 1 || keep == NULL || keep_capacity < 1)
    return 0;
  keep[count++] = start;
  for (index = start + 1; index < end - 1; index++) {
    double dist = distance (xy[last * 2], xy[last * 2 + 1], xy[index * 2], xy[index * 2 + 1]);
    double turn = turn_degrees (xy[last * 2], xy[last * 2 + 1],
                                xy[index * 2], xy[index * 2 + 1],
                                xy[(index + 1) * 2], xy[(index + 1) * 2 + 1]);
    if (dist >= spacing || turn >= corner) {
      if (count < keep_capacity)
        keep[count++] = index;
      last = index;
    }
  }
  if (end - start > 1) {
    if (count < keep_capacity)
      keep[count++] = end - 1;
  }
  return count;
}

static void
catmull_segment (cairo_t *cr,
                 double p0x, double p0y,
                 double p1x, double p1y,
                 double p2x, double p2y,
                 double p3x, double p3y,
                 double tension)
{
  double c1x = p1x + (p2x - p0x) * tension / 6.0;
  double c1y = p1y + (p2y - p0y) * tension / 6.0;
  double c2x = p2x - (p3x - p1x) * tension / 6.0;
  double c2y = p2y - (p3y - p1y) * tension / 6.0;

  cairo_curve_to (cr, c1x, c1y, c2x, c2y, p2x, p2y);
}

static void
emit_subpath (cairo_t *cr,
              const EogEditorPencil *pencil,
              int start,
              int end)
{
  const EogEditorPencilPoints *points = pencil->points;
  double spacing;
  double corner;
  double tension;
  int *keep;
  int keep_count;
  int index;
  double x;
  double y;

  if (end <= start)
    return;
  map_point (pencil, points->xy[start * 2], points->xy[start * 2 + 1], &x, &y);
  cairo_move_to (cr, x, y);
  if (end - start == 1)
    return;

  smoothing_params (pencil->smoothing, &spacing, &corner, &tension);
  if (pencil->smoothing == EOG_EDITOR_PENCIL_SMOOTH_NONE || spacing <= 0.0) {
    for (index = start + 1; index < end; index++) {
      map_point (pencil, points->xy[index * 2], points->xy[index * 2 + 1], &x, &y);
      cairo_line_to (cr, x, y);
    }
    return;
  }

  keep = malloc ((size_t) (end - start) * sizeof (int));
  if (keep == NULL) {
    for (index = start + 1; index < end; index++) {
      map_point (pencil, points->xy[index * 2], points->xy[index * 2 + 1], &x, &y);
      cairo_line_to (cr, x, y);
    }
    return;
  }
  keep_count = filter_subpath (points->xy, start, end, spacing, corner, keep, end - start);
  if (keep_count < 2) {
    free (keep);
    return;
  }
  if (keep_count == 2 || tension <= 0.0) {
    for (index = 1; index < keep_count; index++) {
      int point = keep[index];
      map_point (pencil, points->xy[point * 2], points->xy[point * 2 + 1], &x, &y);
      cairo_line_to (cr, x, y);
    }
    free (keep);
    return;
  }

  for (index = 0; index < keep_count - 1; index++) {
    int i0 = keep[index > 0 ? index - 1 : 0];
    int i1 = keep[index];
    int i2 = keep[index + 1];
    int i3 = keep[index + 2 < keep_count ? index + 2 : keep_count - 1];
    double p0x, p0y, p1x, p1y, p2x, p2y, p3x, p3y;

    map_point (pencil, points->xy[i0 * 2], points->xy[i0 * 2 + 1], &p0x, &p0y);
    map_point (pencil, points->xy[i1 * 2], points->xy[i1 * 2 + 1], &p1x, &p1y);
    map_point (pencil, points->xy[i2 * 2], points->xy[i2 * 2 + 1], &p2x, &p2y);
    map_point (pencil, points->xy[i3 * 2], points->xy[i3 * 2 + 1], &p3x, &p3y);
    catmull_segment (cr, p0x, p0y, p1x, p1y, p2x, p2y, p3x, p3y, tension);
  }
  free (keep);
}

void
eog_editor_pencil_build_path (cairo_t *cr, const EogEditorPencil *pencil)
{
  const EogEditorPencilPoints *points;
  int subpath;

  if (cr == NULL || !eog_editor_pencil_is_drawable (pencil))
    return;
  points = pencil->points;
  if (eog_editor_pencil_is_dot (pencil)) {
    double cx;
    double cy;
    map_point (pencil, points->xy[0], points->xy[1], &cx, &cy);
    cairo_new_sub_path (cr);
    cairo_arc (cr, cx, cy, pencil->stroke * 0.5, 0.0, EOG_EDITOR_PENCIL_PI * 2.0);
    return;
  }
  for (subpath = 0; subpath < points->subpath_count; subpath++) {
    int start = points->breaks[subpath];
    int end = subpath + 1 < points->subpath_count ? points->breaks[subpath + 1] : points->count;
    emit_subpath (cr, pencil, start, end);
  }
}

void
eog_editor_pencil_paint (cairo_t *cr, const EogEditorPencil *pencil, double display_width)
{
  if (cr == NULL || !eog_editor_pencil_is_drawable (pencil) || display_width <= 0.0)
    return;
  cairo_save (cr);
  cairo_set_source_rgba (cr,
                         ((pencil->rgb >> 16) & 255) / 255.0,
                         ((pencil->rgb >> 8) & 255) / 255.0,
                         (pencil->rgb & 255) / 255.0,
                         1.0);
  cairo_set_antialias (cr, CAIRO_ANTIALIAS_DEFAULT);
  if (eog_editor_pencil_is_dot (pencil)) {
    double cx;
    double cy;
    map_point (pencil, pencil->points->xy[0], pencil->points->xy[1], &cx, &cy);
    cairo_arc (cr, cx, cy, display_width * 0.5, 0.0, EOG_EDITOR_PENCIL_PI * 2.0);
    cairo_fill (cr);
  } else {
    cairo_set_line_width (cr, display_width);
    cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
    eog_editor_pencil_build_path (cr, pencil);
    cairo_stroke (cr);
  }
  cairo_restore (cr);
}

static double
point_segment_distance (double px, double py, double x1, double y1, double x2, double y2)
{
  double dx = x2 - x1;
  double dy = y2 - y1;
  double length2 = dx * dx + dy * dy;
  double t;
  double proj_x;
  double proj_y;

  if (length2 < 1e-12)
    return distance (px, py, x1, y1);
  t = ((px - x1) * dx + (py - y1) * dy) / length2;
  if (t < 0.0)
    t = 0.0;
  if (t > 1.0)
    t = 1.0;
  proj_x = x1 + t * dx;
  proj_y = y1 + t * dy;
  return distance (px, py, proj_x, proj_y);
}

static bool
flatten_hits (const EogEditorPencil *pencil,
              double image_x,
              double image_y,
              double radius)
{
  cairo_surface_t *surface;
  cairo_t *cr;
  cairo_path_t *path;
  int index;
  double last_x = 0.0;
  double last_y = 0.0;
  bool have_point = false;

  surface = cairo_image_surface_create (CAIRO_FORMAT_A8, 1, 1);
  if (cairo_surface_status (surface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy (surface);
    return false;
  }
  cr = cairo_create (surface);
  eog_editor_pencil_build_path (cr, pencil);
  path = cairo_copy_path_flat (cr);
  for (index = 0; index < path->num_data; index += path->data[index].header.length) {
    cairo_path_data_t *data = &path->data[index];
    if (data->header.type == CAIRO_PATH_MOVE_TO) {
      last_x = data[1].point.x;
      last_y = data[1].point.y;
      have_point = true;
      if (distance (image_x, image_y, last_x, last_y) <= radius) {
        cairo_path_destroy (path);
        cairo_destroy (cr);
        cairo_surface_destroy (surface);
        return true;
      }
    } else if (data->header.type == CAIRO_PATH_LINE_TO && have_point) {
      double next_x = data[1].point.x;
      double next_y = data[1].point.y;
      if (point_segment_distance (image_x, image_y, last_x, last_y, next_x, next_y) <= radius) {
        cairo_path_destroy (path);
        cairo_destroy (cr);
        cairo_surface_destroy (surface);
        return true;
      }
      last_x = next_x;
      last_y = next_y;
    }
  }
  cairo_path_destroy (path);
  cairo_destroy (cr);
  cairo_surface_destroy (surface);
  return false;
}

bool
eog_editor_pencil_contains (const EogEditorPencil *pencil,
                           double image_x,
                           double image_y,
                           double tolerance)
{
  double x;
  double y;
  double width;
  double height;
  double pad;
  double radius;

  if (!eog_editor_pencil_is_drawable (pencil) || !finite_point (image_x, image_y))
    return false;
  eog_editor_pencil_bounds (pencil, &x, &y, &width, &height);
  pad = pencil->stroke * 0.5 + (tolerance > 0.0 ? tolerance : 0.0);
  if (image_x < x - pad || image_y < y - pad ||
      image_x > x + width + pad || image_y > y + height + pad)
    return false;
  radius = pencil->stroke * 0.5 + (tolerance > 0.0 ? tolerance : 0.0);
  if (eog_editor_pencil_is_dot (pencil)) {
    double cx;
    double cy;
    map_point (pencil, pencil->points->xy[0], pencil->points->xy[1], &cx, &cy);
    return distance (image_x, image_y, cx, cy) <= radius;
  }
  return flatten_hits (pencil, image_x, image_y, radius);
}

int
eog_editor_pencil_smoothing_from_text (const char *text)
{
  if (text == NULL)
    return EOG_EDITOR_PENCIL_SMOOTH_LOW;
  if (strcmp (text, "none") == 0)
    return EOG_EDITOR_PENCIL_SMOOTH_NONE;
  if (strcmp (text, "medium") == 0)
    return EOG_EDITOR_PENCIL_SMOOTH_MEDIUM;
  if (strcmp (text, "high") == 0)
    return EOG_EDITOR_PENCIL_SMOOTH_HIGH;
  return EOG_EDITOR_PENCIL_SMOOTH_LOW;
}

const char *
eog_editor_pencil_smoothing_text (int smoothing)
{
  switch (smoothing) {
  case EOG_EDITOR_PENCIL_SMOOTH_NONE:
    return "none";
  case EOG_EDITOR_PENCIL_SMOOTH_MEDIUM:
    return "medium";
  case EOG_EDITOR_PENCIL_SMOOTH_HIGH:
    return "high";
  default:
    return "low";
  }
}
