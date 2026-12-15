#include "eog-crop-edit.h"

#include <math.h>
#include <stdlib.h>

#define EOG_CROP_ZOOM_MIN 0.02
#define EOG_CROP_ZOOM_MAX 64.0

static int
scaled_length (int image_length, double zoom)
{
  if (image_length <= 0 || zoom <= 0.0)
    return 0;
  return (int) floor ((double) image_length * zoom + 0.5);
}

static double
clamp_zoom (double zoom)
{
  if (zoom < EOG_CROP_ZOOM_MIN)
    return EOG_CROP_ZOOM_MIN;
  if (zoom > EOG_CROP_ZOOM_MAX)
    return EOG_CROP_ZOOM_MAX;
  return zoom;
}

void
eog_crop_edit_init (EogCropEdit *edit, int original_width, int original_height)
{
  EogCropRect full;

  eog_crop_edit_clear (edit);
  if (original_width < 1 || original_height < 1)
    return;

  edit->history = malloc (sizeof (EogCropRect));
  if (edit->history == NULL)
    return;

  full.x = 0;
  full.y = 0;
  full.width = original_width;
  full.height = original_height;
  edit->history[0] = full;
  edit->length = 1;
  edit->capacity = 1;
  edit->position = 0;
  edit->original_width = original_width;
  edit->original_height = original_height;
  edit->fit_mode = false;
  edit->zoom = 1.0;
  edit->h_scroll = 0.0;
  edit->v_scroll = 0.0;
}

void
eog_crop_edit_clear (EogCropEdit *edit)
{
  free (edit->history);
  edit->history = NULL;
  edit->length = 0;
  edit->capacity = 0;
  edit->position = 0;
  edit->original_width = 0;
  edit->original_height = 0;
  edit->fit_mode = false;
  edit->zoom = 1.0;
  edit->h_scroll = 0.0;
  edit->v_scroll = 0.0;
}

EogCropRect
eog_crop_edit_working (const EogCropEdit *edit)
{
  EogCropRect empty = { 0, 0, 0, 0 };

  if (edit->history == NULL || edit->position < 0 || edit->position >= edit->length)
    return empty;
  return edit->history[edit->position];
}

bool
eog_crop_edit_is_modified (const EogCropEdit *edit)
{
  return edit->position > 0;
}

bool
eog_crop_edit_can_undo (const EogCropEdit *edit)
{
  return edit->position > 0;
}

bool
eog_crop_edit_can_redo (const EogCropEdit *edit)
{
  return edit->position + 1 < edit->length;
}

bool
eog_crop_edit_selection_is_entire (const EogCropEdit *edit, const EogCropRect *local)
{
  EogCropRect working = eog_crop_edit_working (edit);

  return local != NULL &&
         local->x == 0 &&
         local->y == 0 &&
         local->width == working.width &&
         local->height == working.height;
}

static bool
append_history (EogCropEdit *edit, EogCropRect absolute)
{
  EogCropRect *grown;

  if (edit->length == edit->capacity) {
    int next_capacity = edit->capacity < 1 ? 4 : edit->capacity * 2;
    grown = realloc (edit->history, (size_t) next_capacity * sizeof (EogCropRect));
    if (grown == NULL)
      return false;
    edit->history = grown;
    edit->capacity = next_capacity;
  }

  edit->history[edit->length] = absolute;
  edit->length++;
  return true;
}

bool
eog_crop_edit_to_original (const EogCropEdit *edit,
                           const EogCropRect *local,
                           EogCropRect *absolute)
{
  EogCropRect working = eog_crop_edit_working (edit);

  if (absolute == NULL || !eog_crop_rect_is_valid (local, working.width, working.height))
    return false;

  absolute->x = working.x + local->x;
  absolute->y = working.y + local->y;
  absolute->width = local->width;
  absolute->height = local->height;
  return eog_crop_rect_is_valid (absolute, edit->original_width, edit->original_height);
}

bool
eog_crop_edit_apply (EogCropEdit *edit, const EogCropRect *local)
{
  EogCropRect absolute;

  if (eog_crop_edit_selection_is_entire (edit, local))
    return false;
  if (!eog_crop_edit_to_original (edit, local, &absolute))
    return false;

  edit->length = edit->position + 1;
  if (!append_history (edit, absolute))
    return false;

  edit->position = edit->length - 1;
  edit->fit_mode = true;
  edit->h_scroll = 0.0;
  edit->v_scroll = 0.0;
  return true;
}

bool
eog_crop_edit_undo (EogCropEdit *edit)
{
  if (!eog_crop_edit_can_undo (edit))
    return false;

  edit->position--;
  edit->fit_mode = true;
  edit->h_scroll = 0.0;
  edit->v_scroll = 0.0;
  return true;
}

void
eog_crop_edit_discard_redo (EogCropEdit *edit)
{
  if (edit == NULL || edit->history == NULL)
    return;
  if (edit->position + 1 < edit->length)
    edit->length = edit->position + 1;
}

bool
eog_crop_edit_redo (EogCropEdit *edit)
{
  if (!eog_crop_edit_can_redo (edit))
    return false;

  edit->position++;
  edit->fit_mode = true;
  edit->h_scroll = 0.0;
  edit->v_scroll = 0.0;
  return true;
}

double
eog_crop_fit_zoom (int image_width,
                   int image_height,
                   int viewport_width,
                   int viewport_height)
{
  double zoom;
  double limit_x;
  double limit_y;
  int guard;

  if (image_width < 1 || image_height < 1 || viewport_width < 1 || viewport_height < 1)
    return 1.0;

  zoom = (double) viewport_width / (double) image_width;
  limit_y = (double) viewport_height / (double) image_height;
  if (limit_y < zoom)
    zoom = limit_y;

  /* floor(pixels * zoom + 0.5) can round one pixel past the viewport. */
  for (guard = 0; guard < 8; guard++) {
    if (scaled_length (image_width, zoom) <= viewport_width &&
        scaled_length (image_height, zoom) <= viewport_height)
      break;
    limit_x = (viewport_width - 0.5) / (double) image_width;
    limit_y = (viewport_height - 0.5) / (double) image_height;
    zoom = limit_x < limit_y ? limit_x : limit_y;
  }

  if (zoom < EOG_CROP_ZOOM_MIN)
    return EOG_CROP_ZOOM_MIN;
  return zoom;
}

static void
clamp_scroll (EogCropEdit *edit, int viewport_width, int viewport_height)
{
  EogCropRect working = eog_crop_edit_working (edit);
  int scaled_w = scaled_length (working.width, edit->zoom);
  int scaled_h = scaled_length (working.height, edit->zoom);
  double max_x = scaled_w > viewport_width ? (double) (scaled_w - viewport_width) : 0.0;
  double max_y = scaled_h > viewport_height ? (double) (scaled_h - viewport_height) : 0.0;

  if (edit->h_scroll < 0.0)
    edit->h_scroll = 0.0;
  if (edit->h_scroll > max_x)
    edit->h_scroll = max_x;
  if (edit->v_scroll < 0.0)
    edit->v_scroll = 0.0;
  if (edit->v_scroll > max_y)
    edit->v_scroll = max_y;
}

void
eog_crop_edit_view (const EogCropEdit *edit,
                    int viewport_width,
                    int viewport_height,
                    EogCropViewGeom *geom)
{
  EogCropRect working = eog_crop_edit_working (edit);
  double zoom = edit->zoom;

  if (edit->fit_mode)
    zoom = eog_crop_fit_zoom (working.width, working.height, viewport_width, viewport_height);

  geom->image_width = working.width;
  geom->image_height = working.height;
  geom->zoom = zoom;
  geom->viewport_width = viewport_width;
  geom->viewport_height = viewport_height;
  geom->h_scroll = edit->fit_mode ? 0.0 : edit->h_scroll;
  geom->v_scroll = edit->fit_mode ? 0.0 : edit->v_scroll;
}

void
eog_crop_edit_begin_manual_zoom (EogCropEdit *edit)
{
  edit->fit_mode = false;
}

void
eog_crop_edit_zoom_by (EogCropEdit *edit,
                       double factor,
                       double widget_x,
                       double widget_y,
                       int viewport_width,
                       int viewport_height)
{
  EogCropViewGeom current;
  EogCropFrame frame;
  EogCropRect working;
  double image_x = 0.0;
  double image_y = 0.0;
  double next_zoom;
  int scaled_w;
  int scaled_h;

  if (factor <= 0.0)
    return;

  eog_crop_edit_view (edit, viewport_width, viewport_height, &current);
  eog_crop_frame_from_view (&current, &frame);
  working = eog_crop_edit_working (edit);
  if (!eog_crop_widget_to_image (&frame,
                                working.width,
                                working.height,
                                widget_x,
                                widget_y,
                                &image_x,
                                &image_y))
    return;

  next_zoom = clamp_zoom (current.zoom * factor);
  edit->zoom = next_zoom;
  edit->fit_mode = false;

  scaled_w = scaled_length (working.width, next_zoom);
  scaled_h = scaled_length (working.height, next_zoom);
  if (scaled_w <= viewport_width)
    edit->h_scroll = 0.0;
  else if (working.width > 0)
    edit->h_scroll = image_x * (double) scaled_w / (double) working.width - widget_x;
  if (scaled_h <= viewport_height)
    edit->v_scroll = 0.0;
  else if (working.height > 0)
    edit->v_scroll = image_y * (double) scaled_h / (double) working.height - widget_y;

  clamp_scroll (edit, viewport_width, viewport_height);
}

void
eog_crop_edit_pan (EogCropEdit *edit,
                   double widget_dx,
                   double widget_dy,
                   int viewport_width,
                   int viewport_height)
{
  EogCropViewGeom current;

  /* A fitted image stays centered. Panning applies only after a manual zoom. */
  if (edit->fit_mode)
    return;

  eog_crop_edit_view (edit, viewport_width, viewport_height, &current);
  edit->zoom = current.zoom;
  edit->h_scroll += widget_dx;
  edit->v_scroll += widget_dy;
  clamp_scroll (edit, viewport_width, viewport_height);
}
