/*
 * Geometry tests for the crop selection. They do not open GTK or Eye of GNOME.
 */

#include "eog-crop-coords.h"
#include "eog-crop-edit.h"
#include "eog-crop-geometry.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int passed;
static int failed;

static void
expect (int condition, const char *name)
{
  if (condition) {
    passed++;
    return;
  }

  fprintf (stderr, "FAIL %s\n", name);
  failed++;
}

static void
expect_rect (const char *name, EogCropRect rect, int x, int y, int width, int height)
{
  if (rect.x == x && rect.y == y && rect.width == width && rect.height == height) {
    passed++;
    return;
  }

  fprintf (stderr,
           "FAIL %s: got %d,%d %dx%d expected %d,%d %dx%d\n",
           name,
           rect.x,
           rect.y,
           rect.width,
           rect.height,
           x,
           y,
           width,
           height);
  failed++;
}

static void
expect_valid (const char *name, EogCropRect rect, int image_width, int image_height)
{
  expect (eog_crop_rect_is_valid (&rect, image_width, image_height), name);
}

static void
test_drag_directions (void)
{
  EogCropRect rect;

  rect = eog_crop_rect_from_drag (10.2, 10.4, 20.1, 30.8, 100, 80);
  expect_rect ("drag down-right", rect, 10, 10, 11, 21);
  expect_valid ("drag down-right valid", rect, 100, 80);

  rect = eog_crop_rect_from_drag (20.1, 30.8, 10.2, 10.4, 100, 80);
  expect_rect ("drag up-left", rect, 10, 10, 11, 21);

  rect = eog_crop_rect_from_drag (20.1, 10.2, 10.4, 30.8, 100, 80);
  expect_rect ("drag down-left", rect, 10, 10, 11, 21);

  rect = eog_crop_rect_from_drag (10.2, 30.8, 20.1, 10.4, 100, 80);
  expect_rect ("drag up-right", rect, 10, 10, 11, 21);
}

static void
test_minimum_and_full (void)
{
  EogCropRect rect;

  rect = eog_crop_rect_from_drag (5.1, 6.2, 5.9, 6.8, 40, 30);
  expect_rect ("single pixel", rect, 5, 6, 1, 1);
  expect_valid ("single pixel valid", rect, 40, 30);

  rect = eog_crop_rect_from_drag (0.1, 0.1, 99.9, 79.9, 100, 80);
  expect_rect ("full image drag", rect, 0, 0, 100, 80);

  rect = eog_crop_rect_from_drag (-20.0, -5.0, 3.2, 4.6, 100, 80);
  expect_rect ("clamp to origin", rect, 0, 0, 4, 5);

  rect = eog_crop_rect_from_drag (98.2, 78.2, 140.0, 200.0, 100, 80);
  expect_rect ("clamp to far edge", rect, 98, 78, 2, 2);

  expect (eog_crop_rect_entire_image (100, 80, &rect), "entire image");
  expect_rect ("entire image rect", rect, 0, 0, 100, 80);
  expect (!eog_crop_rect_entire_image (0, 10, &rect), "empty image is not a selection");
}

static void
test_move (void)
{
  EogCropRect start = { 20, 30, 40, 50 };
  EogCropRect once, twice;

  once = eog_crop_rect_move (&start, 5.0, 3.0, 0.0, 0.0, 100, 100);
  twice = eog_crop_rect_move (&start, 5.0, 3.0, 0.0, 0.0, 100, 100);
  expect_rect ("move once", once, 25, 33, 40, 50);
  expect_rect ("move is not accumulated", twice, 25, 33, 40, 50);

  once = eog_crop_rect_move (&start, -100.0, 0.0, 0.0, 0.0, 100, 100);
  expect_rect ("move hits left", once, 0, 30, 40, 50);

  once = eog_crop_rect_move (&start, 1000.0, 0.0, 0.0, 0.0, 100, 100);
  expect_rect ("move hits right", once, 60, 30, 40, 50);

  once = eog_crop_rect_move (&start, 0.0, -1000.0, 0.0, 0.0, 100, 100);
  expect_rect ("move hits top", once, 20, 0, 40, 50);

  once = eog_crop_rect_move (&start, 0.0, 1000.0, 0.0, 0.0, 100, 100);
  expect_rect ("move hits bottom", once, 20, 50, 40, 50);
}

static void
expect_resize (const char *name, EogCropHit handle, double dx, double dy, int x, int y, int width, int height)
{
  EogCropRect start = { 20, 30, 40, 50 };
  EogCropRect rect;

  rect = eog_crop_rect_resize (&start, handle, dx, dy, 0.0, 0.0, 100, 100);
  expect_rect (name, rect, x, y, width, height);
  expect_valid (name, rect, 100, 100);
}

static void
test_resize (void)
{
  expect_resize ("east", EOG_CROP_HIT_E, 5.0, 0.0, 20, 30, 45, 50);
  expect_resize ("west", EOG_CROP_HIT_W, -5.0, 0.0, 15, 30, 45, 50);
  expect_resize ("south", EOG_CROP_HIT_S, 0.0, 4.0, 20, 30, 40, 54);
  expect_resize ("north", EOG_CROP_HIT_N, 0.0, -4.0, 20, 26, 40, 54);
  expect_resize ("southeast", EOG_CROP_HIT_SE, 5.0, 4.0, 20, 30, 45, 54);
  expect_resize ("northwest", EOG_CROP_HIT_NW, -5.0, -4.0, 15, 26, 45, 54);
  expect_resize ("northeast", EOG_CROP_HIT_NE, 5.0, -4.0, 20, 26, 45, 54);
  expect_resize ("southwest", EOG_CROP_HIT_SW, -5.0, 4.0, 15, 30, 45, 54);

  expect_resize ("east minimum", EOG_CROP_HIT_E, -1000.0, 0.0, 20, 30, 1, 50);
  expect_resize ("west does not flip", EOG_CROP_HIT_W, 1000.0, 0.0, 59, 30, 1, 50);
  expect_resize ("north minimum", EOG_CROP_HIT_N, 0.0, 1000.0, 20, 79, 40, 1);
  expect_resize ("south minimum", EOG_CROP_HIT_S, 0.0, -1000.0, 20, 30, 40, 1);
  expect_resize ("east image edge", EOG_CROP_HIT_E, 1000.0, 0.0, 20, 30, 80, 50);
  expect_resize ("north image edge", EOG_CROP_HIT_N, 0.0, -1000.0, 20, 0, 40, 80);

  {
    EogCropRect start = { 20, 30, 40, 50 };
    EogCropRect moved = eog_crop_rect_resize (&start, EOG_CROP_HIT_E, 5.0, 9.0, 0.0, 0.0, 100, 100);
    EogCropRect back = eog_crop_rect_resize (&start, EOG_CROP_HIT_E, 0.0, 0.0, 0.0, 0.0, 100, 100);
    expect_rect ("east keeps the other axis", moved, 20, 30, 45, 50);
    expect_rect ("resize returns to the origin", back, 20, 30, 40, 50);
    (void) moved;
  }
}

static void
test_keyboard (void)
{
  EogCropRect start = { 20, 30, 40, 50 };
  EogCropRect rect;
  EogCropSession session;
  int step;

  rect = eog_crop_rect_nudge (&start, -1, 0, 100, 100);
  expect_rect ("nudge left", rect, 19, 30, 40, 50);
  rect = eog_crop_rect_nudge (&start, 1, 0, 100, 100);
  expect_rect ("nudge right", rect, 21, 30, 40, 50);
  rect = eog_crop_rect_nudge (&start, 0, -1, 100, 100);
  expect_rect ("nudge up", rect, 20, 29, 40, 50);
  rect = eog_crop_rect_nudge (&start, 0, 1, 100, 100);
  expect_rect ("nudge down", rect, 20, 31, 40, 50);
  rect = eog_crop_rect_nudge (&start, -10, 0, 100, 100);
  expect_rect ("shift nudge", rect, 10, 30, 40, 50);
  rect = eog_crop_rect_nudge (&start, -100, 10, 100, 100);
  expect_rect ("nudge clamps", rect, 0, 40, 40, 50);

  eog_crop_session_enter (&session);
  eog_crop_session_select_all (&session, 100, 80);
  session.selection = start;
  session.phase = EOG_CROP_PHASE_SELECTED;
  for (step = 0; step < 5; step++)
    expect (eog_crop_session_nudge (&session, -1, 0, 100, 100), "repeat nudge");
  expect_rect ("five repeats", session.selection, 15, 30, 40, 50);
  expect (!eog_crop_session_nudge (&session, 1, 0, 100, 100) || session.phase == EOG_CROP_PHASE_SELECTED,
          "nudge stays selected");
  session.phase = EOG_CROP_PHASE_MOVING;
  expect (!eog_crop_session_nudge (&session, 1, 0, 100, 100), "nudge ignored while dragging");
}

static void
test_session (void)
{
  EogCropSession session;
  EogCropRect created;

  eog_crop_session_enter (&session);
  expect (session.phase == EOG_CROP_PHASE_READY, "enter is ready");
  expect (eog_crop_session_select_all (&session, 100, 80), "select all");
  expect_rect ("select all rect", session.selection, 0, 0, 100, 80);
  expect (session.phase == EOG_CROP_PHASE_SELECTED, "select all is selected");

  eog_crop_session_begin_create (&session, 10.2, 12.4);
  eog_crop_session_update (&session, 10.6, 12.8, false, 100, 80);
  eog_crop_session_finish (&session);
  expect_rect ("click keeps the previous selection", session.selection, 0, 0, 100, 80);
  expect (session.phase == EOG_CROP_PHASE_SELECTED, "click stays selected");

  eog_crop_session_begin_create (&session, 10.2, 12.4);
  eog_crop_session_update (&session, 20.8, 30.1, true, 100, 80);
  created = session.selection;
  eog_crop_session_finish (&session);
  expect_rect ("drag replaces the selection", created, 10, 12, 11, 19);
  expect (session.phase == EOG_CROP_PHASE_SELECTED, "drag finishes selected");

  eog_crop_session_begin_move (&session, 12.0, 14.0);
  eog_crop_session_update (&session, 15.0, 14.0, true, 100, 80);
  expect (session.selection.width == 11 && session.selection.height == 19, "move keeps the size");
  expect_valid ("moved selection", session.selection, 100, 80);
  eog_crop_session_finish (&session);
  expect (session.phase == EOG_CROP_PHASE_SELECTED, "move finishes selected");

  eog_crop_session_leave (&session);
  expect (session.phase == EOG_CROP_PHASE_INACTIVE, "leave is inactive");
  expect (!session.has_selection, "leave clears the selection");
}

static void
test_hit_priority (void)
{
  EogCropHit hit;

  hit = eog_crop_hit_test (200.0, 150.0, 800.0, 600.0, true, true, 100.0, 100.0, 200.0, 100.0);
  expect (hit == EOG_CROP_HIT_INTERIOR, "interior");

  hit = eog_crop_hit_test (100.0, 100.0, 800.0, 600.0, true, true, 100.0, 100.0, 200.0, 100.0);
  expect (hit == EOG_CROP_HIT_NW, "corner before interior");

  hit = eog_crop_hit_test (200.0, 100.0, 800.0, 600.0, true, true, 100.0, 100.0, 200.0, 100.0);
  expect (hit == EOG_CROP_HIT_N, "north handle");

  hit = eog_crop_hit_test (110.0, 96.0, 800.0, 600.0, true, true, 100.0, 100.0, 80.0, 60.0);
  expect (hit == EOG_CROP_HIT_N, "north edge");

  hit = eog_crop_hit_test (110.0, 80.0, 800.0, 600.0, true, true, 100.0, 100.0, 80.0, 60.0);
  expect (hit == EOG_CROP_HIT_IMAGE, "outside the selection starts a new drag");

  hit = eog_crop_hit_test (10.0, 10.0, 800.0, 600.0, false, true, 100.0, 100.0, 80.0, 60.0);
  expect (hit == EOG_CROP_HIT_NONE, "outside the image");

  hit = eog_crop_hit_test (11.0, 11.0, 800.0, 600.0, true, true, 10.0, 10.0, 2.0, 2.0);
  expect (hit == EOG_CROP_HIT_NW, "tiny selection uses a corner");
}

static void
expect_near (const char *name, double value, double expected)
{
  if (fabs (value - expected) < 1.0e-6) {
    passed++;
    return;
  }

  fprintf (stderr, "FAIL %s: got %.8f expected %.8f\n", name, value, expected);
  failed++;
}

static void
test_frame (void)
{
  EogCropViewGeom view = { 0 };
  EogCropFrame frame;
  double image_x, image_y;

  view.image_width = 100;
  view.image_height = 80;
  view.zoom = 1.0;
  view.viewport_width = 200;
  view.viewport_height = 200;
  view.h_scroll = 15.0;
  view.v_scroll = 25.0;
  eog_crop_frame_from_view (&view, &frame);
  expect (frame.centered_x && frame.centered_y, "fitted image is centered");
  expect_near ("centered origin x ignores scroll", frame.origin_x, 50.0);
  expect_near ("centered origin y ignores scroll", frame.origin_y, 60.0);

  view.viewport_width = 40;
  view.viewport_height = 30;
  view.h_scroll = 10.0;
  view.v_scroll = 12.0;
  eog_crop_frame_from_view (&view, &frame);
  expect (!frame.centered_x && !frame.centered_y, "oversized image scrolls");
  expect_near ("scrolled origin x", frame.origin_x, -10.0);
  expect_near ("scrolled origin y", frame.origin_y, -12.0);
  expect (eog_crop_widget_to_image (&frame, 100, 80, 0.0, 0.0, &image_x, &image_y), "widget maps");
  expect_near ("scrolled image x", image_x, 10.0);
  expect_near ("scrolled image y", image_y, 12.0);

  view.image_width = 100;
  view.image_height = 80;
  view.viewport_width = 100;
  view.viewport_height = 80;
  view.h_scroll = 10.0;
  view.v_scroll = 10.0;
  eog_crop_frame_from_view (&view, &frame);
  expect (frame.centered_x && frame.centered_y, "exact fit is centered");
  expect_near ("exact fit origin", frame.origin_x, 0.0);

  view.viewport_width = 101;
  view.image_width = 40;
  view.image_height = 40;
  view.viewport_height = 101;
  view.zoom = 1.0;
  view.h_scroll = 0.0;
  view.v_scroll = 0.0;
  eog_crop_frame_from_view (&view, &frame);
  expect_near ("integer centering", frame.origin_x, 30.0);
}

static void
round_trip (const char *name, EogCropViewGeom view, EogCropRect rect)
{
  EogCropFrame frame;
  double x0 = rect.x;
  double y0 = rect.y;
  double x1 = rect.x + rect.width;
  double y1 = rect.y + rect.height;
  int pass;

  for (pass = 0; pass < 50; pass++) {
    double wx0, wy0, wx1, wy1, ix0, iy0, ix1, iy1;

    eog_crop_frame_from_view (&view, &frame);
    eog_crop_image_to_widget (&frame, view.image_width, view.image_height, x0, y0, &wx0, &wy0);
    eog_crop_image_to_widget (&frame, view.image_width, view.image_height, x1, y1, &wx1, &wy1);
    if (!eog_crop_widget_to_image (&frame, view.image_width, view.image_height, wx0, wy0, &ix0, &iy0) ||
        !eog_crop_widget_to_image (&frame, view.image_width, view.image_height, wx1, wy1, &ix1, &iy1)) {
      expect (0, name);
      return;
    }

    x0 = ix0;
    y0 = iy0;
    x1 = ix1;
    y1 = iy1;
  }

  expect_near (name, x0, rect.x);
  expect_near (name, y0, rect.y);
  expect_near (name, x1, rect.x + rect.width);
  expect_near (name, y1, rect.y + rect.height);
}

static void
test_zooms (void)
{
  static const double zooms[] = { 0.10, 0.25, 1.0 / 3.0, 0.50, 1.00, 1.50, 2.00, 4.00 };
  EogCropRect rect = { 40, 30, 120, 80 };
  unsigned int index;

  for (index = 0; index < sizeof zooms / sizeof zooms[0]; index++) {
    EogCropViewGeom centered = { 0 };
    EogCropViewGeom scrolled = { 0 };
    char label[64];

    centered.image_width = 2000;
    centered.image_height = 1500;
    centered.zoom = zooms[index];
    centered.viewport_width = 10000;
    centered.viewport_height = 10000;
    centered.h_scroll = 40.0;
    centered.v_scroll = 25.0;

    scrolled = centered;
    scrolled.viewport_width = 80;
    scrolled.viewport_height = 60;
    scrolled.h_scroll = 15.0;
    scrolled.v_scroll = 20.0;

    snprintf (label, sizeof label, "centered zoom %.4f", zooms[index]);
    round_trip (label, centered, rect);
    snprintf (label, sizeof label, "scrolled zoom %.4f", zooms[index]);
    round_trip (label, scrolled, rect);
  }
}

static void
test_large_image (void)
{
  EogCropViewGeom view = { 0 };
  EogCropFrame frame;
  EogCropRect rect = { 100, 50, 800, 600 };
  EogCropBox box;

  view.image_width = 6000;
  view.image_height = 4000;
  view.zoom = 0.15;
  view.viewport_width = 1200;
  view.viewport_height = 1000;
  view.h_scroll = 50.0;
  view.v_scroll = 40.0;
  eog_crop_frame_from_view (&view, &frame);
  expect_near ("15 percent scaled width", frame.scaled_width, 900.0);
  expect_near ("15 percent scaled height", frame.scaled_height, 600.0);
  expect (frame.centered_x && frame.centered_y, "15 percent image is centered");
  expect_near ("15 percent origin ignores scroll", frame.origin_x, 150.0);
  expect (eog_crop_selection_box (&frame, 6000, 4000, &rect, &box), "15 percent selection box");
  expect_near ("15 percent selection x", box.x, 165.0);
  expect_near ("15 percent selection y", box.y, 207.5);
  expect_near ("15 percent selection width", box.width, 120.0);
  expect_near ("15 percent selection height", box.height, 90.0);
  round_trip ("15 percent centered round trip", view, rect);

  view.viewport_width = 400;
  view.viewport_height = 300;
  view.h_scroll = 120.0;
  view.v_scroll = 80.0;
  eog_crop_frame_from_view (&view, &frame);
  expect (!frame.centered_x && !frame.centered_y, "15 percent scrolled");
  expect_near ("15 percent scroll origin", frame.origin_x, -120.0);
  expect (eog_crop_selection_box (&frame, 6000, 4000, &rect, &box), "15 percent scrolled box");
  expect_near ("15 percent scrolled width stays 800 image px", box.width, 120.0);
  expect_near ("15 percent scrolled height stays 600 image px", box.height, 90.0);
  round_trip ("15 percent scrolled round trip", view, rect);
}

static void
test_ticks (void)
{
  expect (eog_crop_major_step (1.0) == 100, "100 percent major step");
  expect (eog_crop_major_step (0.5) == 200, "50 percent major step");
  expect (eog_crop_major_step (2.0) == 50, "200 percent major step");
  expect (eog_crop_major_step (4.0) == 20, "400 percent major step");
  expect (eog_crop_major_step (1.5) == 50, "150 percent major step");
  expect (eog_crop_major_step (1.0 / 3.0) == 200, "33 percent major step");
  expect (eog_crop_major_step (0.25) == 200, "25 percent major step");
  expect (eog_crop_major_step (0.10) == 1000, "10 percent major step");
  expect (eog_crop_major_step (0.15) == 500, "15 percent major step");
  expect (eog_crop_minor_step (100, 1.0) == 20, "minor fifths");
  expect (eog_crop_minor_step (20, 4.0) == 4, "minor at high zoom");
  expect (eog_crop_minor_step (1, 10.0) == 0, "no minor below one pixel");
}

static EogCropRect
local_rect (int x, int y, int width, int height)
{
  EogCropRect rect;

  rect.x = x;
  rect.y = y;
  rect.width = width;
  rect.height = height;
  return rect;
}

static void
test_edit_history (void)
{
  EogCropEdit first;
  EogCropEdit second;
  EogCropRect local;
  EogCropRect absolute;
  int step;

  memset (&first, 0, sizeof first);
  memset (&second, 0, sizeof second);
  eog_crop_edit_init (&first, 1920, 1080);
  eog_crop_edit_init (&second, 1920, 1080);

  expect (!eog_crop_edit_is_modified (&first), "fresh session is unmodified");
  expect (!eog_crop_edit_can_undo (&first) && !eog_crop_edit_can_redo (&first), "fresh session has no history motion");
  expect_rect ("working image starts at the original", eog_crop_edit_working (&first), 0, 0, 1920, 1080);

  local = local_rect (0, 0, 1920, 1080);
  expect (!eog_crop_edit_apply (&first, &local), "full-image crop is a no-op");
  expect (!eog_crop_edit_is_modified (&first), "no-op does not mark the session");
  expect (first.length == 1, "no-op does not grow history");

  local = local_rect (200, 100, 800, 600);
  expect (eog_crop_edit_apply (&first, &local), "first crop applies");
  expect_rect ("first crop stays in original coordinates", eog_crop_edit_working (&first), 200, 100, 800, 600);
  expect (eog_crop_edit_is_modified (&first), "first crop is pending");
  expect (eog_crop_edit_can_undo (&first) && !eog_crop_edit_can_redo (&first), "first crop can undo only");

  local = local_rect (100, 50, 500, 400);
  expect (eog_crop_edit_apply (&first, &local), "second crop applies");
  expect_rect ("second crop composes onto the original", eog_crop_edit_working (&first), 300, 150, 500, 400);
  expect_rect ("second session is independent", eog_crop_edit_working (&second), 0, 0, 1920, 1080);

  eog_crop_edit_clear (&second);
  memset (&second, 0, sizeof second);
  eog_crop_edit_init (&second, 1920, 1080);
  local = local_rect (0, 0, 300, 200);
  eog_crop_edit_apply (&second, &local);
  expect_rect ("left and top boundary", eog_crop_edit_working (&second), 0, 0, 300, 200);
  local = local_rect (299, 199, 1, 1);
  eog_crop_edit_apply (&second, &local);
  absolute = eog_crop_edit_working (&second);
  expect_rect ("right and bottom boundary", absolute, 299, 199, 1, 1);
  expect (eog_crop_rect_is_valid (&absolute, 1920, 1080), "boundary crop stays inside the original");

  eog_crop_edit_clear (&second);
  memset (&second, 0, sizeof second);
  eog_crop_edit_init (&second, 1920, 1080);
  local = local_rect (1820, 10, 100, 40);
  expect (eog_crop_edit_apply (&second, &local), "right edge");
  expect_rect ("right edge absolute", eog_crop_edit_working (&second), 1820, 10, 100, 40);
  local = local_rect (0, 1040, 30, 40);
  eog_crop_edit_clear (&second);
  memset (&second, 0, sizeof second);
  eog_crop_edit_init (&second, 1920, 1080);
  expect (eog_crop_edit_apply (&second, &local), "bottom edge");
  expect_rect ("bottom edge absolute", eog_crop_edit_working (&second), 0, 1040, 30, 40);
  local = local_rect (10, 12, 1, 1);
  expect (eog_crop_edit_apply (&second, &local), "one pixel crop");
  expect_rect ("one pixel absolute", eog_crop_edit_working (&second), 10, 1052, 1, 1);

  eog_crop_edit_clear (&second);
  memset (&second, 0, sizeof second);
  eog_crop_edit_init (&second, 64, 64);
  local = local_rect (63, 0, 1, 64);
  expect (eog_crop_edit_apply (&second, &local), "right strip");
  expect_rect ("right strip absolute", eog_crop_edit_working (&second), 63, 0, 1, 64);
  local = local_rect (0, 0, 1, 64);
  expect (!eog_crop_edit_apply (&second, &local), "cropping the whole working strip is a no-op");

  eog_crop_edit_clear (&second);
  memset (&second, 0, sizeof second);
  eog_crop_edit_init (&second, 32, 24);
  local = local_rect (4, 2, 20, 16);
  expect (eog_crop_edit_apply (&second, &local), "nested first");
  local = local_rect (3, 1, 10, 8);
  expect (eog_crop_edit_apply (&second, &local), "nested second");
  local = local_rect (2, 2, 5, 4);
  expect (eog_crop_edit_apply (&second, &local), "nested third");
  expect_rect ("three nested crops", eog_crop_edit_working (&second), 9, 5, 5, 4);

  local = local_rect (1, 1, 3, 2);
  expect (eog_crop_edit_to_original (&second, &local, &absolute), "local selection converts");
  expect_rect ("local selection in original coordinates", absolute, 10, 6, 3, 2);
  local = local_rect (4, 0, 2, 2);
  expect (!eog_crop_edit_to_original (&second, &local, &absolute), "selection past the working edge is rejected");

  /* Twenty one-pixel insets must land on the same rectangle as one direct crop. */
  eog_crop_edit_clear (&second);
  memset (&second, 0, sizeof second);
  eog_crop_edit_init (&second, 80, 60);
  for (step = 0; step < 20; step++) {
    EogCropRect working = eog_crop_edit_working (&second);
    local = local_rect (1, 1, working.width - 2, working.height - 2);
    expect (eog_crop_edit_apply (&second, &local), "inset step");
  }
  expect_rect ("twenty insets do not drift", eog_crop_edit_working (&second), 20, 20, 40, 20);

  expect (eog_crop_edit_undo (&first), "undo second crop");
  expect_rect ("undo returns to the first crop", eog_crop_edit_working (&first), 200, 100, 800, 600);
  expect (eog_crop_edit_can_redo (&first), "undo exposes redo");
  expect (eog_crop_edit_undo (&first), "undo first crop");
  expect_rect ("undo to the original image", eog_crop_edit_working (&first), 0, 0, 1920, 1080);
  expect (!eog_crop_edit_is_modified (&first), "original image is not pending");
  expect (!eog_crop_edit_undo (&first), "undo stops at the original");
  expect (eog_crop_edit_redo (&first), "redo first crop");
  expect (eog_crop_edit_redo (&first), "redo second crop");
  expect_rect ("redo restores the composed crop", eog_crop_edit_working (&first), 300, 150, 500, 400);
  expect (!eog_crop_edit_redo (&first), "redo stops at the latest crop");

  expect (eog_crop_edit_undo (&first), "undo before a new branch");
  local = local_rect (10, 20, 40, 30);
  expect (eog_crop_edit_apply (&first, &local), "new crop after undo");
  expect_rect ("branch crop replaces the redo tail", eog_crop_edit_working (&first), 210, 120, 40, 30);
  expect (!eog_crop_edit_can_redo (&first), "new crop clears the redo branch");

  eog_crop_edit_clear (&first);
  eog_crop_edit_clear (&second);
}

static void
test_fit (void)
{
  EogCropEdit edit;
  EogCropViewGeom view;
  EogCropFrame frame;
  double wide;
  double tall;

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 270, 277);
  edit.fit_mode = true;
  eog_crop_edit_view (&edit, 1000, 800, &view);
  eog_crop_frame_from_view (&view, &frame);

  expect (view.zoom > 1.0, "small crop is upscaled");
  expect (frame.scaled_width <= 1000.0 && frame.scaled_height <= 800.0, "upscaled crop stays inside the viewport");
  expect (frame.scaled_width >= 999.0 || frame.scaled_height >= 799.0, "upscaled crop fills one viewport side");
  expect (frame.centered_x && frame.centered_y, "fitted crop is centered");
  expect (fabs ((frame.scaled_width / 270.0) - (frame.scaled_height / 277.0)) < 0.02, "upscale keeps the aspect ratio");
  expect (view.h_scroll == 0.0 && view.v_scroll == 0.0, "fit does not scroll");

  wide = eog_crop_fit_zoom (400, 100, 200, 200);
  tall = eog_crop_fit_zoom (100, 400, 200, 200);
  expect (fabs (wide - 0.5) < 0.001 && fabs (tall - 0.5) < 0.001, "wide and tall images share the limiting side");
  expect (fabs (eog_crop_fit_zoom (100, 100, 176, 176) - eog_crop_fit_zoom (100, 100, 200, 200)) > 0.1,
          "fit uses the viewport it is given");

  edit.fit_mode = false;
  edit.zoom = 4.0;
  edit.h_scroll = 30.0;
  edit.v_scroll = 12.0;
  eog_crop_edit_view (&edit, 1000, 800, &view);
  expect (fabs (view.zoom - 4.0) < 0.0001, "manual zoom is kept");
  expect (view.h_scroll == 30.0 && view.v_scroll == 12.0, "manual scroll is kept");

  eog_crop_edit_zoom_by (&edit, 2.0, 500.0, 400.0, 1000, 800);
  expect (!edit.fit_mode, "manual zoom leaves fit mode");
  expect (edit.zoom > 4.0, "manual zoom increases");
  eog_crop_edit_pan (&edit, 10.0, 0.0, 1000, 800);
  expect (edit.h_scroll >= 0.0, "pan stays inside the image");

  edit.fit_mode = true;
  eog_crop_edit_pan (&edit, 40.0, 40.0, 1000, 800);
  expect (edit.fit_mode, "panning does not cancel fit mode");

  eog_crop_edit_clear (&edit);
}

int
main (void)
{
  test_drag_directions ();
  test_minimum_and_full ();
  test_move ();
  test_resize ();
  test_keyboard ();
  test_session ();
  test_hit_priority ();
  test_frame ();
  test_zooms ();
  test_large_image ();
  test_ticks ();
  test_edit_history ();
  test_fit ();

  printf ("%d passed, %d failed\n", passed, failed);
  return failed == 0 ? 0 : 1;
}
