#include "eog-crop-geometry.h"

#include <math.h>
#include <stddef.h>

static int
clamp_int (int value, int low, int high)
{
  if (high < low)
    return low;
  if (value < low)
    return low;
  if (value > high)
    return high;
  return value;
}

static int
round_half_up (double value)
{
  return (int) floor (value + 0.5);
}

static int
clamp_pixel (double coord, int limit)
{
  int pixel;

  if (limit <= 0)
    return 0;

  pixel = (int) floor (coord);
  if (pixel < 0)
    return 0;
  if (pixel >= limit)
    return limit - 1;
  return pixel;
}

bool
eog_crop_rect_is_valid (const EogCropRect *rect, int image_width, int image_height)
{
  if (rect == NULL || image_width < 1 || image_height < 1)
    return false;
  if (rect->x < 0 || rect->y < 0 || rect->width < 1 || rect->height < 1)
    return false;
  if (rect->x > image_width - rect->width)
    return false;
  if (rect->y > image_height - rect->height)
    return false;
  return true;
}

EogCropRect
eog_crop_rect_from_drag (double anchor_x,
                         double anchor_y,
                         double current_x,
                         double current_y,
                         int image_width,
                         int image_height)
{
  EogCropRect rect = { 0, 0, 0, 0 };
  int x0, y0, x1, y1;
  int left, top, right, bottom;

  if (image_width < 1 || image_height < 1)
    return rect;

  x0 = clamp_pixel (anchor_x, image_width);
  y0 = clamp_pixel (anchor_y, image_height);
  x1 = clamp_pixel (current_x, image_width);
  y1 = clamp_pixel (current_y, image_height);

  left = x0 < x1 ? x0 : x1;
  top = y0 < y1 ? y0 : y1;
  right = (x0 > x1 ? x0 : x1) + 1;
  bottom = (y0 > y1 ? y0 : y1) + 1;

  rect.x = left;
  rect.y = top;
  rect.width = right - left;
  rect.height = bottom - top;
  return rect;
}

EogCropRect
eog_crop_rect_move (const EogCropRect *origin,
                    double pointer_x,
                    double pointer_y,
                    double anchor_x,
                    double anchor_y,
                    int image_width,
                    int image_height)
{
  EogCropRect rect;
  int max_x, max_y;

  rect = *origin;
  if (!eog_crop_rect_is_valid (origin, image_width, image_height))
    return rect;

  max_x = image_width - origin->width;
  max_y = image_height - origin->height;
  rect.x = clamp_int (round_half_up (origin->x + (pointer_x - anchor_x)), 0, max_x);
  rect.y = clamp_int (round_half_up (origin->y + (pointer_y - anchor_y)), 0, max_y);
  rect.width = origin->width;
  rect.height = origin->height;
  return rect;
}

static void
resize_horizontal (const EogCropRect *origin,
                   double delta,
                   bool move_left,
                   int image_width,
                   int *x,
                   int *width)
{
  int left = origin->x;
  int right = origin->x + origin->width;

  if (move_left) {
    int next = clamp_int (round_half_up (left + delta), 0, right - 1);
    *x = next;
    *width = right - next;
    return;
  }

  *x = left;
  *width = clamp_int (round_half_up (right + delta), left + 1, image_width) - left;
}

static void
resize_vertical (const EogCropRect *origin,
                 double delta,
                 bool move_top,
                 int image_height,
                 int *y,
                 int *height)
{
  int top = origin->y;
  int bottom = origin->y + origin->height;

  if (move_top) {
    int next = clamp_int (round_half_up (top + delta), 0, bottom - 1);
    *y = next;
    *height = bottom - next;
    return;
  }

  *y = top;
  *height = clamp_int (round_half_up (bottom + delta), top + 1, image_height) - top;
}

EogCropRect
eog_crop_rect_resize (const EogCropRect *origin,
                      EogCropHit handle,
                      double pointer_x,
                      double pointer_y,
                      double anchor_x,
                      double anchor_y,
                      int image_width,
                      int image_height)
{
  EogCropRect rect;
  double dx, dy;
  bool move_left = false;
  bool move_right = false;
  bool move_top = false;
  bool move_bottom = false;

  rect = *origin;
  if (!eog_crop_rect_is_valid (origin, image_width, image_height))
    return rect;

  dx = pointer_x - anchor_x;
  dy = pointer_y - anchor_y;

  switch (handle) {
    case EOG_CROP_HIT_N:
      move_top = true;
      break;
    case EOG_CROP_HIT_S:
      move_bottom = true;
      break;
    case EOG_CROP_HIT_E:
      move_right = true;
      break;
    case EOG_CROP_HIT_W:
      move_left = true;
      break;
    case EOG_CROP_HIT_NW:
      move_top = true;
      move_left = true;
      break;
    case EOG_CROP_HIT_NE:
      move_top = true;
      move_right = true;
      break;
    case EOG_CROP_HIT_SE:
      move_bottom = true;
      move_right = true;
      break;
    case EOG_CROP_HIT_SW:
      move_bottom = true;
      move_left = true;
      break;
    default:
      return rect;
  }

  if (move_left || move_right)
    resize_horizontal (origin, dx, move_left, image_width, &rect.x, &rect.width);
  if (move_top || move_bottom)
    resize_vertical (origin, dy, move_top, image_height, &rect.y, &rect.height);

  return rect;
}

EogCropRect
eog_crop_rect_nudge (const EogCropRect *origin,
                     int dx,
                     int dy,
                     int image_width,
                     int image_height)
{
  EogCropRect rect;

  rect = *origin;
  if (!eog_crop_rect_is_valid (origin, image_width, image_height))
    return rect;

  rect.x = clamp_int (origin->x + dx, 0, image_width - origin->width);
  rect.y = clamp_int (origin->y + dy, 0, image_height - origin->height);
  return rect;
}

bool
eog_crop_rect_entire_image (int image_width, int image_height, EogCropRect *rect)
{
  if (rect == NULL || image_width < 1 || image_height < 1)
    return false;

  rect->x = 0;
  rect->y = 0;
  rect->width = image_width;
  rect->height = image_height;
  return true;
}

static double
pull_inside (double center, double viewport, bool *on_screen)
{
  double half = EOG_CROP_HANDLE_SIZE * 0.5;

  if (center < -EOG_CROP_HANDLE_HIT || center > viewport + EOG_CROP_HANDLE_HIT) {
    *on_screen = false;
    return center;
  }

  *on_screen = true;
  if (viewport <= EOG_CROP_HANDLE_SIZE)
    return viewport * 0.5;
  if (center < half)
    return half;
  if (center > viewport - half)
    return viewport - half;
  return center;
}

static void
place_handle (double cx, double cy, double viewport_w, double viewport_h, EogCropHandleMark *mark)
{
  bool on_x, on_y;

  mark->x = pull_inside (cx, viewport_w, &on_x);
  mark->y = pull_inside (cy, viewport_h, &on_y);
  mark->visible = on_x && on_y;
}

void
eog_crop_handles (double sel_x,
                  double sel_y,
                  double sel_w,
                  double sel_h,
                  double viewport_w,
                  double viewport_h,
                  EogCropHandles *handles)
{
  double right = sel_x + sel_w;
  double bottom = sel_y + sel_h;
  double mid_x = sel_x + sel_w * 0.5;
  double mid_y = sel_y + sel_h * 0.5;

  place_handle (sel_x, sel_y, viewport_w, viewport_h, &handles->nw);
  place_handle (mid_x, sel_y, viewport_w, viewport_h, &handles->n);
  place_handle (right, sel_y, viewport_w, viewport_h, &handles->ne);
  place_handle (right, mid_y, viewport_w, viewport_h, &handles->e);
  place_handle (right, bottom, viewport_w, viewport_h, &handles->se);
  place_handle (mid_x, bottom, viewport_w, viewport_h, &handles->s);
  place_handle (sel_x, bottom, viewport_w, viewport_h, &handles->sw);
  place_handle (sel_x, mid_y, viewport_w, viewport_h, &handles->w);

  /* Edge handles sit between the corners. Hide them when the side is too
   * short for three 8px squares to remain distinct. */
  handles->show_n = handles->show_s = sel_w >= EOG_CROP_HANDLE_SIZE * 3.0;
  handles->show_e = handles->show_w = sel_h >= EOG_CROP_HANDLE_SIZE * 3.0;
}

static EogCropHit
nearest_visible (double x,
                 double y,
                 const EogCropHandleMark *marks,
                 const EogCropHit *ids,
                 const bool *enabled,
                 int count)
{
  int index;
  int best = -1;
  double best_distance = 0.0;
  double half = EOG_CROP_HANDLE_HIT * 0.5;

  for (index = 0; index < count; index++) {
    double dx, dy, distance;

    if (enabled != NULL && !enabled[index])
      continue;
    if (!marks[index].visible)
      continue;
    if (x < marks[index].x - half || x >= marks[index].x + half)
      continue;
    if (y < marks[index].y - half || y >= marks[index].y + half)
      continue;

    dx = x - marks[index].x;
    dy = y - marks[index].y;
    distance = dx * dx + dy * dy;
    if (best < 0 || distance < best_distance) {
      best = index;
      best_distance = distance;
    }
  }

  if (best < 0)
    return EOG_CROP_HIT_NONE;
  return ids[best];
}

static bool
closer_edge (double distance, EogCropHit hit, double *best_distance, EogCropHit *best_hit)
{
  if (distance > EOG_CROP_EDGE_SLACK)
    return false;
  if (*best_hit != EOG_CROP_HIT_NONE && distance >= *best_distance)
    return false;
  *best_distance = distance;
  *best_hit = hit;
  return true;
}

EogCropHit
eog_crop_hit_test (double x,
                   double y,
                   double viewport_w,
                   double viewport_h,
                   bool on_image,
                   bool has_selection,
                   double sel_x,
                   double sel_y,
                   double sel_w,
                   double sel_h)
{
  EogCropHandles handles;
  EogCropHandleMark corners[4];
  EogCropHandleMark edges[4];
  EogCropHit corner_ids[4] = {
    EOG_CROP_HIT_NW, EOG_CROP_HIT_NE, EOG_CROP_HIT_SE, EOG_CROP_HIT_SW
  };
  EogCropHit edge_ids[4] = {
    EOG_CROP_HIT_N, EOG_CROP_HIT_E, EOG_CROP_HIT_S, EOG_CROP_HIT_W
  };
  bool edge_enabled[4];
  EogCropHit hit;
  EogCropHit edge_hit = EOG_CROP_HIT_NONE;
  double edge_distance = 0.0;
  double right, bottom;
  bool inside;

  if (!has_selection || sel_w <= 0.0 || sel_h <= 0.0)
    return on_image ? EOG_CROP_HIT_IMAGE : EOG_CROP_HIT_NONE;

  eog_crop_handles (sel_x, sel_y, sel_w, sel_h, viewport_w, viewport_h, &handles);
  corners[0] = handles.nw;
  corners[1] = handles.ne;
  corners[2] = handles.se;
  corners[3] = handles.sw;
  hit = nearest_visible (x, y, corners, corner_ids, NULL, 4);
  if (hit != EOG_CROP_HIT_NONE)
    return hit;

  edges[0] = handles.n;
  edges[1] = handles.e;
  edges[2] = handles.s;
  edges[3] = handles.w;
  edge_enabled[0] = handles.show_n;
  edge_enabled[1] = handles.show_e;
  edge_enabled[2] = handles.show_s;
  edge_enabled[3] = handles.show_w;
  hit = nearest_visible (x, y, edges, edge_ids, edge_enabled, 4);
  if (hit != EOG_CROP_HIT_NONE)
    return hit;

  right = sel_x + sel_w;
  bottom = sel_y + sel_h;
  if (x >= sel_x && x < right) {
    closer_edge (fabs (y - sel_y), EOG_CROP_HIT_N, &edge_distance, &edge_hit);
    closer_edge (fabs (y - bottom), EOG_CROP_HIT_S, &edge_distance, &edge_hit);
  }
  if (y >= sel_y && y < bottom) {
    closer_edge (fabs (x - sel_x), EOG_CROP_HIT_W, &edge_distance, &edge_hit);
    closer_edge (fabs (x - right), EOG_CROP_HIT_E, &edge_distance, &edge_hit);
  }
  if (edge_hit != EOG_CROP_HIT_NONE)
    return edge_hit;

  inside = x >= sel_x && x < right && y >= sel_y && y < bottom;
  if (inside &&
      x >= sel_x + EOG_CROP_EDGE_SLACK && x < right - EOG_CROP_EDGE_SLACK &&
      y >= sel_y + EOG_CROP_EDGE_SLACK && y < bottom - EOG_CROP_EDGE_SLACK)
    return EOG_CROP_HIT_INTERIOR;

  if (inside) {
    hit = nearest_visible (x, y, corners, corner_ids, NULL, 4);
    return hit == EOG_CROP_HIT_NONE ? EOG_CROP_HIT_INTERIOR : hit;
  }

  return on_image ? EOG_CROP_HIT_IMAGE : EOG_CROP_HIT_NONE;
}

bool
eog_crop_phase_is_dragging (EogCropPhase phase)
{
  return phase == EOG_CROP_PHASE_SELECTING ||
         phase == EOG_CROP_PHASE_MOVING ||
         phase == EOG_CROP_PHASE_RESIZING;
}

void
eog_crop_session_enter (EogCropSession *session)
{
  EogCropSession cleared = { 0 };

  *session = cleared;
  session->phase = EOG_CROP_PHASE_READY;
}

void
eog_crop_session_leave (EogCropSession *session)
{
  EogCropSession cleared = { 0 };

  *session = cleared;
  session->phase = EOG_CROP_PHASE_INACTIVE;
}

static void
remember_previous (EogCropSession *session)
{
  session->had_previous = session->has_selection;
  session->previous = session->selection;
  session->origin = session->selection;
  session->meaningful = false;
}

void
eog_crop_session_begin_create (EogCropSession *session, double image_x, double image_y)
{
  remember_previous (session);
  session->phase = EOG_CROP_PHASE_SELECTING;
  session->handle = EOG_CROP_HIT_IMAGE;
  session->anchor_x = image_x;
  session->anchor_y = image_y;
}

void
eog_crop_session_begin_move (EogCropSession *session, double image_x, double image_y)
{
  if (!session->has_selection)
    return;

  remember_previous (session);
  session->phase = EOG_CROP_PHASE_MOVING;
  session->handle = EOG_CROP_HIT_INTERIOR;
  session->anchor_x = image_x;
  session->anchor_y = image_y;
  session->meaningful = true;
}

void
eog_crop_session_begin_resize (EogCropSession *session,
                               EogCropHit handle,
                               double image_x,
                               double image_y)
{
  if (!session->has_selection)
    return;

  remember_previous (session);
  session->phase = EOG_CROP_PHASE_RESIZING;
  session->handle = handle;
  session->anchor_x = image_x;
  session->anchor_y = image_y;
  session->meaningful = true;
}

void
eog_crop_session_update (EogCropSession *session,
                         double image_x,
                         double image_y,
                         bool passed_click_slop,
                         int image_width,
                         int image_height)
{
  EogCropRect next;

  switch (session->phase) {
    case EOG_CROP_PHASE_SELECTING:
      next = eog_crop_rect_from_drag (session->anchor_x,
                                      session->anchor_y,
                                      image_x,
                                      image_y,
                                      image_width,
                                      image_height);
      if (session->meaningful || passed_click_slop || next.width > 1 || next.height > 1) {
        session->meaningful = true;
        session->has_selection = true;
        session->selection = next;
      }
      break;
    case EOG_CROP_PHASE_MOVING:
      session->selection = eog_crop_rect_move (&session->origin,
                                               image_x,
                                               image_y,
                                               session->anchor_x,
                                               session->anchor_y,
                                               image_width,
                                               image_height);
      break;
    case EOG_CROP_PHASE_RESIZING:
      session->selection = eog_crop_rect_resize (&session->origin,
                                                 session->handle,
                                                 image_x,
                                                 image_y,
                                                 session->anchor_x,
                                                 session->anchor_y,
                                                 image_width,
                                                 image_height);
      break;
    default:
      break;
  }
}

void
eog_crop_session_finish (EogCropSession *session)
{
  if (session->phase == EOG_CROP_PHASE_SELECTING && !session->meaningful) {
    session->has_selection = session->had_previous;
    session->selection = session->previous;
  }

  if (eog_crop_phase_is_dragging (session->phase))
    session->phase = session->has_selection ? EOG_CROP_PHASE_SELECTED : EOG_CROP_PHASE_READY;

  session->meaningful = false;
}

bool
eog_crop_session_nudge (EogCropSession *session,
                        int dx,
                        int dy,
                        int image_width,
                        int image_height)
{
  if (session->phase != EOG_CROP_PHASE_SELECTED || !session->has_selection)
    return false;

  session->selection = eog_crop_rect_nudge (&session->selection, dx, dy, image_width, image_height);
  return true;
}

bool
eog_crop_session_select_all (EogCropSession *session, int image_width, int image_height)
{
  EogCropRect entire;

  if (!eog_crop_rect_entire_image (image_width, image_height, &entire))
    return false;

  session->has_selection = true;
  session->selection = entire;
  session->origin = entire;
  session->phase = EOG_CROP_PHASE_SELECTED;
  session->meaningful = false;
  session->handle = EOG_CROP_HIT_NONE;
  return true;
}
