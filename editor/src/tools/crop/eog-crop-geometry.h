/*
 * Selection geometry in image pixels.
 *
 * Rectangles are half-open: [x, x + width) x [y, y + height).
 * A missing selection is a separate flag. It is never stored as a
 * zero-size rectangle.
 */

#pragma once

#include <stdbool.h>

#define EOG_CROP_HANDLE_SIZE 8.0
#define EOG_CROP_HANDLE_HIT 14.0
#define EOG_CROP_EDGE_SLACK 4.0

typedef struct {
  int x;
  int y;
  int width;
  int height;
} EogCropRect;

typedef enum {
  EOG_CROP_PHASE_INACTIVE = 0,
  EOG_CROP_PHASE_READY,
  EOG_CROP_PHASE_SELECTING,
  EOG_CROP_PHASE_SELECTED,
  EOG_CROP_PHASE_MOVING,
  EOG_CROP_PHASE_RESIZING
} EogCropPhase;

typedef enum {
  EOG_CROP_HIT_NONE = 0,
  EOG_CROP_HIT_IMAGE,
  EOG_CROP_HIT_INTERIOR,
  EOG_CROP_HIT_N,
  EOG_CROP_HIT_S,
  EOG_CROP_HIT_E,
  EOG_CROP_HIT_W,
  EOG_CROP_HIT_NW,
  EOG_CROP_HIT_NE,
  EOG_CROP_HIT_SE,
  EOG_CROP_HIT_SW
} EogCropHit;

typedef struct {
  double x;
  double y;
  bool visible;
} EogCropHandleMark;

typedef struct {
  EogCropHandleMark nw, n, ne, e, se, s, sw, w;
  bool show_n, show_s, show_e, show_w;
} EogCropHandles;

typedef struct {
  EogCropPhase phase;
  EogCropHit handle;
  bool has_selection;
  bool meaningful;
  bool had_previous;
  EogCropRect selection;
  EogCropRect origin;
  EogCropRect previous;
  double anchor_x;
  double anchor_y;
} EogCropSession;

bool eog_crop_rect_is_valid (const EogCropRect *rect, int image_width, int image_height);

EogCropRect eog_crop_rect_from_drag (double anchor_x,
                                    double anchor_y,
                                    double current_x,
                                    double current_y,
                                    int image_width,
                                    int image_height);

EogCropRect eog_crop_rect_move (const EogCropRect *origin,
                               double pointer_x,
                               double pointer_y,
                               double anchor_x,
                               double anchor_y,
                               int image_width,
                               int image_height);

EogCropRect eog_crop_rect_resize (const EogCropRect *origin,
                                 EogCropHit handle,
                                 double pointer_x,
                                 double pointer_y,
                                 double anchor_x,
                                 double anchor_y,
                                 int image_width,
                                 int image_height);

EogCropRect eog_crop_rect_nudge (const EogCropRect *origin,
                                int dx,
                                int dy,
                                int image_width,
                                int image_height);

bool eog_crop_rect_entire_image (int image_width, int image_height, EogCropRect *rect);

void eog_crop_handles (double sel_x,
                      double sel_y,
                      double sel_w,
                      double sel_h,
                      double viewport_w,
                      double viewport_h,
                      EogCropHandles *handles);

EogCropHit eog_crop_hit_test (double x,
                             double y,
                             double viewport_w,
                             double viewport_h,
                             bool on_image,
                             bool has_selection,
                             double sel_x,
                             double sel_y,
                             double sel_w,
                             double sel_h);

void eog_crop_session_enter (EogCropSession *session);
void eog_crop_session_leave (EogCropSession *session);

void eog_crop_session_begin_create (EogCropSession *session, double image_x, double image_y);
void eog_crop_session_begin_move (EogCropSession *session, double image_x, double image_y);
void eog_crop_session_begin_resize (EogCropSession *session,
                                   EogCropHit handle,
                                   double image_x,
                                   double image_y);

void eog_crop_session_update (EogCropSession *session,
                             double image_x,
                             double image_y,
                             bool passed_click_slop,
                             int image_width,
                             int image_height);

void eog_crop_session_finish (EogCropSession *session);

bool eog_crop_session_nudge (EogCropSession *session,
                            int dx,
                            int dy,
                            int image_width,
                            int image_height);

bool eog_crop_session_select_all (EogCropSession *session, int image_width, int image_height);

bool eog_crop_phase_is_dragging (EogCropPhase phase);
