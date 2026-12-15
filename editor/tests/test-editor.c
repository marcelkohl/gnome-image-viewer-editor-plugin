#include "eog-crop-edit.h"
#include "eog-crop-save.h"
#include "eog-editor-compose.h"
#include "eog-editor-ellipse.h"
#include "eog-editor-icons.h"
#include "eog-editor-line.h"
#include "eog-editor-pencil.h"
#include "eog-editor-prefs.h"
#include "eog-editor-rect.h"
#include "eog-editor-sample.h"
#include "eog-editor-sheet.h"
#include "eog-editor-text.h"
#include "eog-editor-tools.h"
#include "eog-crop-memory.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failed = 0;
static int passed = 0;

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

static guint8
sample (GdkPixbuf *pixbuf, int x, int y, int channel)
{
  int channels = gdk_pixbuf_get_n_channels (pixbuf);
  guchar *pixels = gdk_pixbuf_get_pixels (pixbuf);

  return pixels[(gsize) y * (gsize) gdk_pixbuf_get_rowstride (pixbuf) + (gsize) x * (gsize) channels + (gsize) channel];
}

static void
test_tools (void)
{
  EogEditorTools tools;

  eog_editor_tools_init (&tools);
  expect (tools.active == EOG_EDITOR_TOOL_SELECT, "editor starts on select");
  expect (!eog_editor_tool_draws (EOG_EDITOR_TOOL_SELECT), "select does not draw");
  expect (eog_editor_tool_draws (EOG_EDITOR_TOOL_LINE), "line draws");
  expect (eog_editor_tool_draws (EOG_EDITOR_TOOL_RECTANGLE), "rectangle draws");
  expect (eog_editor_tool_manipulates (EOG_EDITOR_TOOL_RECTANGLE), "rectangle manipulates objects");
  expect (eog_editor_tool_has_properties (EOG_EDITOR_TOOL_RECTANGLE), "rectangle has properties");
  expect (strcmp (eog_editor_tool_name (EOG_EDITOR_TOOL_RECTANGLE), "Rectangle") == 0, "rectangle tool name");
  expect (!eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_RECTANGLE, EOG_EDITOR_TOOL_PRIMARY),
          "first rectangle click does not open properties");
  expect (tools.active == EOG_EDITOR_TOOL_RECTANGLE && !tools.popover_open, "rectangle is active");
  expect (eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_RECTANGLE, EOG_EDITOR_TOOL_PRIMARY),
          "second rectangle click opens properties");
  expect (eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_RECTANGLE, EOG_EDITOR_TOOL_SECONDARY),
          "a secondary click opens rectangle properties");
  eog_editor_tools_init (&tools);
  expect (eog_editor_tool_draws (EOG_EDITOR_TOOL_ELLIPSE), "ellipse draws");
  expect (eog_editor_tool_manipulates (EOG_EDITOR_TOOL_ELLIPSE), "ellipse manipulates objects");
  expect (eog_editor_tool_has_properties (EOG_EDITOR_TOOL_ELLIPSE), "ellipse has properties");
  expect (strcmp (eog_editor_tool_name (EOG_EDITOR_TOOL_ELLIPSE), "Ellipse") == 0, "ellipse tool name");
  expect (!eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_ELLIPSE, EOG_EDITOR_TOOL_PRIMARY),
          "first ellipse click does not open properties");
  expect (tools.active == EOG_EDITOR_TOOL_ELLIPSE && !tools.popover_open, "ellipse is active");
  expect (eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_ELLIPSE, EOG_EDITOR_TOOL_PRIMARY),
          "second ellipse click opens properties");
  expect (eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_ELLIPSE, EOG_EDITOR_TOOL_SECONDARY),
          "a secondary click opens ellipse properties");
  eog_editor_tools_init (&tools);
  expect (eog_editor_tool_draws (EOG_EDITOR_TOOL_PENCIL), "pencil draws");
  expect (eog_editor_tool_manipulates (EOG_EDITOR_TOOL_PENCIL), "pencil manipulates objects");
  expect (eog_editor_tool_has_properties (EOG_EDITOR_TOOL_PENCIL), "pencil has properties");
  expect (strcmp (eog_editor_tool_name (EOG_EDITOR_TOOL_PENCIL), "Pencil") == 0, "pencil tool name");
  expect (!eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_PENCIL, EOG_EDITOR_TOOL_PRIMARY),
          "first pencil click does not open properties");
  expect (tools.active == EOG_EDITOR_TOOL_PENCIL && !tools.popover_open, "pencil is active");
  expect (eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_PENCIL, EOG_EDITOR_TOOL_PRIMARY),
          "second pencil click opens properties");
  expect (eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_PENCIL, EOG_EDITOR_TOOL_SECONDARY),
          "a secondary click opens pencil properties");
  expect (eog_editor_tool_draws (EOG_EDITOR_TOOL_TEXT), "text draws");
  expect (eog_editor_tool_manipulates (EOG_EDITOR_TOOL_TEXT), "text manipulates objects");
  expect (eog_editor_tool_has_properties (EOG_EDITOR_TOOL_TEXT), "text has properties");
  expect (strcmp (eog_editor_tool_name (EOG_EDITOR_TOOL_TEXT), "Text") == 0, "text tool name");
  expect (!eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_TEXT, EOG_EDITOR_TOOL_PRIMARY),
          "first text click activates without popover");
  expect (tools.active == EOG_EDITOR_TOOL_TEXT && !tools.popover_open, "text is active");
  expect (eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_TEXT, EOG_EDITOR_TOOL_PRIMARY),
          "second text click opens properties");
  expect (eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_TEXT, EOG_EDITOR_TOOL_SECONDARY),
          "a secondary click opens text properties");
  eog_editor_tools_init (&tools);
  expect (tools.active == EOG_EDITOR_TOOL_SELECT, "select stays the default tool");
  eog_editor_tools_init (&tools);
  expect (!eog_editor_tool_draws (EOG_EDITOR_TOOL_CROP), "crop does not draw a line");
  expect (eog_editor_tool_manipulates (EOG_EDITOR_TOOL_SELECT), "select manipulates objects");
  expect (eog_editor_tool_manipulates (EOG_EDITOR_TOOL_LINE), "line manipulates objects");
  expect (!eog_editor_tool_manipulates (EOG_EDITOR_TOOL_CROP), "crop does not use object handles");
  expect (!eog_editor_tool_has_properties (EOG_EDITOR_TOOL_SELECT), "select has no properties");
  expect (!eog_editor_tool_has_properties (EOG_EDITOR_TOOL_CROP), "crop has no properties");
  expect (eog_editor_tool_has_properties (EOG_EDITOR_TOOL_LINE), "line has properties");
  expect (!eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_LINE, EOG_EDITOR_TOOL_PRIMARY), "first line click does not open properties");
  expect (tools.active == EOG_EDITOR_TOOL_LINE && !tools.popover_open, "line is active");
  expect (eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_LINE, EOG_EDITOR_TOOL_PRIMARY), "second line click opens properties");
  expect (tools.active == EOG_EDITOR_TOOL_LINE, "the line tool stays selected");
  expect (!eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_LINE, EOG_EDITOR_TOOL_PRIMARY), "another click closes properties");
  expect (eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_LINE, EOG_EDITOR_TOOL_SECONDARY), "a secondary click opens line properties");
  expect (!eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_CROP, EOG_EDITOR_TOOL_PRIMARY), "switching to crop closes the popover");
  expect (tools.active == EOG_EDITOR_TOOL_CROP && !tools.popover_open, "crop is active");
  expect (!eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_CROP, EOG_EDITOR_TOOL_SECONDARY), "crop still has no popover");
  tools.active = EOG_EDITOR_TOOL_LINE;
  tools.popover_open = true;
  expect (eog_editor_tools_escape (&tools), "escape closes the popover first");
  expect (tools.active == EOG_EDITOR_TOOL_LINE && !tools.popover_open, "escape keeps the tool");
  expect (!eog_editor_tools_escape (&tools), "a second escape is not consumed by the popover");
  expect (eog_editor_escape_action (true, true, true, true, EOG_EDITOR_TOOL_LINE) == EOG_EDITOR_ESCAPE_POPOVER,
          "escape closes the popover first");
  expect (eog_editor_escape_action (false, true, true, true, EOG_EDITOR_TOOL_LINE) == EOG_EDITOR_ESCAPE_CANCEL,
          "escape cancels an unfinished gesture next");
  expect (eog_editor_escape_action (false, false, true, true, EOG_EDITOR_TOOL_CROP) == EOG_EDITOR_ESCAPE_CLEAR_OBJECT,
          "escape clears a selected object before the crop");
  expect (eog_editor_escape_action (false, false, false, true, EOG_EDITOR_TOOL_CROP) == EOG_EDITOR_ESCAPE_CLEAR_CROP,
          "escape clears a crop selection");
  expect (eog_editor_escape_action (false, false, false, false, EOG_EDITOR_TOOL_LINE) == EOG_EDITOR_ESCAPE_SELECT,
          "escape returns to select");
  expect (eog_editor_escape_action (false, false, false, false, EOG_EDITOR_TOOL_SELECT) == EOG_EDITOR_ESCAPE_EXIT,
          "escape leaves the editor from select");
  eog_editor_tools_init (&tools);
  expect (tools.active == EOG_EDITOR_TOOL_SELECT, "a new session starts on select again");
}

static void
test_select_editing (void)
{
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogEditorLine line;
  unsigned id = 0;
  int count = 0;

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 100, 80);
  sheet = eog_editor_sheet_new ();
  expect (eog_editor_sheet_add_line (sheet, &edit, 10, 20, 40, 20, 0xE53935, 2, &id), "select starts from an existing line");
  expect (eog_editor_sheet_find (sheet, id, &line), "the line is selected by id");
  expect (!eog_editor_sheet_can_redo (sheet), "selecting a line does not create history");
  line.x1 += 1;
  line.x2 += 1;
  expect (eog_editor_sheet_set_line (sheet, &edit, &line, TRUE), "arrow movement records one edit");
  expect (eog_editor_sheet_find (sheet, id, &line) && line.x1 == 11 && line.x2 == 41, "the line moved by one pixel");
  line.y1 += 10;
  line.y2 += 10;
  expect (eog_editor_sheet_set_line (sheet, &edit, &line, TRUE), "shift movement records one edit");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo the larger movement");
  expect (eog_editor_sheet_find (sheet, id, &line) && line.y1 == 20, "undo restores the previous position");
  line.x2 = 70;
  expect (eog_editor_sheet_set_line (sheet, &edit, &line, TRUE), "moving an endpoint records one edit");
  expect (eog_editor_sheet_find (sheet, id, &line) && line.x1 == 11 && line.x2 == 70, "the opposite endpoint stays put");
  {
    EogEditorLine before = line;
    line.x2 = 90;
    expect (eog_editor_sheet_set_line (sheet, &edit, &line, FALSE), "a preview move is not history");
    expect (eog_editor_sheet_set_line (sheet, &edit, &before, FALSE), "cancelling restores the preview");
    expect (eog_editor_sheet_find (sheet, id, &line) && line.x2 == 70, "the cancelled endpoint is restored");
    expect (eog_editor_sheet_undo (sheet, &edit), "undo still reaches the previous real edit");
  }
  expect (eog_editor_sheet_redo (sheet, &edit), "redo the endpoint edit");
  expect (eog_editor_sheet_delete_line (sheet, &edit, id), "delete the selected line");
  eog_editor_sheet_lines (sheet, &count);
  expect (count == 0, "the line is gone");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo brings the line back");
  expect (eog_editor_sheet_find (sheet, id, &line), "the deleted line is restored");
  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);
}

static void
test_colors_and_preferences (void)
{
  guint32 colors[6];
  int count = 0;
  guint32 color = 0;
  int stroke = 0;
  char *directory;
  char *editor_path;
  int palette_count = 0;

  eog_editor_colors_push (colors, &count, 0xE53935);
  eog_editor_colors_push (colors, &count, 0x1E88E5);
  eog_editor_colors_push (colors, &count, 0x43A047);
  eog_editor_colors_push (colors, &count, 0xFB8C00);
  eog_editor_colors_push (colors, &count, 0xFDD835);
  eog_editor_colors_push (colors, &count, 0x8E24AA);
  expect (count == 5, "recent colors keep five entries");
  expect (colors[0] == 0x8E24AA, "the newest color is first");
  expect (colors[4] == 0x1E88E5, "the oldest color falls off");
  eog_editor_colors_push (colors, &count, 0x43A047);
  expect (count == 5 && colors[0] == 0x43A047, "reusing a color moves it first");
  expect (colors[1] == 0x8E24AA, "the previous first color follows");
  expect (!eog_editor_color_parse ("red", &color), "a color name is not a value");
  expect (!eog_editor_color_parse ("#GG0000", &color), "invalid hex is rejected");
  expect (eog_editor_color_parse ("#e53935", &color) && color == 0xE53935, "hex colors parse");
  expect (eog_editor_palette (&palette_count)[0].rgb == 0xE53935 && palette_count == 8, "the shared palette has eight colors");

  directory = g_build_filename ("build", "editor-fixtures", "prefs", NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_get_style ("Line", &color, &stroke);
  expect (color == EOG_EDITOR_LINE_COLOR_DEFAULT && stroke == EOG_EDITOR_LINE_WIDTH_DEFAULT, "line defaults");
  eog_editor_prefs_set_style ("Line", 0xE53935, 4);
  eog_editor_prefs_set_style ("Pencil", 0x1E88E5, 2);
  eog_editor_prefs_push_recent (0xE53935);
  eog_editor_prefs_push_recent (0x1E88E5);
  eog_crop_memory_flush ();
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_get_style ("Line", &color, &stroke);
  expect (color == 0xE53935 && stroke == 4, "line preferences reload");
  eog_editor_prefs_get_style ("Pencil", &color, &stroke);
  expect (color == 0x1E88E5 && stroke == 2, "pencil preferences stay independent");
  expect (eog_editor_prefs_recent (colors, 5) == 2 && colors[0] == 0x1E88E5 && colors[1] == 0xE53935,
          "recent colors reload in order");

  editor_path = eog_crop_memory_config_path ();
  g_file_set_contents (editor_path, "[Line]\nColor=nope\nStrokeWidth=999999999999\n", -1, NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_get_style ("Line", &color, &stroke);
  expect (color == EOG_EDITOR_LINE_COLOR_DEFAULT && stroke == EOG_EDITOR_LINE_WIDTH_DEFAULT, "invalid line preferences fall back");
  eog_editor_prefs_set_style ("Line", 0x111111, 0);
  eog_editor_prefs_get_style ("Line", &color, &stroke);
  expect (stroke == EOG_EDITOR_LINE_WIDTH_DEFAULT, "a zero stroke is rejected");

  eog_crop_memory_reset_for_tests ();
  g_free (editor_path);
  g_free (directory);
}

static void
expect_near (const char *name, double actual, double expected)
{
  if (fabs (actual - expected) < 0.05) {
    passed++;
    return;
  }
  fprintf (stderr, "FAIL %s (expected %.3f, got %.3f)\n", name, expected, actual);
  failed++;
}

static void
test_line_geometry (void)
{
  double x;
  double y;
  double x1 = 10;
  double y1 = 10;
  double x2 = 30;
  double y2 = 10;
  double length;
  EogCropViewGeom view = { 100, 80, 1.0, 100, 80, 0, 0 };
  EogCropFrame frame;
  EogEditorLine lines[2];
  EogEditorLineHit hit = EOG_EDITOR_LINE_HIT_NONE;
  const double directions[8][2] = {
    { 30, 0.2 }, { 20, 20 }, { 0.2, 30 }, { -20, 20 },
    { -30, 0.2 }, { -20, -20 }, { 0.2, -30 }, { 20, -20 }
  };
  const double expected[8] = { 0, 45, 90, 135, 180, 225, 270, 315 };
  int index;

  expect (!eog_editor_line_is_drawable (4, 4, 4, 4), "a click is not a line");
  expect (eog_editor_line_is_drawable (0, 0, 10, 0), "a horizontal line is drawable");
  expect (eog_editor_line_is_drawable (0, 0, 0, 8), "a vertical line is drawable");
  expect (eog_editor_line_is_drawable (8, 4, 1, 9), "a reverse diagonal is drawable");
  expect_near ("display width at 25 percent", eog_editor_line_display_width (4, 0.25), 1.0);
  expect_near ("display width at 100 percent", eog_editor_line_display_width (4, 1.0), 4.0);
  expect_near ("display width at 400 percent", eog_editor_line_display_width (4, 4.0), 16.0);

  for (index = 0; index < 8; index++) {
    eog_editor_line_constrain (40, 40,
                               40 + directions[index][0],
                               40 + directions[index][1],
                               100, 100, &x, &y);
    expect_near ("snapped angle", eog_editor_line_angle_degrees (40, 40, x, y), expected[index]);
  }

  eog_editor_line_constrain (0, 0, 10, 100, 20, 20, &x, &y);
  expect_near ("constrained end stays on the angle", x, 0);
  expect (y <= 20.0 && y > 10.0, "constrained end stays inside the image");

  length = eog_editor_line_length (x1, y1, x2, y2);
  eog_editor_line_translate (&x1, &y1, &x2, &y2, 5, 4, 100, 100);
  expect_near ("translation keeps the length", eog_editor_line_length (x1, y1, x2, y2), length);
  expect_near ("translation keeps the direction", x2 - x1, 20);

  memset (lines, 0, sizeof lines);
  lines[0].id = 1;
  lines[0].x1 = 10;
  lines[0].y1 = 10;
  lines[0].x2 = 50;
  lines[0].y2 = 10;
  lines[0].stroke = 2;
  lines[1] = lines[0];
  lines[1].id = 2;
  lines[1].y1 = 10;
  lines[1].y2 = 40;
  lines[1].x1 = 30;
  lines[1].x2 = 30;
  eog_crop_frame_from_view (&view, &frame);
  expect (eog_editor_line_pick (lines, 2, &frame, 100, 80, 0, 0, 30, 25, &hit) == 1, "the top line is chosen");
  expect (hit == EOG_EDITOR_LINE_HIT_BODY, "the line body is hit");
  expect (eog_editor_line_pick (lines, 1, &frame, 100, 80, 0, 0, 10, 10, &hit) == 0, "the start handle is hit");
  expect (hit == EOG_EDITOR_LINE_HIT_START, "the hit is the start point");
}

static void
test_history (void)
{
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogCropRect crop = { 10, 10, 40, 30 };
  EogEditorLine line;
  unsigned first = 0;
  unsigned second = 0;

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 100, 80);
  sheet = eog_editor_sheet_new ();
  eog_editor_sheet_mark_saved (sheet);
  expect (!eog_editor_sheet_add_line (sheet, &edit, 5, 5, 5, 5, 0xE53935, 2, &first), "a cancelled line is ignored");
  expect (!eog_editor_sheet_can_undo (sheet), "a cancelled line has no history");
  expect (!eog_editor_sheet_annotations_dirty (sheet), "a cancelled line is not a modification");

  expect (eog_editor_sheet_apply_crop (sheet, &edit, &crop), "apply a crop");
  expect (eog_editor_sheet_add_line (sheet, &edit, 12, 12, 40, 20, 0xE53935, 2, &first), "draw the first line");
  expect (eog_editor_sheet_add_line (sheet, &edit, 14, 18, 30, 28, 0x1E88E5, 4, &second), "draw the second line");
  expect (eog_editor_sheet_find (sheet, second, &line), "the second line can be found");
  line.rgb = 0x43A047;
  expect (eog_editor_sheet_set_line (sheet, &edit, &line, TRUE), "change the line color");
  line.rgb = 0x43A047;
  expect (!eog_editor_sheet_set_line (sheet, &edit, &line, TRUE), "the same color is not another edit");
  eog_editor_sheet_mark_saved (sheet);
  expect (!eog_editor_sheet_annotations_dirty (sheet), "the exported annotations are clean");
  line.stroke = 8;
  expect (eog_editor_sheet_set_line (sheet, &edit, &line, TRUE), "change the stroke");
  expect (eog_editor_sheet_annotations_dirty (sheet), "a new stroke is unsaved");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo the stroke");
  expect (!eog_editor_sheet_annotations_dirty (sheet), "undo returns to the exported lines");

  expect (eog_editor_sheet_undo (sheet, &edit), "undo the color");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo the second line");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo the first line");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo the crop");
  expect (!eog_editor_sheet_has_annotations (sheet), "all lines are gone");
  expect (eog_crop_edit_working (&edit).width == 100, "the crop is gone");
  expect (eog_editor_sheet_redo (sheet, &edit), "redo the crop");
  expect (eog_crop_edit_working (&edit).width == 40, "the crop comes back");
  expect (eog_editor_sheet_redo (sheet, &edit), "redo the first line");
  expect (eog_editor_sheet_find (sheet, first, &line), "the first line comes back");
  expect (eog_editor_sheet_redo (sheet, &edit), "redo the second line");
  expect (eog_editor_sheet_redo (sheet, &edit), "redo the color");
  expect (eog_editor_sheet_find (sheet, second, &line) && line.rgb == 0x43A047, "the color comes back");

  expect (eog_editor_sheet_undo (sheet, &edit), "undo before a new edit");
  line.x1 += 3;
  line.x2 += 3;
  expect (eog_editor_sheet_set_line (sheet, &edit, &line, TRUE), "move the line");
  expect (!eog_editor_sheet_can_redo (sheet), "a new edit drops the redo branch");
  expect (eog_editor_sheet_delete_line (sheet, &edit, line.id), "delete the line");
  expect (!eog_editor_sheet_find (sheet, line.id, NULL), "the line is gone");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo the delete");
  expect (eog_editor_sheet_find (sheet, line.id, NULL), "the deleted line comes back");

  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);
}

static GdkPixbuf *
solid (int width, int height, guint8 red, guint8 green, guint8 blue, guint8 alpha)
{
  GdkPixbuf *pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8, width, height);
  guchar *pixels = gdk_pixbuf_get_pixels (pixbuf);
  int stride = gdk_pixbuf_get_rowstride (pixbuf);
  int y;
  int x;

  for (y = 0; y < height; y++) {
    for (x = 0; x < width; x++) {
      guchar *pixel = pixels + (gsize) y * (gsize) stride + (gsize) x * 4;
      pixel[0] = red;
      pixel[1] = green;
      pixel[2] = blue;
      pixel[3] = alpha;
    }
  }
  return pixbuf;
}

static void
test_compose (void)
{
  GdkPixbuf *original;
  GdkPixbuf *output;
  EogEditorLine line;
  EogCropRect full = { 0, 0, 40, 40 };
  EogCropRect narrow = { 0, 0, 40, 100 };
  guint8 before;

  memset (&line, 0, sizeof line);
  line.x1 = 5;
  line.y1 = 20;
  line.x2 = 35;
  line.y2 = 20;
  line.stroke = 4;
  line.rgb = 0xE53935;
  original = solid (40, 40, 255, 255, 255, 255);
  before = sample (original, 20, 20, 0);
  output = eog_editor_compose (original, &full, &line, 1);
  expect (gdk_pixbuf_get_width (output) == 40 && gdk_pixbuf_get_height (output) == 40, "export size ignores zoom");
  expect (sample (output, 20, 20, 0) > 180 && sample (output, 20, 20, 1) < 90, "the line is red");
  expect (sample (output, 20, 2, 0) == 255 && sample (output, 20, 2, 1) == 255, "pixels away from the line stay white");
  expect (sample (original, 20, 20, 0) == before, "the original pixbuf is unchanged");
  g_object_unref (output);

  g_object_unref (original);
  original = solid (40, 40, 0, 0, 0, 0);
  output = eog_editor_compose (original, &full, &line, 1);
  expect (sample (output, 20, 20, 3) > 200, "a line on a transparent image is opaque");
  expect (sample (output, 2, 2, 3) == 0, "transparent pixels outside the line remain empty");
  g_object_unref (output);
  g_object_unref (original);

  original = solid (100, 100, 255, 255, 255, 255);
  line.x1 = 10;
  line.y1 = 50;
  line.x2 = 90;
  line.y2 = 50;
  output = eog_editor_compose (original, &narrow, &line, 1);
  expect (gdk_pixbuf_get_width (output) == 40, "a crop limits the export");
  expect (sample (output, 20, 50, 0) > 180, "the visible part of the line is kept");
  g_object_unref (output);
  full.width = 100;
  full.height = 100;
  output = eog_editor_compose (original, &full, &line, 1);
  expect (sample (output, 80, 50, 0) > 180, "undoing the crop shows the rest of the line");
  g_object_unref (output);
  g_object_unref (original);
}

static unsigned
icon_pixel (cairo_surface_t *surface, int x, int y)
{
  unsigned char *data = cairo_image_surface_get_data (surface);
  int stride = cairo_image_surface_get_stride (surface);
  unsigned value = 0;

  memcpy (&value, data + (size_t) y * (size_t) stride + (size_t) x * 4, 4);
  return value;
}

static int
channel_differs (unsigned pixel, int red, int green, int blue)
{
  int dr = abs (((int) ((pixel >> 16) & 255)) - red);
  int dg = abs (((int) ((pixel >> 8) & 255)) - green);
  int db = abs (((int) (pixel & 255)) - blue);
  return dr > 40 || dg > 40 || db > 40;
}

static cairo_surface_t *
paint_line_icon (int width,
                 int height,
                 EogEditorIconColor foreground,
                 EogEditorIconColor background,
                 unsigned drawing_rgb)
{
  cairo_surface_t *surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
  cairo_t *cr = cairo_create (surface);

  cairo_set_source_rgba (cr, background.red, background.green, background.blue, 1);
  cairo_paint (cr);
  eog_editor_line_icon_paint (cr, width, height, &foreground, drawing_rgb);
  cairo_destroy (cr);
  cairo_surface_flush (surface);
  return surface;
}

static int
count_icon_pixels (cairo_surface_t *surface, EogEditorIconColor background)
{
  EogEditorLineIconGeometry geometry;
  int width = cairo_image_surface_get_width (surface);
  int height = cairo_image_surface_get_height (surface);
  int origin_x = (width - 20) / 2;
  int origin_y = (height - 22) / 2;
  int red = (int) (background.red * 255);
  int green = (int) (background.green * 255);
  int blue = (int) (background.blue * 255);
  int x;
  int y;
  int count = 0;

  eog_editor_line_icon_geometry (20, 22, &geometry);
  for (y = origin_y; y < origin_y + (int) geometry.strip_y; y++) {
    for (x = origin_x; x < origin_x + 20; x++) {
      if (channel_differs (icon_pixel (surface, x, y), red, green, blue))
        count++;
    }
  }
  return count;
}

static void
test_line_icon_pixels (void)
{
  EogEditorIconColor light = { 0.95, 0.95, 0.95, 1 };
  EogEditorIconColor dark = { 0.08, 0.08, 0.08, 1 };
  EogEditorIconColor accent = { 0.12, 0.35, 0.82, 1 };
  EogEditorIconColor white = { 1, 1, 1, 1 };
  EogEditorLineIconGeometry geometry;
  cairo_surface_t *dark_black;
  cairo_surface_t *dark_white;
  cairo_surface_t *light_black;
  cairo_surface_t *accent_white;
  cairo_surface_t *large;
  int width;
  int height;
  int x;
  int y;
  int outside = 0;
  int strip_differs = 0;
  int icon_differs = 0;

  eog_editor_line_icon_geometry (20, 22, &geometry);
  expect (geometry.x2 - geometry.x1 >= 14 && geometry.x2 - geometry.x1 <= 18, "the diagonal spans about 16 pixels");
  expect (geometry.x1 >= 1 && geometry.x2 <= 19 && geometry.y2 >= 1 && geometry.y1 < geometry.strip_y,
          "the diagonal stays above the color strip");
  expect (geometry.strip_width >= 18 && geometry.strip_width <= 20 && geometry.strip_height == 3,
          "the color strip is a short bar");
  expect (geometry.strip_y >= geometry.y1 + 2, "a gap separates the icon and the strip");

  dark_black = paint_line_icon (20, 22, light, dark, 0x000000);
  dark_white = paint_line_icon (20, 22, light, dark, 0xFFFFFF);
  light_black = paint_line_icon (20, 22, dark, light, 0x000000);
  accent_white = paint_line_icon (20, 22, white, accent, 0xFFFFFF);
  expect (count_icon_pixels (dark_black, dark) > 8, "the diagonal is visible on a dark background");
  expect (count_icon_pixels (light_black, light) > 8, "the diagonal is visible on a light background");
  expect (count_icon_pixels (accent_white, accent) > 8, "the diagonal is visible on an accent background");

  for (y = (int) geometry.strip_y; y < (int) (geometry.strip_y + geometry.strip_height); y++) {
    for (x = (int) geometry.strip_x; x < (int) (geometry.strip_x + geometry.strip_width); x++) {
      if (icon_pixel (dark_black, x, y) != icon_pixel (dark_white, x, y))
        strip_differs++;
    }
  }
  expect (strip_differs > 0, "the color strip changes with the drawing color");
  for (y = 0; y < (int) geometry.strip_y; y++) {
    for (x = 0; x < 20; x++) {
      if (icon_pixel (dark_black, x, y) != icon_pixel (dark_white, x, y))
        icon_differs++;
    }
  }
  expect (icon_differs == 0, "the drawing color does not change the diagonal");

  large = paint_line_icon (34, 34, light, dark, 0xE53935);
  width = 34;
  height = 34;
  for (y = 0; y < height; y++) {
    for (x = 0; x < width; x++) {
      int inside = x >= 7 && x < 27 && y >= 6 && y < 28;
      if (!inside && channel_differs (icon_pixel (large, x, y), 20, 20, 20))
        outside++;
    }
  }
  expect (outside == 0, "the icon stays inside its centered bounds");
  expect (count_icon_pixels (large, dark) > 8, "a larger button still draws the diagonal");

  {
    EogEditorIconColor faded = { 0.9, 0.9, 0.9, 0.0 };
    EogEditorIconColor readable = { 0.95, 0.95, 0.95, 0.9 };
    expect (!eog_editor_icon_foreground (&faded, &dark) && faded.alpha == 1.0, "a transparent foreground gets a fallback");
    expect (eog_editor_icon_foreground (&readable, &dark) && readable.alpha == 1.0, "a contrasting foreground stays opaque");
  }

  cairo_surface_destroy (dark_black);
  cairo_surface_destroy (dark_white);
  cairo_surface_destroy (light_black);
  cairo_surface_destroy (accent_white);
  cairo_surface_destroy (large);
}

static void
test_export_exit (void)
{
  EogEditorPendingExit pending;
  EogEditorTools tools;
  EogCropDocument document;
  EogCropEdit edit;
  EogCropRect full = { 0, 0, 40, 30 };
  EogCropRect local = { 2, 2, 10, 8 };
  EogCropRect working;
  EogCropRect loaded;
  EogEditorSheet *sheet;
  unsigned id = 0;
  guint32 color = 0;
  int stroke = 0;
  char *directory;
  EogEditorCommand commands[] = {
    EOG_EDITOR_COMMAND_COPY,
    EOG_EDITOR_COMMAND_APPLY_CROP,
    EOG_EDITOR_COMMAND_DRAW,
    EOG_EDITOR_COMMAND_EDIT,
    EOG_EDITOR_COMMAND_UNDO,
    EOG_EDITOR_COMMAND_REDO,
    EOG_EDITOR_COMMAND_SELECT_TOOL,
    EOG_EDITOR_COMMAND_CHANGE_STYLE
  };
  unsigned index;

  expect (eog_editor_export_session_action (EOG_EDITOR_EXPORT_SUCCEEDED,
                                           EOG_EDITOR_EXPORT_INDEPENDENT) == EOG_EDITOR_SESSION_LEAVE,
          "a successful export leaves the editor");
  expect (eog_editor_export_session_action (EOG_EDITOR_EXPORT_CANCELLED,
                                           EOG_EDITOR_EXPORT_INDEPENDENT) == EOG_EDITOR_SESSION_STAY,
          "a cancelled export keeps the session");
  expect (eog_editor_export_session_action (EOG_EDITOR_EXPORT_FAILED,
                                           EOG_EDITOR_EXPORT_PENDING_CLOSE) == EOG_EDITOR_SESSION_STAY,
          "a failed export keeps the session");
  expect (eog_editor_command_exits (EOG_EDITOR_COMMAND_EXPORT), "only export requests editor exit");
  for (index = 0; index < sizeof commands / sizeof commands[0]; index++)
    expect (!eog_editor_command_exits (commands[index]), "editing commands keep the editor active");

  eog_editor_pending_begin (&pending, EOG_EDITOR_EXPORT_PENDING_NAVIGATION);
  expect (eog_editor_pending_resolve (&pending, EOG_EDITOR_EXPORT_SUCCEEDED) == EOG_EDITOR_SESSION_COMPLETE_PENDING,
          "navigation completes after a successful export");
  expect (pending.completions == 1, "navigation completes once");
  expect (eog_editor_pending_resolve (&pending, EOG_EDITOR_EXPORT_SUCCEEDED) == EOG_EDITOR_SESSION_STAY,
          "navigation does not complete a second time");
  expect (pending.completions == 1, "the navigation count stays at one");

  eog_editor_pending_begin (&pending, EOG_EDITOR_EXPORT_PENDING_CLOSE);
  expect (eog_editor_pending_resolve (&pending, EOG_EDITOR_EXPORT_SUCCEEDED) == EOG_EDITOR_SESSION_COMPLETE_PENDING,
          "a pending close completes after a successful export");
  expect (pending.completions == 1, "the close completes once");
  expect (eog_editor_pending_resolve (&pending, EOG_EDITOR_EXPORT_SUCCEEDED) == EOG_EDITOR_SESSION_STAY,
          "the close does not run again");

  eog_editor_pending_begin (&pending, EOG_EDITOR_EXPORT_PENDING_CLOSE);
  expect (eog_editor_pending_resolve (&pending, EOG_EDITOR_EXPORT_CANCELLED) == EOG_EDITOR_SESSION_STAY,
          "cancelling clears a pending close");
  expect (pending.completions == 0 && !pending.active, "a cancelled close is not completed");
  eog_editor_pending_begin (&pending, EOG_EDITOR_EXPORT_PENDING_NAVIGATION);
  expect (eog_editor_pending_resolve (&pending, EOG_EDITOR_EXPORT_FAILED) == EOG_EDITOR_SESSION_STAY,
          "failure clears a pending navigation");
  expect (pending.completions == 0, "a failed navigation is not completed");

  memset (&document, 0, sizeof document);
  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 40, 30);
  eog_crop_document_set_original (&document, &full, "sample.png");
  expect (!eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "an unchanged document does not prompt");
  expect (eog_crop_edit_apply (&edit, &local), "a crop can be applied in the test");
  expect (eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "an applied crop would prompt");
  working = eog_crop_edit_working (&edit);
  eog_crop_document_commit_export (&document, &working);
  expect (!eog_crop_document_is_dirty (&document, &edit, NULL, FALSE),
          "a successful export does not prompt again");
  sheet = eog_editor_sheet_new ();
  eog_editor_sheet_mark_saved (sheet);
  expect (eog_editor_sheet_add_line (sheet, &edit, 1, 1, 8, 4, 0x112233, 2, &id), "the export test keeps its line");
  expect (eog_editor_sheet_annotations_dirty (sheet), "a new line is unsaved");
  eog_editor_sheet_mark_saved (sheet);
  expect (!eog_editor_sheet_annotations_dirty (sheet), "marking the export saved clears the prompt");
  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);
  eog_crop_document_clear (&document);

  directory = g_build_filename ("build", "editor-fixtures", "export-exit", NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_set_style ("Line", 0x112233, 6);
  loaded = (EogCropRect) { 4, 5, 12, 13 };
  eog_crop_memory_remember (&loaded);
  eog_crop_memory_flush ();
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_get_style ("Line", &color, &stroke);
  expect (color == 0x112233 && stroke == 6, "line preferences survive export");
  expect (eog_crop_memory_get (&loaded) && loaded.x == 4 && loaded.height == 13,
          "the remembered crop survives export");
  eog_crop_memory_reset_for_tests ();
  g_free (directory);

  eog_editor_tools_init (&tools);
  eog_editor_tools_click (&tools, EOG_EDITOR_TOOL_LINE, EOG_EDITOR_TOOL_PRIMARY);
  eog_editor_tools_init (&tools);
  expect (tools.active == EOG_EDITOR_TOOL_SELECT, "reactivation starts on select");
}

static void
test_export_navigation (void)
{
  EogEditorNavWatch watch;

  expect (eog_editor_export_navigation (EOG_EDITOR_EXPORT_SUCCEEDED,
                                        EOG_EDITOR_EXPORT_INDEPENDENT,
                                        true, true) == EOG_EDITOR_NAV_SELECT,
          "an existing file in the same directory is selected");
  expect (eog_editor_export_navigation (EOG_EDITOR_EXPORT_SUCCEEDED,
                                        EOG_EDITOR_EXPORT_INDEPENDENT,
                                        true, false) == EOG_EDITOR_NAV_ADD,
          "a new file in the same directory is added");
  expect (eog_editor_export_navigation (EOG_EDITOR_EXPORT_SUCCEEDED,
                                        EOG_EDITOR_EXPORT_INDEPENDENT,
                                        false, false) == EOG_EDITOR_NAV_OPEN,
          "a different directory opens a collection");
  expect (eog_editor_export_navigation (EOG_EDITOR_EXPORT_SUCCEEDED,
                                        EOG_EDITOR_EXPORT_PENDING_NAVIGATION,
                                        true, false) == EOG_EDITOR_NAV_NONE,
          "pending navigation does not open the export");
  expect (eog_editor_export_navigation (EOG_EDITOR_EXPORT_SUCCEEDED,
                                        EOG_EDITOR_EXPORT_PENDING_CLOSE,
                                        false, false) == EOG_EDITOR_NAV_NONE,
          "closing does not open the export");
  expect (eog_editor_export_navigation (EOG_EDITOR_EXPORT_CANCELLED,
                                        EOG_EDITOR_EXPORT_INDEPENDENT,
                                        true, false) == EOG_EDITOR_NAV_NONE,
          "a cancelled export does not navigate");
  expect (eog_editor_export_navigation (EOG_EDITOR_EXPORT_FAILED,
                                        EOG_EDITOR_EXPORT_INDEPENDENT,
                                        true, false) == EOG_EDITOR_NAV_NONE,
          "a failed export does not navigate");

  eog_editor_nav_watch_reset (&watch, 3);
  expect (eog_editor_nav_watch_begin (&watch), "navigation starts once");
  expect (!eog_editor_nav_watch_begin (&watch), "a second navigation request is ignored");
  expect (eog_editor_nav_watch_step (&watch), "the first attempt is allowed");
  expect (eog_editor_nav_watch_step (&watch), "the second attempt is allowed");
  expect (eog_editor_nav_watch_step (&watch), "the third attempt is allowed");
  expect (!eog_editor_nav_watch_step (&watch), "attempts stop at the limit");
  eog_editor_nav_watch_cancel (&watch);
  expect (!eog_editor_nav_watch_step (&watch), "a cancelled watch does not retry");
  eog_editor_nav_watch_reset (&watch, 2);
  expect (eog_editor_nav_watch_begin (&watch), "a watch can start after cancellation");
  eog_editor_nav_watch_finish (&watch);
  expect (!eog_editor_nav_watch_step (&watch), "a finished watch does not continue");
}

static EogEditorRect
sample_rect (double x, double y, double width, double height)
{
  EogEditorRect rect;

  memset (&rect, 0, sizeof rect);
  rect.x = x;
  rect.y = y;
  rect.width = width;
  rect.height = height;
  rect.border_rgb = 0xE53935;
  rect.fill_rgb = 0xFDD835;
  rect.stroke = 2;
  rect.mode = EOG_EDITOR_RECT_OUTLINE;
  rect.radius = 0;
  return rect;
}

static void
test_rectangle_geometry (void)
{
  double x, y, width, height;
  double sx, sy;
  EogEditorRect origin;
  EogEditorRect result;
  EogEditorRectHit hits[] = {
    EOG_EDITOR_RECT_HIT_NW, EOG_EDITOR_RECT_HIT_N, EOG_EDITOR_RECT_HIT_NE,
    EOG_EDITOR_RECT_HIT_E, EOG_EDITOR_RECT_HIT_SE, EOG_EDITOR_RECT_HIT_S,
    EOG_EDITOR_RECT_HIT_SW, EOG_EDITOR_RECT_HIT_W
  };
  double points[][2] = {
    { 40, 40 }, { 80, 40 }, { 120, 40 }, { 120, 70 },
    { 120, 100 }, { 80, 100 }, { 40, 100 }, { 40, 70 }
  };
  int index;

  eog_editor_rect_from_corners (10, 10, 30, 40, &x, &y, &width, &height);
  expect (x == 10 && y == 10 && width == 20 && height == 30, "dragging down and right");
  eog_editor_rect_from_corners (30, 40, 10, 10, &x, &y, &width, &height);
  expect (x == 10 && y == 10 && width == 20 && height == 30, "dragging up and left");
  eog_editor_rect_from_corners (30, 10, 10, 40, &x, &y, &width, &height);
  expect (x == 10 && y == 10 && width == 20 && height == 30, "dragging down and left");
  eog_editor_rect_from_corners (10, 40, 30, 10, &x, &y, &width, &height);
  expect (x == 10 && y == 10 && width == 20 && height == 30, "dragging up and right");
  expect (!eog_editor_rect_is_drawable (0, 12), "a zero-width drag is ignored");
  expect (eog_editor_rect_is_drawable (1, 1), "one pixel is a valid rectangle");

  eog_editor_rect_square (0, 0, 80, 20, 50, 40, &sx, &sy);
  eog_editor_rect_from_corners (0, 0, sx, sy, &x, &y, &width, &height);
  expect (width == height && width == 40, "a square shrinks both sides at the boundary");
  eog_editor_rect_square (90, 80, 10, 10, 100, 100, &sx, &sy);
  eog_editor_rect_from_corners (90, 80, sx, sy, &x, &y, &width, &height);
  expect (width == height && x >= 0 && y >= 0, "a square toward the origin stays inside");

  origin = sample_rect (20, 20, 30, 40);
  eog_editor_rect_resize (&origin, EOG_EDITOR_RECT_HIT_E, 10, 0, true, 200, 200, &result);
  expect (result.x == 20 && result.width == 40 && result.y == 20 && result.height == 40,
          "an east drag keeps the opposite edge");
  eog_editor_rect_resize (&origin, EOG_EDITOR_RECT_HIT_W, -8, 0, false, 200, 200, &result);
  expect (result.x + result.width == 50 && result.width == 38, "a west drag keeps the right edge");
  eog_editor_rect_resize (&origin, EOG_EDITOR_RECT_HIT_N, 0, -6, false, 200, 200, &result);
  expect (result.y + result.height == 60 && result.height == 46, "a north drag keeps the bottom edge");
  eog_editor_rect_resize (&origin, EOG_EDITOR_RECT_HIT_SE, 15, 4, true, 200, 200, &result);
  expect (result.width == result.height && result.x == 20 && result.y == 20, "shift makes a corner drag a square");
  for (index = 0; index < 8; index++) {
    EogEditorRectHit hit = eog_editor_rect_hit_handle (points[index][0], points[index][1],
                                                       40, 40, 80, 60, 400, 300);
    expect (hit == hits[index], "each resize handle is found");
  }
  expect (eog_editor_rect_hit_handle (80, 70, 40, 40, 80, 60, 400, 300) == EOG_EDITOR_RECT_HIT_NONE,
          "the interior is not a resize handle");

  origin = sample_rect (10, 10, 20, 30);
  eog_editor_rect_translate (&origin, 1, 0, 100, 80);
  expect (origin.x == 11 && origin.width == 20, "an arrow moves the rectangle by one pixel");
  eog_editor_rect_translate (&origin, 10, 0, 100, 80);
  expect (origin.x == 21 && origin.width == 20 && origin.height == 30, "shift moves the rectangle by ten pixels");
  eog_editor_rect_translate (&origin, -100, -100, 100, 80);
  expect (origin.x == 0 && origin.y == 0 && origin.width == 20, "translation stays inside the image");

  expect (eog_editor_rect_effective_radius (0, 40, 20) == 0, "a zero radius stays square");
  expect (eog_editor_rect_effective_radius (30, 40, 20) == 10, "radius is clamped to half the short side");
  origin = sample_rect (10, 10, 40, 30);
  expect (!eog_editor_rect_contains (&origin, 30, 25, 0), "an outline interior is not hit");
  expect (eog_editor_rect_contains (&origin, 30, 10, 0), "an outline border is hit");
  origin.mode = EOG_EDITOR_RECT_FILL;
  expect (eog_editor_rect_contains (&origin, 30, 25, 0), "a filled interior is hit");
  origin.mode = EOG_EDITOR_RECT_OUTLINE;
  origin.radius = 16;
  origin.x = 0;
  origin.y = 0;
  origin.width = 40;
  origin.height = 40;
  expect (!eog_editor_rect_contains (&origin, 1, 1, 0), "an empty rounded corner is not hit");
  expect (!eog_editor_rect_contains (&origin, 20, 20, 0), "a rounded outline interior is not hit");
  origin.mode = EOG_EDITOR_RECT_FILL;
  origin.radius = 16;
  expect (!eog_editor_rect_contains (&origin, 1, 1, 0), "a filled rounded corner stays empty");
  expect (eog_editor_rect_contains (&origin, 20, 4, 0), "the rounded top edge is hit");
}

static void
test_rectangle_editing (void)
{
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogEditorRect rect;
  EogEditorRect changed;
  EogEditorLine line;
  EogCropRect crop = { 10, 10, 20, 20 };
  unsigned line_id = 0;
  unsigned rect_id = 0;
  unsigned later_id = 0;
  int count = 0;
  const EogEditorItem *items;
  char *directory;
  guint32 border = 0;
  guint32 fill = 0;
  guint32 line_color = 0;
  int stroke = 0;
  int mode = 0;
  int radius = 0;
  int line_stroke = 0;

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 100, 80);
  sheet = eog_editor_sheet_new ();
  expect (eog_editor_sheet_add_line (sheet, &edit, 2, 2, 30, 8, 0x112233, 2, &line_id), "a line is stored first");
  rect = sample_rect (4, 6, 36, 24);
  rect.mode = EOG_EDITOR_RECT_BOTH;
  expect (eog_editor_sheet_add_rect (sheet, &edit, &rect, &rect_id), "a rectangle is stored above the line");
  expect (eog_editor_sheet_add_line (sheet, &edit, 8, 8, 18, 18, 0x43A047, 1, &later_id), "a later line is stored above the rectangle");
  items = eog_editor_sheet_items (sheet, &count);
  expect (count == 3 &&
          items[0].kind == EOG_EDITOR_ITEM_LINE && items[0].line.id == line_id &&
          items[1].kind == EOG_EDITOR_ITEM_RECT && items[1].rect.id == rect_id &&
          items[2].kind == EOG_EDITOR_ITEM_LINE && items[2].line.id == later_id,
          "lines and rectangles share one stacking order");

  expect (eog_editor_sheet_find_rect (sheet, rect_id, &changed), "the rectangle can be found");
  changed.border_rgb = 0x1E88E5;
  changed.fill_rgb = 0x43A047;
  changed.stroke = 4;
  changed.mode = EOG_EDITOR_RECT_FILL;
  changed.radius = 6;
  expect (eog_editor_sheet_set_rect (sheet, &edit, &changed, TRUE), "property edits record one change");
  expect (eog_editor_sheet_find_rect (sheet, rect_id, &rect) &&
          rect.border_rgb == 0x1E88E5 && rect.fill_rgb == 0x43A047 &&
          rect.mode == EOG_EDITOR_RECT_FILL && rect.radius == 6 && rect.stroke == 4,
          "the selected rectangle changes on its own");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo the property change");
  expect (eog_editor_sheet_find_rect (sheet, rect_id, &rect) && rect.border_rgb == 0xE53935 && rect.radius == 0,
          "undo restores the rectangle appearance");
  expect (eog_editor_sheet_redo (sheet, &edit), "redo the property change");
  changed.x += 3;
  changed.y += 3;
  expect (eog_editor_sheet_set_rect (sheet, &edit, &changed, TRUE), "moving the rectangle records one edit");
  expect (!eog_editor_sheet_can_redo (sheet), "a rectangle edit drops the redo branch");
  expect (eog_editor_sheet_apply_crop (sheet, &edit, &crop), "a crop is recorded with the rectangle");
  expect (eog_editor_sheet_find_rect (sheet, rect_id, &rect) && rect.width == 36,
          "cropping keeps the rectangle geometry");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo the crop");
  expect (eog_crop_edit_working (&edit).width == 100, "undoing the crop restores the hidden area");
  expect (eog_editor_sheet_find_rect (sheet, rect_id, &rect) && rect.x == changed.x,
          "the rectangle is still aligned after the crop is undone");
  expect (eog_editor_sheet_delete_rect (sheet, &edit, rect_id), "delete the rectangle");
  expect (!eog_editor_sheet_find_rect (sheet, rect_id, NULL), "the rectangle is gone");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo restores the rectangle");
  expect (eog_editor_sheet_find_rect (sheet, rect_id, &rect), "the deleted rectangle comes back");
  expect (eog_editor_sheet_find (sheet, line_id, &line) && line.rgb == 0x112233, "the line is unchanged");

  eog_editor_sheet_mark_saved (sheet);
  changed = rect;
  changed.stroke = 8;
  expect (eog_editor_sheet_set_rect (sheet, &edit, &changed, TRUE), "another property change");
  expect (eog_editor_sheet_annotations_dirty (sheet), "a rectangle change marks the document dirty");
  eog_editor_sheet_mark_saved (sheet);
  expect (!eog_editor_sheet_annotations_dirty (sheet), "saving includes the rectangle");

  directory = g_build_filename ("build", "editor-fixtures", "rectangle", NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_set_style ("Line", 0x112233, 7);
  eog_editor_prefs_set_rectangle (0x1E88E5, 0xFDD835, 4, EOG_EDITOR_RECT_BOTH, 9);
  eog_crop_memory_flush ();
  eog_editor_prefs_get_style ("Line", &line_color, &line_stroke);
  expect (line_color == 0x112233 && line_stroke == 7, "rectangle preferences do not change the line");
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_get_rectangle (&border, &fill, &stroke, &mode, &radius);
  eog_editor_prefs_get_style ("Line", &line_color, &line_stroke);
  expect (border == 0x1E88E5 && fill == 0xFDD835 && stroke == 4 &&
          mode == EOG_EDITOR_RECT_BOTH && radius == 9,
          "rectangle preferences are restored");
  expect (line_color == 0x112233 && line_stroke == 7, "line preferences stay independent");
  eog_crop_memory_reset_for_tests ();
  g_free (directory);

  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);
}

static int
near_color (GdkPixbuf *pixbuf, int x, int y, guint8 red, guint8 green, guint8 blue)
{
  int dr = (int) sample (pixbuf, x, y, 0) - red;
  int dg = (int) sample (pixbuf, x, y, 1) - green;
  int db = (int) sample (pixbuf, x, y, 2) - blue;
  if (dr < 0)
    dr = -dr;
  if (dg < 0)
    dg = -dg;
  if (db < 0)
    db = -db;
  return dr < 18 && dg < 18 && db < 18;
}

static void
test_rectangle_pixels (void)
{
  GdkPixbuf *source;
  GdkPixbuf *output;
  GdkPixbuf *loaded;
  EogCropRect bounds = { 0, 0, 40, 30 };
  EogEditorItem items[1];
  EogEditorRect rect;
  cairo_surface_t *surface;
  cairo_t *cr;
  gchar *bytes = NULL;
  gsize length = 0;
  char *directory;
  char *png_path;
  char *jpeg_path;
  int outside = 0;
  int x;
  int y;

  source = solid (40, 30, 20, 40, 180, 255);
  memset (items, 0, sizeof items);
  rect = sample_rect (8, 6, 20, 16);
  rect.mode = EOG_EDITOR_RECT_OUTLINE;
  items[0].kind = EOG_EDITOR_ITEM_RECT;
  items[0].rect = rect;
  output = eog_editor_compose_items (source, &bounds, items, 1);
  expect (output != NULL && gdk_pixbuf_get_width (output) == 40 && gdk_pixbuf_get_height (output) == 30,
          "rectangle output keeps the image size");
  expect (near_color (output, 18, 14, 20, 40, 180), "an outline leaves the interior unchanged");
  expect (near_color (output, 0, 0, 20, 40, 180), "pixels outside the rectangle stay unchanged");
  expect (!near_color (output, 18, 6, 20, 40, 180), "the outline border is painted");
  g_object_unref (output);

  rect.mode = EOG_EDITOR_RECT_FILL;
  items[0].rect = rect;
  output = eog_editor_compose_items (source, &bounds, items, 1);
  expect (near_color (output, 18, 14, 253, 216, 53), "fill mode paints the interior");
  expect (near_color (output, 0, 0, 20, 40, 180), "fill mode leaves the surrounding pixels");
  g_object_unref (output);

  rect.mode = EOG_EDITOR_RECT_BOTH;
  rect.border_rgb = 0xE53935;
  rect.fill_rgb = 0xFDD835;
  items[0].rect = rect;
  output = eog_editor_compose_items (source, &bounds, items, 1);
  expect (near_color (output, 18, 14, 253, 216, 53), "outline and fill keeps an independent fill");
  expect (!near_color (output, 18, 6, 253, 216, 53), "outline and fill paints the border");

  {
    char *cwd = g_get_current_dir ();
    directory = g_build_filename (cwd, "build", "editor-fixtures", "rectangle-pixels", NULL);
    g_free (cwd);
  }
  g_mkdir_with_parents (directory, 0700);
  png_path = g_build_filename (directory, "rect.png", NULL);
  jpeg_path = g_build_filename (directory, "rect.jpg", NULL);
  expect (eog_crop_save_encode_buffer (output, EOG_CROP_FORMAT_PNG, &bytes, &length, NULL), "png encoding accepts the rectangle");
  expect (eog_crop_save_write_bytes (png_path, (const guint8 *) bytes, length, NULL, NULL, NULL), "png writing accepts the rectangle");
  g_free (bytes);
  bytes = NULL;
  loaded = gdk_pixbuf_new_from_file (png_path, NULL);
  expect (loaded != NULL && gdk_pixbuf_get_width (loaded) == 40 && near_color (loaded, 18, 14, 253, 216, 53),
          "the png contains the rectangle fill");
  if (loaded != NULL)
    g_object_unref (loaded);
  expect (eog_crop_save_encode_buffer (output, EOG_CROP_FORMAT_JPEG, &bytes, &length, NULL), "jpeg encoding accepts the rectangle");
  expect (eog_crop_save_write_bytes (jpeg_path, (const guint8 *) bytes, length, NULL, NULL, NULL), "jpeg writing accepts the rectangle");
  g_free (bytes);
  loaded = gdk_pixbuf_new_from_file (jpeg_path, NULL);
  expect (loaded != NULL && near_color (loaded, 18, 14, 253, 216, 53), "the jpeg contains the rectangle fill");
  if (loaded != NULL)
    g_object_unref (loaded);
  g_object_unref (output);
  g_free (png_path);
  g_free (jpeg_path);
  g_free (directory);

  g_object_unref (source);
  source = solid (40, 30, 0, 0, 0, 0);
  rect = sample_rect (8, 6, 12, 10);
  rect.mode = EOG_EDITOR_RECT_FILL;
  items[0].rect = rect;
  output = eog_editor_compose_items (source, &bounds, items, 1);
  expect (sample (output, 0, 0, 3) == 0, "transparent pixels outside the rectangle stay transparent");
  expect (sample (output, 14, 11, 3) == 255, "the filled rectangle is opaque");
  g_object_unref (output);
  g_object_unref (source);

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 30, 30);
  cr = cairo_create (surface);
  eog_editor_rect_paint (cr, 8, 8, 4, 4, 0, 10, EOG_EDITOR_RECT_OUTLINE, 0xE53935, 0xFDD835);
  cairo_destroy (cr);
  cairo_surface_flush (surface);
  for (y = 0; y < 30; y++) {
    for (x = 0; x < 30; x++) {
      guint32 pixel = ((guint32 *) (cairo_image_surface_get_data (surface) +
                                     y * cairo_image_surface_get_stride (surface)))[x];
      int inside = x >= 8 && x < 12 && y >= 8 && y < 12;
      if (!inside && pixel != 0)
        outside++;
    }
  }
  expect (outside == 0, "a thick stroke stays inside a small rectangle");
  cairo_surface_destroy (surface);
}

static EogEditorEllipse
sample_ellipse (double x, double y, double width, double height)
{
  EogEditorEllipse ellipse;

  memset (&ellipse, 0, sizeof ellipse);
  ellipse.x = x;
  ellipse.y = y;
  ellipse.width = width;
  ellipse.height = height;
  ellipse.border_rgb = 0xE53935;
  ellipse.fill_rgb = 0xFDD835;
  ellipse.stroke = 2;
  ellipse.mode = EOG_EDITOR_RECT_OUTLINE;
  return ellipse;
}

static int
surface_alpha (cairo_surface_t *surface, int x, int y)
{
  unsigned char *row = cairo_image_surface_get_data (surface) +
                       (gsize) y * (gsize) cairo_image_surface_get_stride (surface);
  guint32 pixel = ((guint32 *) row)[x];

  return (int) ((pixel >> 24) & 255);
}

static int
alpha_run (cairo_surface_t *surface, int fixed, int start, int end, int vertical)
{
  int count = 0;
  int index;

  for (index = start; index < end; index++) {
    int alpha = vertical ? surface_alpha (surface, fixed, index)
                         : surface_alpha (surface, index, fixed);
    if (alpha > 20)
      count++;
  }
  return count;
}

static int
top_visible_item (const EogEditorItem *items, int count, double x, double y, double tolerance)
{
  int index;

  for (index = count - 1; index >= 0; index--) {
    if (items[index].kind == EOG_EDITOR_ITEM_ELLIPSE &&
        eog_editor_ellipse_contains (&items[index].ellipse, x, y, tolerance))
      return index;
    if (items[index].kind == EOG_EDITOR_ITEM_RECT &&
        eog_editor_rect_contains (&items[index].rect, x, y, tolerance))
      return index;
  }
  return -1;
}

static void
test_ellipse (void)
{
  double x, y, width, height;
  double sx, sy;
  EogEditorEllipse origin;
  EogEditorEllipse result;
  EogEditorEllipse changed;
  EogEditorRectHit hits[] = {
    EOG_EDITOR_RECT_HIT_NW, EOG_EDITOR_RECT_HIT_N, EOG_EDITOR_RECT_HIT_NE,
    EOG_EDITOR_RECT_HIT_E, EOG_EDITOR_RECT_HIT_SE, EOG_EDITOR_RECT_HIT_S,
    EOG_EDITOR_RECT_HIT_SW, EOG_EDITOR_RECT_HIT_W
  };
  double points[][2] = {
    { 40, 40 }, { 80, 40 }, { 120, 40 }, { 120, 70 },
    { 120, 100 }, { 80, 100 }, { 40, 100 }, { 40, 70 }
  };
  int index;
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogEditorItem stack[3];
  EogEditorRect behind;
  EogCropRect crop = { 10, 10, 40, 40 };
  EogCropRect full = { 0, 0, 80, 60 };
  unsigned line_id = 0;
  unsigned rect_id = 0;
  unsigned ellipse_id = 0;
  int count = 0;
  const EogEditorItem *items;
  GdkPixbuf *source;
  GdkPixbuf *output;
  cairo_surface_t *surface;
  cairo_t *cr;
  int vertical_run;
  int horizontal_run;
  int outside;
  char *directory;
  char *path;
  char *text = NULL;
  guint32 border = 0;
  guint32 fill = 0;
  guint32 line_color = 0;
  guint32 rect_border = 0;
  guint32 rect_fill = 0;
  int stroke = 0;
  int mode = 0;
  int radius = 0;
  int line_stroke = 0;
  int rect_stroke = 0;
  int rect_mode = 0;

  eog_editor_ellipse_from_corners (10, 20, 40, 50, &x, &y, &width, &height);
  expect (x == 10 && y == 20 && width == 30 && height == 30, "dragging down and right");
  eog_editor_ellipse_from_corners (40, 50, 10, 20, &x, &y, &width, &height);
  expect (x == 10 && y == 20 && width == 30 && height == 30, "dragging up and left");
  eog_editor_ellipse_from_corners (40, 20, 10, 50, &x, &y, &width, &height);
  expect (x == 10 && y == 20 && width == 30 && height == 30, "dragging down and left");
  eog_editor_ellipse_from_corners (10, 50, 40, 20, &x, &y, &width, &height);
  expect (x == 10 && y == 20 && width == 30 && height == 30, "dragging up and right");
  expect (!eog_editor_ellipse_is_drawable (0, 12), "a zero-area ellipse is ignored");
  expect (eog_editor_ellipse_is_drawable (1, 1), "one pixel is a valid ellipse");

  eog_editor_ellipse_square (0, 0, 80, 20, 50, 40, &sx, &sy);
  eog_editor_ellipse_from_corners (0, 0, sx, sy, &x, &y, &width, &height);
  expect (width == height && width == 40, "a circle shrinks both sides at the boundary");
  eog_editor_ellipse_square (90, 10, 200, 80, 100, 100, &sx, &sy);
  eog_editor_ellipse_from_corners (90, 10, sx, sy, &x, &y, &width, &height);
  expect (width == height && width == 10 && x == 90, "a circle keeps the anchor and equal sides");

  origin = sample_ellipse (20, 20, 30, 40);
  eog_editor_ellipse_resize (&origin, EOG_EDITOR_RECT_HIT_E, 10, 0, false, 200, 200, &result);
  expect (result.x == 20 && result.width == 40 && result.height == 40, "an east drag keeps the opposite edge");
  eog_editor_ellipse_resize (&origin, EOG_EDITOR_RECT_HIT_W, -8, 0, false, 200, 200, &result);
  expect (result.x + result.width == 50 && result.width == 38 && result.height == 40, "a west drag keeps the right edge");
  eog_editor_ellipse_resize (&origin, EOG_EDITOR_RECT_HIT_N, 0, -6, false, 200, 200, &result);
  expect (result.y + result.height == 60 && result.height == 46 && result.width == 30, "a north drag keeps the bottom edge");
  eog_editor_ellipse_resize (&origin, EOG_EDITOR_RECT_HIT_S, 0, 5, false, 200, 200, &result);
  expect (result.y == 20 && result.height == 45 && result.width == 30, "a south drag keeps the top edge");
  eog_editor_ellipse_resize (&origin, EOG_EDITOR_RECT_HIT_SE, 15, 4, true, 200, 200, &result);
  expect (result.width == result.height && result.x == 20 && result.y == 20, "shift makes a corner drag a circle");
  eog_editor_ellipse_resize (&origin, EOG_EDITOR_RECT_HIT_E, -100, 0, false, 200, 200, &result);
  expect (result.width >= 1.0 && result.height == 40, "a resize keeps a positive width");
  for (index = 0; index < 8; index++) {
    EogEditorRectHit hit = eog_editor_rect_hit_handle (points[index][0], points[index][1],
                                                       40, 40, 80, 60, 400, 300);
    expect (hit == hits[index], "each ellipse resize handle is found");
  }

  origin = sample_ellipse (10, 10, 20, 30);
  eog_editor_ellipse_translate (&origin, 1, 0, 100, 80);
  expect (origin.x == 11 && origin.width == 20 && origin.height == 30, "an arrow moves the ellipse by one pixel");
  eog_editor_ellipse_translate (&origin, 10, 0, 100, 80);
  expect (origin.x == 21 && origin.width == 20 && origin.height == 30, "shift moves the ellipse by ten pixels");
  eog_editor_ellipse_translate (&origin, -100, -100, 100, 80);
  expect (origin.x == 0 && origin.y == 0 && origin.width == 20 && origin.height == 30,
          "translation keeps the ellipse size");

  origin = sample_ellipse (0, 0, 40, 40);
  expect (!eog_editor_ellipse_contains (&origin, 20, 20, 0), "an outline interior is not hit");
  expect (eog_editor_ellipse_contains (&origin, 20, 1, 0), "an outline border is hit");
  expect (!eog_editor_ellipse_contains (&origin, 1, 1, 0), "an empty bounding-box corner is not hit");
  expect (!eog_editor_ellipse_contains (&origin, 42, 20, 0), "a point outside a tight tolerance misses");
  expect (eog_editor_ellipse_contains (&origin, 42, 20, 4), "a wider zoom tolerance hits a thin border");
  origin.mode = EOG_EDITOR_RECT_FILL;
  expect (eog_editor_ellipse_contains (&origin, 20, 20, 0), "a filled interior is hit");
  expect (!eog_editor_ellipse_contains (&origin, 1, 1, 0), "a filled ellipse ignores its bounding-box corner");
  origin = sample_ellipse (0, 0, 80, 4);
  origin.mode = EOG_EDITOR_RECT_FILL;
  expect (eog_editor_ellipse_contains (&origin, 40, 2, 0), "a very flat ellipse is hit through its center");
  expect (!eog_editor_ellipse_contains (&origin, 1, 0, 0), "a flat ellipse ignores a bounding-box corner");
  origin = sample_ellipse (0, 0, 4, 80);
  origin.mode = EOG_EDITOR_RECT_FILL;
  expect (eog_editor_ellipse_contains (&origin, 2, 40, 0), "a very narrow ellipse is hit through its center");
  origin = sample_ellipse (0, 0, 8, 6);
  origin.stroke = 10;
  expect (eog_editor_ellipse_contains (&origin, 4, 3, 0), "a thick stroke on a small ellipse is selectable");
  expect (!eog_editor_ellipse_contains (&origin, 0, 0, 0), "a thick small ellipse still misses its corner");

  memset (stack, 0, sizeof stack);
  behind = sample_rect (0, 0, 40, 40);
  behind.mode = EOG_EDITOR_RECT_FILL;
  stack[0].kind = EOG_EDITOR_ITEM_RECT;
  stack[0].rect = behind;
  stack[1].kind = EOG_EDITOR_ITEM_ELLIPSE;
  stack[1].ellipse = sample_ellipse (0, 0, 40, 40);
  expect (top_visible_item (stack, 2, 20, 20, 0) == 0, "an outline interior selects the object behind");
  expect (top_visible_item (stack, 2, 20, 1, 0) == 1, "the topmost outline is selected");
  expect (top_visible_item (stack, 2, 1, 1, 0) == 0, "a bounding-box corner selects the object behind");
  stack[1].ellipse.mode = EOG_EDITOR_RECT_FILL;
  expect (top_visible_item (stack, 2, 20, 20, 0) == 1, "a filled ellipse covers the object behind");
  expect (top_visible_item (stack, 2, 1, 1, 0) == 0, "a filled ellipse does not cover its empty corner");

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 140, 120);
  cr = cairo_create (surface);
  eog_editor_ellipse_paint (cr, 20, 30, 80, 16, 6, EOG_EDITOR_RECT_OUTLINE, 0xE53935, 0xFDD835);
  eog_editor_ellipse_paint (cr, 30, 20, 16, 80, 6, EOG_EDITOR_RECT_OUTLINE, 0xE53935, 0xFDD835);
  cairo_destroy (cr);
  cairo_surface_flush (surface);
  /* Measure the stroke where the curve is gentle. A chord through the sharp
   * tip of a flat ellipse is longer than the stroke width because the
   * radius of curvature is smaller than the stroke. */
  vertical_run = alpha_run (surface, 60, 28, 39, 1);
  horizontal_run = alpha_run (surface, 60, 18, 39, 0);
  expect (vertical_run >= 5 && vertical_run <= 8, "the vertical stroke of a wide ellipse stays near the requested width");
  expect (horizontal_run >= 5 && horizontal_run <= 8, "the horizontal stroke of a tall ellipse stays near the requested width");
  expect (vertical_run - horizontal_run < 3 && horizontal_run - vertical_run < 3,
          "stroke thickness stays uniform on an elongated ellipse");
  expect (surface_alpha (surface, 60, 38) < 20, "an outline ellipse leaves its interior empty");
  expect (surface_alpha (surface, 4, 38) == 0, "pixels outside the ellipse stay clear");
  cairo_surface_destroy (surface);

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 24, 24);
  cr = cairo_create (surface);
  eog_editor_ellipse_paint (cr, 4, 6, 8, 6, 10, EOG_EDITOR_RECT_OUTLINE, 0xE53935, 0xFDD835);
  cairo_destroy (cr);
  cairo_surface_flush (surface);
  outside = 0;
  for (y = 0; y < 24; y++) {
    for (x = 0; x < 24; x++) {
      int inside = x >= 3 && x <= 13 && y >= 5 && y <= 13;
      if (!inside && surface_alpha (surface, (int) x, (int) y) > 0)
        outside++;
    }
  }
  expect (outside == 0, "a thick stroke on a small ellipse stays inside its bounds");
  expect (surface_alpha (surface, 8, 9) > 20, "a thick stroke still paints the small ellipse");
  cairo_surface_destroy (surface);

  source = solid (80, 60, 20, 40, 180, 255);
  memset (stack, 0, sizeof stack);
  stack[0].kind = EOG_EDITOR_ITEM_RECT;
  stack[0].rect = sample_rect (8, 8, 30, 24);
  stack[0].rect.mode = EOG_EDITOR_RECT_FILL;
  stack[0].rect.fill_rgb = 0xE53935;
  stack[1].kind = EOG_EDITOR_ITEM_ELLIPSE;
  stack[1].ellipse = sample_ellipse (18, 14, 28, 20);
  stack[1].ellipse.mode = EOG_EDITOR_RECT_FILL;
  stack[1].ellipse.fill_rgb = 0xFDD835;
  stack[2].kind = EOG_EDITOR_ITEM_LINE;
  stack[2].line.x1 = 30;
  stack[2].line.y1 = 4;
  stack[2].line.x2 = 30;
  stack[2].line.y2 = 50;
  stack[2].line.stroke = 3;
  stack[2].line.rgb = 0x1E88E5;
  output = eog_editor_compose_items (source, &full, stack, 3);
  expect (near_color (output, 12, 16, 229, 57, 53), "a lower rectangle stays visible beside the ellipse");
  expect (near_color (output, 40, 24, 253, 216, 53), "the ellipse is painted above the rectangle");
  expect (near_color (output, 30, 24, 30, 136, 229), "the line is painted above the ellipse");
  expect (near_color (output, 2, 2, 20, 40, 180), "pixels outside the annotations stay unchanged");
  g_object_unref (output);

  stack[0].kind = EOG_EDITOR_ITEM_ELLIPSE;
  stack[0].ellipse = sample_ellipse (8, 8, 24, 18);
  stack[0].ellipse.mode = EOG_EDITOR_RECT_BOTH;
  output = eog_editor_compose_items (source, &full, stack, 1);
  expect (near_color (output, 20, 17, 253, 216, 53), "outline and fill keeps an independent fill");
  expect (!near_color (output, 20, 8, 253, 216, 53), "outline and fill paints the border");
  g_object_unref (output);
  g_object_unref (source);

  source = solid (40, 30, 0, 0, 0, 0);
  memset (stack, 0, sizeof stack);
  stack[0].kind = EOG_EDITOR_ITEM_ELLIPSE;
  stack[0].ellipse = sample_ellipse (8, 6, 20, 16);
  stack[0].ellipse.mode = EOG_EDITOR_RECT_FILL;
  full.x = 0;
  full.y = 0;
  full.width = 40;
  full.height = 30;
  output = eog_editor_compose_items (source, &full, stack, 1);
  expect (sample (output, 0, 0, 3) == 0, "transparent pixels outside the ellipse stay transparent");
  expect (sample (output, 18, 14, 3) == 255, "the filled ellipse is opaque in the clipboard image");
  g_object_unref (output);
  g_object_unref (source);

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 100, 80);
  sheet = eog_editor_sheet_new ();
  expect (eog_editor_sheet_add_line (sheet, &edit, 2, 2, 20, 8, 0x112233, 2, &line_id), "history starts with a line");
  behind = sample_rect (4, 6, 20, 16);
  expect (eog_editor_sheet_add_rect (sheet, &edit, &behind, &rect_id), "history stores a rectangle");
  origin = sample_ellipse (12, 14, 24, 18);
  expect (eog_editor_sheet_add_ellipse (sheet, &edit, &origin, &ellipse_id), "history stores an ellipse");
  items = eog_editor_sheet_items (sheet, &count);
  expect (count == 3 && items[2].kind == EOG_EDITOR_ITEM_ELLIPSE && items[2].ellipse.id == ellipse_id,
          "the ellipse is above the rectangle in creation order");
  changed = origin;
  changed.id = ellipse_id;
  changed.border_rgb = 0x1E88E5;
  changed.fill_rgb = 0x43A047;
  changed.stroke = 6;
  changed.mode = EOG_EDITOR_RECT_BOTH;
  expect (eog_editor_sheet_set_ellipse (sheet, &edit, &changed, TRUE), "ellipse property edits record one change");
  expect (!eog_editor_sheet_set_ellipse (sheet, &edit, &changed, TRUE), "an unchanged ellipse writes no history");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo the ellipse property change");
  expect (eog_editor_sheet_find_ellipse (sheet, ellipse_id, &result) && result.border_rgb == 0xE53935,
          "undo restores the ellipse border");
  expect (eog_editor_sheet_redo (sheet, &edit), "redo the ellipse property change");
  expect (eog_editor_sheet_find_ellipse (sheet, ellipse_id, &result) && result.stroke == 6 &&
          result.mode == EOG_EDITOR_RECT_BOTH && result.fill_rgb == 0x43A047,
          "redo restores the ellipse properties");
  expect (eog_editor_sheet_delete_ellipse (sheet, &edit, ellipse_id), "delete the ellipse");
  expect (!eog_editor_sheet_find_ellipse (sheet, ellipse_id, NULL), "the ellipse is gone");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo restores the ellipse");
  expect (eog_editor_sheet_find_ellipse (sheet, ellipse_id, &result) && result.width == 24,
          "the deleted ellipse comes back");
  expect (eog_editor_sheet_find_rect (sheet, rect_id, &behind) && behind.border_rgb == 0xE53935,
          "ellipse edits leave the rectangle alone");
  expect (eog_editor_sheet_apply_crop (sheet, &edit, &crop), "a crop is stored with the ellipse");
  expect (eog_editor_sheet_find_ellipse (sheet, ellipse_id, &result) && result.x == 12 && result.width == 24,
          "cropping keeps the ellipse geometry");
  expect (eog_editor_sheet_undo (sheet, &edit), "undo the crop");
  expect (eog_crop_edit_working (&edit).width == 100, "undoing the crop restores the hidden ellipse area");
  expect (eog_editor_sheet_undo (sheet, &edit) && eog_editor_sheet_undo (sheet, &edit) &&
          eog_editor_sheet_undo (sheet, &edit), "undo walks ellipse, rectangle, and line");
  expect (!eog_editor_sheet_find_ellipse (sheet, ellipse_id, NULL), "the ellipse is undone");
  expect (eog_editor_sheet_redo (sheet, &edit) && eog_editor_sheet_redo (sheet, &edit) &&
          eog_editor_sheet_redo (sheet, &edit), "redo restores the mixed stack");
  expect (eog_editor_sheet_find (sheet, line_id, NULL) &&
          eog_editor_sheet_find_rect (sheet, rect_id, NULL) &&
          eog_editor_sheet_find_ellipse (sheet, ellipse_id, NULL),
          "line, rectangle, and ellipse are all restored");

  directory = g_build_filename ("build", "editor-fixtures", "ellipse", NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_set_style ("Line", 0x112233, 7);
  eog_editor_prefs_set_rectangle (0x1E88E5, 0x43A047, 4, EOG_EDITOR_RECT_BOTH, 9);
  eog_editor_prefs_set_ellipse (0x8E24AA, 0xFDD835, 5, EOG_EDITOR_RECT_FILL);
  eog_editor_prefs_push_recent (0x8E24AA);
  eog_editor_prefs_push_recent (0xFDD835);
  eog_crop_memory_flush ();
  path = eog_crop_memory_config_path ();
  g_file_get_contents (path, &text, NULL, NULL);
  expect (text != NULL && strstr (text, "[Ellipse]") != NULL, "ellipse preferences use the Ellipse group");
  if (text != NULL) {
    char *group = strstr (text, "[Ellipse]");
    char *next_group = group != NULL ? strchr (group + 1, '[') : NULL;
    char saved = 0;
    if (next_group != NULL) {
      saved = *next_group;
      *next_group = '\0';
    }
    expect (group != NULL && strstr (group, "CornerRadius") == NULL, "ellipse preferences omit corner radius");
    expect (group != NULL && strstr (group, "BorderColor=#8E24AA") != NULL, "the ellipse border is stored");
    if (next_group != NULL)
      *next_group = saved;
  }
  g_free (text);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_get_ellipse (&border, &fill, &stroke, &mode);
  eog_editor_prefs_get_rectangle (&rect_border, &rect_fill, &rect_stroke, &rect_mode, &radius);
  eog_editor_prefs_get_style ("Line", &line_color, &line_stroke);
  expect (border == 0x8E24AA && fill == 0xFDD835 && stroke == 5 && mode == EOG_EDITOR_RECT_FILL,
          "ellipse preferences are restored");
  expect (rect_border == 0x1E88E5 && rect_fill == 0x43A047 && rect_stroke == 4 &&
          rect_mode == EOG_EDITOR_RECT_BOTH && radius == 9,
          "ellipse preferences do not change the rectangle");
  expect (line_color == 0x112233 && line_stroke == 7, "ellipse preferences do not change the line");
  {
    guint32 recent[2];
    expect (eog_editor_prefs_recent (recent, 2) == 2 && recent[0] == 0xFDD835 && recent[1] == 0x8E24AA,
            "ellipse colors join the shared recent list");
  }
  eog_crop_memory_reset_for_tests ();
  g_free (path);
  g_free (directory);
  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);
}

static EogEditorPencilPoints *
make_points (const double *xy, int count, const int *breaks, int break_count)
{
  EogEditorPencilPoints *points = eog_editor_pencil_points_new ();
  int index;
  int next_break = 0;

  for (index = 0; index < count; index++) {
    if (next_break < break_count && breaks[next_break] == index) {
      eog_editor_pencil_points_begin_subpath (points);
      next_break++;
    } else if (index == 0)
      eog_editor_pencil_points_begin_subpath (points);
    eog_editor_pencil_points_append (points, xy[index * 2], xy[index * 2 + 1]);
  }
  return points;
}

static void
test_pencil (void)
{
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogEditorPencilPoints *points;
  EogEditorPencil stroke;
  EogEditorPencil found;
  EogEditorPencil moved;
  EogEditorPencil resized;
  EogCropRect full;
  EogCropRect crop;
  GdkPixbuf *source;
  GdkPixbuf *output;
  unsigned id = 0;
  unsigned rect_id = 0;
  unsigned ellipse_id = 0;
  int index;
  double x, y, width, height;
  char *directory;
  char *path;
  guint32 color;
  int stroke_width;
  int smoothing;
  double long_xy[4000];
  const double dot_xy[] = { 20.0, 20.0 };
  const double line_xy[] = { 10.0, 10.0, 40.0, 10.0 };
  const double vert_xy[] = { 15.0, 5.0, 15.0, 45.0 };
  const double diag_xy[] = { 5.0, 5.0, 35.0, 35.0 };
  const double closed_xy[] = { 10.0, 10.0, 30.0, 10.0, 30.0, 30.0, 10.0, 30.0, 10.0, 10.0 };
  const double cross_xy[] = { 10.0, 10.0, 40.0, 40.0, 40.0, 10.0, 10.0, 40.0 };
  const double leave_xy[] = { 10.0, 20.0, 20.0, 20.0, 50.0, 20.0, 60.0, 20.0 };
  const int leave_breaks[] = { 0, 2 };
  EogEditorItem stack[4];
  EogEditorRect rect;

  points = eog_editor_pencil_points_new ();
  eog_editor_pencil_points_begin_subpath (points);
  expect (eog_editor_pencil_points_append (points, 12.0, 18.0), "dot accepts the first sample");
  expect (eog_editor_pencil_points_append (points, 12.0, 18.0), "identical samples are ignored safely");
  expect (points->count == 1, "a single click stores one point");
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0xE53935, 4, EOG_EDITOR_PENCIL_SMOOTH_NONE);
  expect (eog_editor_pencil_is_dot (&stroke), "one point is a dot");
  expect (eog_editor_pencil_contains (&stroke, 12.0, 18.0, 0.5), "a dot is selectable at its center");
  expect (!eog_editor_pencil_contains (&stroke, 30.0, 30.0, 0.5), "empty space near a dot misses");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);

  points = make_points (line_xy, 2, NULL, 0);
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0x1E88E5, 4, EOG_EDITOR_PENCIL_SMOOTH_NONE);
  expect (eog_editor_pencil_contains (&stroke, 25.0, 10.0, 1.0), "a horizontal stroke hits along the path");
  expect (!eog_editor_pencil_contains (&stroke, 25.0, 25.0, 1.0), "empty bbox interior misses");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);

  points = make_points (vert_xy, 2, NULL, 0);
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0x43A047, 3, EOG_EDITOR_PENCIL_SMOOTH_LOW);
  expect (eog_editor_pencil_contains (&stroke, 15.0, 25.0, 1.0), "a vertical stroke hits along the path");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);

  points = make_points (diag_xy, 2, NULL, 0);
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0xFB8C00, 2, EOG_EDITOR_PENCIL_SMOOTH_MEDIUM);
  expect (eog_editor_pencil_contains (&stroke, 20.0, 20.0, 1.5), "a diagonal stroke hits along the path");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);

  points = make_points (closed_xy, 5, NULL, 0);
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0x8E24AA, 2, EOG_EDITOR_PENCIL_SMOOTH_HIGH);
  expect (eog_editor_pencil_contains (&stroke, 20.0, 10.0, 1.0), "a closed path hits on its edge");
  expect (!eog_editor_pencil_contains (&stroke, 20.0, 20.0, 0.5), "closed-path interior misses");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);

  points = make_points (cross_xy, 4, NULL, 0);
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0x000000, 2, EOG_EDITOR_PENCIL_SMOOTH_NONE);
  expect (eog_editor_pencil_is_drawable (&stroke), "self-intersecting paths stay drawable");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);

  points = make_points (leave_xy, 4, leave_breaks, 2);
  expect (points->subpath_count == 2, "leave and re-enter creates a second subpath");
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0xE53935, 2, EOG_EDITOR_PENCIL_SMOOTH_NONE);
  expect (!eog_editor_pencil_contains (&stroke, 35.0, 20.0, 0.5),
          "a gap between subpaths does not create a connecting hit");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);

  {
    const double noisy[] = {
      0.0, 0.0, 1.0, 0.1, 2.0, -0.1, 3.0, 0.05, 4.0, 0.0,
      5.0, 1.0, 5.1, 2.0, 5.0, 3.0, 4.0, 4.0, 3.0, 4.1, 2.0, 4.0, 1.0, 4.0, 0.0, 4.0
    };
    cairo_surface_t *surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 1, 1);
    cairo_t *cr = cairo_create (surface);
    cairo_path_t *path_none;
    cairo_path_t *path_high;
    int level;

    points = make_points (noisy, 13, NULL, 0);
    for (level = 0; level <= 3; level++) {
      memset (&stroke, 0, sizeof stroke);
      eog_editor_pencil_init (&stroke, points, 0xE53935, 2, level);
      eog_editor_pencil_build_path (cr, &stroke);
      expect (isfinite (stroke.origin_x) && isfinite (stroke.scale_x),
              "smoothing keeps finite geometry");
      eog_editor_pencil_clear (&stroke);
    }
    eog_editor_pencil_init (&stroke, points, 0xE53935, 2, EOG_EDITOR_PENCIL_SMOOTH_NONE);
    cairo_new_path (cr);
    eog_editor_pencil_build_path (cr, &stroke);
    path_none = cairo_copy_path (cr);
    eog_editor_pencil_clear (&stroke);
    eog_editor_pencil_init (&stroke, points, 0xE53935, 2, EOG_EDITOR_PENCIL_SMOOTH_HIGH);
    cairo_new_path (cr);
    eog_editor_pencil_build_path (cr, &stroke);
    path_high = cairo_copy_path (cr);
    expect (path_none->num_data > 0 && path_high->num_data > 0, "smoothing builds cairo paths");
    expect (points->xy[0] == 0.0 && points->xy[1] == 0.0, "original samples keep the first point");
    expect (points->xy[24] == 0.0 && points->xy[25] == 4.0, "original samples keep the final point");
    eog_editor_pencil_clear (&stroke);
    eog_editor_pencil_init (&stroke, points, 0xE53935, 2, EOG_EDITOR_PENCIL_SMOOTH_LOW);
    eog_editor_pencil_clear (&stroke);
    eog_editor_pencil_init (&stroke, points, 0xE53935, 2, EOG_EDITOR_PENCIL_SMOOTH_HIGH);
    expect (points->xy[0] == 0.0 && points->xy[24] == 0.0,
            "changing smoothing does not degrade stored samples");
    cairo_path_destroy (path_none);
    cairo_path_destroy (path_high);
    cairo_destroy (cr);
    cairo_surface_destroy (surface);
    eog_editor_pencil_clear (&stroke);
    eog_editor_pencil_points_unref (points);
  }

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 100, 80);
  sheet = eog_editor_sheet_new ();
  points = make_points (dot_xy, 1, NULL, 0);
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0xE53935, 6, EOG_EDITOR_PENCIL_SMOOTH_LOW);
  expect (eog_editor_sheet_add_pencil (sheet, &edit, &stroke, &id), "sheet stores a pencil stroke");
  expect (eog_editor_sheet_find_pencil (sheet, id, &found) && found.stroke == 6, "pencil style is restored");
  moved = found;
  eog_editor_pencil_translate (&moved, 5.0, 3.0, 100, 80);
  expect (eog_editor_sheet_set_pencil (sheet, &edit, &moved, TRUE), "pencil translation records history");
  expect (eog_editor_sheet_find_pencil (sheet, id, &found), "translated pencil remains findable");
  eog_editor_pencil_bounds (&found, &x, &y, &width, &height);
  expect (x > 20.0, "translation moves the stroke");
  expect (eog_editor_sheet_undo (sheet, &edit), "pencil move undoes");
  expect (eog_editor_sheet_redo (sheet, &edit), "pencil move redoes");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);

  points = make_points (diag_xy, 2, NULL, 0);
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0x1E88E5, 4, EOG_EDITOR_PENCIL_SMOOTH_NONE);
  stroke.id = 0;
  expect (eog_editor_sheet_add_pencil (sheet, &edit, &stroke, &id), "sheet stores a second stroke");
  eog_editor_sheet_find_pencil (sheet, id, &found);
  eog_editor_pencil_bounds (&found, &x, &y, &width, &height);
  eog_editor_pencil_resize (&found, EOG_EDITOR_RECT_HIT_E, 20.0, 0.0, false, 100, 80, &resized);
  resized.id = found.id;
  expect (eog_editor_sheet_set_pencil (sheet, NULL, &resized, FALSE), "horizontal resize updates geometry");
  expect (eog_editor_sheet_record_pencil (sheet, &edit, &found), "horizontal resize records history");
  eog_editor_sheet_find_pencil (sheet, id, &found);
  eog_editor_pencil_bounds (&found, &x, &y, &width, &height);
  expect (width > 30.0, "horizontal resize grows the stroke");
  {
    EogEditorPencil before_prop = found;
    eog_editor_pencil_resize (&found, EOG_EDITOR_RECT_HIT_SE, 10.0, 10.0, true, 100, 80, &resized);
    resized.id = found.id;
    expect (eog_editor_sheet_set_pencil (sheet, NULL, &resized, FALSE), "proportional resize updates geometry");
    expect (eog_editor_sheet_record_pencil (sheet, &edit, &before_prop), "proportional resize records history");
  }
  found.rgb = 0x43A047;
  found.stroke = 8;
  found.smoothing = EOG_EDITOR_PENCIL_SMOOTH_HIGH;
  expect (eog_editor_sheet_set_pencil (sheet, &edit, &found, TRUE), "style changes record history");
  expect (eog_editor_sheet_delete_pencil (sheet, &edit, id), "pencil deletion records history");
  expect (!eog_editor_sheet_find_pencil (sheet, id, NULL), "deleted pencil is gone");
  expect (eog_editor_sheet_undo (sheet, &edit), "pencil deletion undoes");
  expect (eog_editor_sheet_find_pencil (sheet, id, &found), "undo restores the pencil");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);

  memset (&rect, 0, sizeof rect);
  rect.x = 2;
  rect.y = 2;
  rect.width = 12;
  rect.height = 10;
  rect.border_rgb = 0x000000;
  rect.fill_rgb = 0xFFFFFF;
  rect.stroke = 2;
  rect.mode = EOG_EDITOR_RECT_OUTLINE;
  expect (eog_editor_sheet_add_rect (sheet, &edit, &rect, &rect_id), "mixed history accepts a rectangle");
  expect (eog_editor_sheet_can_undo (sheet), "mixed history remains chronological");
  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);

  source = solid (80, 60, 20, 40, 180, 255);
  full.x = 0;
  full.y = 0;
  full.width = 80;
  full.height = 60;
  memset (stack, 0, sizeof stack);
  points = make_points (line_xy, 2, NULL, 0);
  eog_editor_pencil_init (&stack[0].pencil, points, 0xE53935, 6, EOG_EDITOR_PENCIL_SMOOTH_NONE);
  stack[0].kind = EOG_EDITOR_ITEM_PENCIL;
  eog_editor_pencil_points_unref (points);
  output = eog_editor_compose_items (source, &full, stack, 1);
  expect (output != NULL, "compose paints a pencil stroke");
  expect (near_color (output, 2, 2, 20, 40, 180), "pixels outside the stroke stay unchanged");
  expect (!near_color (output, 25, 10, 20, 40, 180), "the stroke paints image pixels");
  g_object_unref (output);

  stack[1].kind = EOG_EDITOR_ITEM_RECT;
  stack[1].rect = sample_rect (8, 8, 20, 16);
  stack[1].rect.mode = EOG_EDITOR_RECT_FILL;
  stack[1].rect.fill_rgb = 0xFDD835;
  stack[2].kind = EOG_EDITOR_ITEM_ELLIPSE;
  stack[2].ellipse = sample_ellipse (30, 20, 24, 18);
  stack[2].ellipse.mode = EOG_EDITOR_RECT_FILL;
  stack[2].ellipse.fill_rgb = 0x43A047;
  points = make_points (diag_xy, 2, NULL, 0);
  eog_editor_pencil_init (&stack[3].pencil, points, 0x1E88E5, 4, EOG_EDITOR_PENCIL_SMOOTH_LOW);
  stack[3].kind = EOG_EDITOR_ITEM_PENCIL;
  eog_editor_pencil_points_unref (points);
  output = eog_editor_compose_items (source, &full, stack, 4);
  expect (near_color (output, 18, 14, 253, 216, 53), "mixed stacking keeps earlier shapes visible");
  g_object_unref (output);
  eog_editor_pencil_clear (&stack[0].pencil);
  eog_editor_pencil_clear (&stack[3].pencil);
  g_object_unref (source);

  source = solid (40, 30, 0, 0, 0, 0);
  full.width = 40;
  full.height = 30;
  memset (stack, 0, sizeof stack);
  points = make_points (dot_xy, 1, NULL, 0);
  eog_editor_pencil_init (&stack[0].pencil, points, 0xE53935, 8, EOG_EDITOR_PENCIL_SMOOTH_NONE);
  stack[0].kind = EOG_EDITOR_ITEM_PENCIL;
  eog_editor_pencil_points_unref (points);
  output = eog_editor_compose_items (source, &full, stack, 1);
  expect (sample (output, 0, 0, 3) == 0, "transparent pixels outside a pencil stay transparent");
  expect (sample (output, 20, 20, 3) == 255, "a pencil dot is opaque in the clipboard image");
  g_object_unref (output);
  eog_editor_pencil_clear (&stack[0].pencil);
  g_object_unref (source);

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 100, 80);
  sheet = eog_editor_sheet_new ();
  points = make_points (line_xy, 2, NULL, 0);
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0xE53935, 4, EOG_EDITOR_PENCIL_SMOOTH_LOW);
  eog_editor_sheet_add_pencil (sheet, &edit, &stroke, &id);
  crop.x = 20;
  crop.y = 0;
  crop.width = 40;
  crop.height = 40;
  expect (eog_editor_sheet_apply_crop (sheet, &edit, &crop), "crop keeps pencil points");
  expect (eog_editor_sheet_find_pencil (sheet, id, &found) && found.points->count == 2,
          "crop does not truncate pencil samples");
  expect (eog_editor_sheet_undo (sheet, &edit), "crop undo restores the working image with pencil");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);

  for (index = 0; index < 2000; index++) {
    long_xy[index * 2] = (double) (index % 80);
    long_xy[index * 2 + 1] = 10.0 + (index % 17);
  }
  points = make_points (long_xy, 2000, NULL, 0);
  expect (points->count > 1000, "long strokes keep many samples");
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0xE53935, 2, EOG_EDITOR_PENCIL_SMOOTH_MEDIUM);
  expect (eog_editor_sheet_add_pencil (sheet, &edit, &stroke, &id), "sheet accepts a long stroke");
  for (index = 0; index < 20; index++) {
    expect (eog_editor_sheet_delete_pencil (sheet, &edit, id), "repeated deletion works");
    expect (eog_editor_sheet_undo (sheet, &edit), "repeated undo restores the long stroke");
    expect (eog_editor_sheet_redo (sheet, &edit), "repeated redo deletes again");
    expect (eog_editor_sheet_undo (sheet, &edit), "undo after redo restores again");
    eog_editor_sheet_find_pencil (sheet, id, &found);
  }
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);
  eog_editor_sheet_reset (sheet);
  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);

  directory = g_build_filename ("build", "editor-fixtures", "pencil", NULL);
  g_mkdir_with_parents (directory, 0700);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_set_pencil (0xFB8C00, 7, EOG_EDITOR_PENCIL_SMOOTH_HIGH);
  eog_editor_prefs_set_style ("Line", 0x112233, 3);
  eog_crop_memory_flush ();
  path = eog_crop_memory_config_path ();
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_get_pencil (&color, &stroke_width, &smoothing);
  expect (color == 0xFB8C00 && stroke_width == 7 && smoothing == EOG_EDITOR_PENCIL_SMOOTH_HIGH,
          "pencil preferences are restored");
  {
    guint32 line_color = 0;
    int line_stroke = 0;
    eog_editor_prefs_get_style ("Line", &line_color, &line_stroke);
    expect (line_color == 0x112233 && line_stroke == 3, "pencil preferences do not change the line");
  }
  {
    char *text = NULL;
    g_file_get_contents (path, &text, NULL, NULL);
    expect (text != NULL && strstr (text, "[Pencil]") != NULL, "pencil preferences use the Pencil group");
    expect (text != NULL && strstr (text, "Smoothing=high") != NULL, "pencil smoothing is stored");
    g_free (text);
  }
  eog_crop_memory_reset_for_tests ();
  g_free (path);
  g_free (directory);

  (void) ellipse_id;
}

/* Ownership and stress coverage for Pencil stroke commit. */
static void
test_pencil_ownership_crash_regression (void)
{
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogEditorPencilPoints *live;
  EogEditorPencil preview;
  EogEditorPencil stroke;
  EogEditorPencil found;
  unsigned id = 0;
  int index;

  /* Poisoned stack destination: init must not unref garbage pointers. */
  memset (&stroke, 0xA5, sizeof stroke);
  live = eog_editor_pencil_points_new ();
  eog_editor_pencil_points_begin_subpath (live);
  eog_editor_pencil_points_append (live, 10.0, 12.0);
  eog_editor_pencil_points_append (live, 24.0, 30.0);
  eog_editor_pencil_init (&stroke, live, 0xE53935, 4, EOG_EDITOR_PENCIL_SMOOTH_LOW);
  expect (stroke.points == live && live->refs >= 2,
          "init on a poisoned stack pencil refs the live buffer without freeing it");

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 120, 90);
  sheet = eog_editor_sheet_new ();
  expect (eog_editor_sheet_add_pencil (sheet, &edit, &stroke, &id),
          "commit after poisoned-stack init stores the stroke");
  eog_editor_pencil_clear (&stroke);

  /* Temporary preview shares the live buffer; clearing it must not drop the sheet. */
  memset (&preview, 0, sizeof preview);
  eog_editor_pencil_init (&preview, live, 0xE53935, 4, EOG_EDITOR_PENCIL_SMOOTH_LOW);
  eog_editor_pencil_clear (&preview);
  expect (eog_editor_sheet_find_pencil (sheet, id, &found) && found.points != NULL &&
              found.points->count == 2,
          "clearing a temporary preview does not destroy the committed stroke");
  eog_editor_pencil_points_unref (live);

  expect (eog_editor_sheet_find_pencil (sheet, id, &found) && found.points->count == 2,
          "releasing the live holder leaves the sheet annotation intact");

  /* Zero-length / empty live buffer must not create an annotation. */
  {
    EogEditorPencil empty;
    EogEditorPencilPoints *none = eog_editor_pencil_points_new ();
    memset (&empty, 0, sizeof empty);
    eog_editor_pencil_init (&empty, none, 0xE53935, 2, EOG_EDITOR_PENCIL_SMOOTH_NONE);
    expect (!eog_editor_pencil_is_drawable (&empty), "zero-point strokes are not drawable");
    expect (!eog_editor_sheet_add_pencil (sheet, &edit, &empty, NULL),
            "empty strokes are rejected by the sheet");
    eog_editor_pencil_clear (&empty);
    eog_editor_pencil_points_unref (none);
  }

  /* Single-point dots and rapid consecutive commits. */
  for (index = 0; index < 50; index++) {
    EogEditorPencilPoints *dot = eog_editor_pencil_points_new ();
    EogEditorPencil one;
    unsigned dot_id = 0;
    eog_editor_pencil_points_begin_subpath (dot);
    eog_editor_pencil_points_append (dot, (double) (index % 40), (double) (index % 30));
    memset (&one, 0, sizeof one);
    eog_editor_pencil_init (&one, dot, 0x1E88E5, 3, EOG_EDITOR_PENCIL_SMOOTH_NONE);
    expect (eog_editor_sheet_add_pencil (sheet, &edit, &one, &dot_id), "rapid dots commit");
    eog_editor_pencil_clear (&one);
    eog_editor_pencil_points_unref (dot);
  }

  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);
}

static void
test_pencil_stress (void)
{
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogEditorPencil stroke;
  EogEditorPencil found;
  EogEditorPencilPoints *points;
  EogEditorItem stack[3];
  EogCropRect full;
  GdkPixbuf *source;
  GdkPixbuf *output;
  unsigned ids[200];
  unsigned id = 0;
  int index;
  int sample;
  unsigned seed = 0xC0FFEEu;

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 200, 150);
  sheet = eog_editor_sheet_new ();

  /* Hundreds of short strokes force sheet growth and history churn. */
  for (index = 0; index < 200; index++) {
    double xy[8];
    int count = 2 + (int) (seed % 3);
    seed = seed * 1664525u + 1013904223u;
    for (sample = 0; sample < count; sample++) {
      seed = seed * 1664525u + 1013904223u;
      xy[sample * 2] = (double) (seed % 180);
      xy[sample * 2 + 1] = (double) ((seed / 7u) % 140);
    }
    points = make_points (xy, count, NULL, 0);
    memset (&stroke, 0, sizeof stroke);
    eog_editor_pencil_init (&stroke, points, 0xE53935 + (unsigned) (index & 0xF),
                            2 + (index % 5), index % 4);
    expect (eog_editor_sheet_add_pencil (sheet, &edit, &stroke, &ids[index]),
            "stress commit stores short strokes");
    eog_editor_pencil_clear (&stroke);
    eog_editor_pencil_points_unref (points);
  }
  {
    int count = 0;
    eog_editor_sheet_items (sheet, &count);
    expect (count == 200, "two hundred strokes remain on the sheet");
  }

  for (index = 0; index < 40; index++) {
    expect (eog_editor_sheet_undo (sheet, &edit), "stress undo removes recent strokes");
  }
  {
    int count = 0;
    eog_editor_sheet_items (sheet, &count);
    expect (count == 160, "undo removes forty strokes");
  }
  for (index = 0; index < 20; index++) {
    expect (eog_editor_sheet_redo (sheet, &edit), "stress redo restores strokes");
  }
  {
    int count = 0;
    eog_editor_sheet_items (sheet, &count);
    expect (count == 180, "partial redo restores twenty strokes");
  }

  /* Invalidating redo by a new create must not free retained undo points. */
  points = make_points ((const double[]) { 5.0, 5.0, 15.0, 20.0 }, 2, NULL, 0);
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0x8E24AA, 4, EOG_EDITOR_PENCIL_SMOOTH_MEDIUM);
  expect (eog_editor_sheet_add_pencil (sheet, &edit, &stroke, &id),
          "new create after partial redo discards the redo branch");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);
  expect (!eog_editor_sheet_can_redo (sheet), "redo branch is empty after a new create");
  expect (eog_editor_sheet_find_pencil (sheet, id, &found) && found.points->count == 2,
          "stroke after redo invalidation remains readable");

  /* Long stroke growth + render + select-style mutate + delete/undo. */
  {
    double long_xy[6000];
    for (sample = 0; sample < 3000; sample++) {
      long_xy[sample * 2] = (double) (sample % 190);
      long_xy[sample * 2 + 1] = 20.0 + sin ((double) sample * 0.05) * 40.0;
    }
    points = make_points (long_xy, 3000, NULL, 0);
    expect (points->capacity >= points->count, "long stroke grows the point array");
    memset (&stroke, 0, sizeof stroke);
    eog_editor_pencil_init (&stroke, points, 0x43A047, 2, EOG_EDITOR_PENCIL_SMOOTH_HIGH);
    expect (eog_editor_sheet_add_pencil (sheet, &edit, &stroke, &id), "sheet accepts 3000 samples");
    eog_editor_sheet_find_pencil (sheet, id, &found);
    found.rgb = 0xFB8C00;
    found.stroke = 9;
    found.smoothing = EOG_EDITOR_PENCIL_SMOOTH_NONE;
    expect (eog_editor_sheet_set_pencil (sheet, &edit, &found, TRUE),
            "style mutation on a long stroke records history");
    {
      cairo_surface_t *surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 8, 8);
      cairo_t *cr = cairo_create (surface);
      eog_editor_sheet_find_pencil (sheet, id, &found);
      eog_editor_pencil_build_path (cr, &found);
      eog_editor_pencil_paint (cr, &found, 2.0);
      expect (cairo_status (cr) == CAIRO_STATUS_SUCCESS, "long stroke paints without cairo errors");
      cairo_destroy (cr);
      cairo_surface_destroy (surface);
    }
    expect (eog_editor_sheet_delete_pencil (sheet, &edit, id), "long stroke deletes");
    expect (eog_editor_sheet_undo (sheet, &edit), "delete undo restores long stroke points");
    expect (eog_editor_sheet_find_pencil (sheet, id, &found) && found.points->count == 3000,
            "restored long stroke keeps all samples");
    eog_editor_pencil_clear (&stroke);
    eog_editor_pencil_points_unref (points);
  }

  /* Mixed types, compose, then destroy the session sheet. */
  {
    EogEditorRect rect;
    EogEditorEllipse ellipse;
    unsigned rect_id = 0;
    unsigned ellipse_id = 0;
    memset (&rect, 0, sizeof rect);
    rect.x = 4;
    rect.y = 4;
    rect.width = 20;
    rect.height = 16;
    rect.border_rgb = 0x000000;
    rect.fill_rgb = 0xFFFFFF;
    rect.stroke = 2;
    rect.mode = EOG_EDITOR_RECT_OUTLINE;
    memset (&ellipse, 0, sizeof ellipse);
    ellipse.x = 40;
    ellipse.y = 20;
    ellipse.width = 30;
    ellipse.height = 24;
    ellipse.border_rgb = 0x1E88E5;
    ellipse.fill_rgb = 0x90CAF9;
    ellipse.stroke = 2;
    ellipse.mode = EOG_EDITOR_RECT_OUTLINE;
    expect (eog_editor_sheet_add_rect (sheet, &edit, &rect, &rect_id), "mixed stress adds a rectangle");
    expect (eog_editor_sheet_add_ellipse (sheet, &edit, &ellipse, &ellipse_id),
            "mixed stress adds an ellipse");
  }

  source = solid (80, 60, 10, 20, 30, 255);
  full.x = 0;
  full.y = 0;
  full.width = 80;
  full.height = 60;
  memset (stack, 0, sizeof stack);
  points = make_points ((const double[]) { 8.0, 8.0, 50.0, 40.0 }, 2, NULL, 0);
  eog_editor_pencil_init (&stack[0].pencil, points, 0xE53935, 4, EOG_EDITOR_PENCIL_SMOOTH_LOW);
  stack[0].kind = EOG_EDITOR_ITEM_PENCIL;
  eog_editor_pencil_points_unref (points);
  output = eog_editor_compose_items (source, &full, stack, 1);
  expect (output != NULL, "compose exports a stress pencil stroke");
  g_object_unref (output);
  eog_editor_pencil_clear (&stack[0].pencil);
  g_object_unref (source);

  eog_editor_sheet_reset (sheet);
  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);

  /* Recreate a fresh session after destruction. */
  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 64, 48);
  sheet = eog_editor_sheet_new ();
  points = make_points ((const double[]) { 1.0, 1.0, 2.0, 3.0 }, 2, NULL, 0);
  memset (&stroke, 0, sizeof stroke);
  eog_editor_pencil_init (&stroke, points, 0x000000, 2, EOG_EDITOR_PENCIL_SMOOTH_NONE);
  expect (eog_editor_sheet_add_pencil (sheet, &edit, &stroke, &id),
          "a new session accepts pencil strokes after prior destruction");
  eog_editor_pencil_clear (&stroke);
  eog_editor_pencil_points_unref (points);
  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);
}

static void
test_text (void)
{
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogEditorText text;
  EogEditorText found;
  EogEditorText poisoned;
  EogEditorText copy;
  EogEditorItem stack[2];
  EogCropRect full;
  GdkPixbuf *source;
  GdkPixbuf *output;
  unsigned id = 0;
  unsigned rect_id = 0;
  char *directory;
  char *path;
  EogEditorTextPrefs prefs;
  PangoContext *context;
  cairo_surface_t *surface;
  cairo_t *cr;
  const char *samples[] = {
    "ação", "informação", "edição", "São Paulo", "João",
    "Você", "Olá, mundo!", "Açúcar", "Pão de queijo", ""
  };
  int index;

  memset (&poisoned, 0xA5, sizeof poisoned);
  eog_editor_text_init (&poisoned, 10, 12, 200, 80, "Olá", "Sans", 32,
                        false, false, false, EOG_EDITOR_TEXT_ALIGN_LEFT, 0x000000);
  expect (poisoned.content != NULL && strcmp (poisoned.content, "Olá") == 0,
          "init on a poisoned stack text does not free garbage pointers");
  expect (eog_editor_text_content_meaningful (poisoned.content), "accented text is meaningful");
  expect (!eog_editor_text_content_meaningful ("   \n\t"), "whitespace-only text is rejected");
  eog_editor_text_clear (&poisoned);

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 400, 300);
  sheet = eog_editor_sheet_new ();
  memset (&text, 0, sizeof text);
  eog_editor_text_init (&text, 40, 50, 220, 100, "Olá, mundo!", "Sans", 32,
                        true, false, true, EOG_EDITOR_TEXT_ALIGN_CENTER, 0x000000);
  text.outline_enabled = true;
  text.outline_width = 2;
  text.outline_color = 0xFFFFFF;
  text.background_enabled = true;
  text.background_color = 0xFDD835;
  text.padding = 8;
  text.radius = 4;
  expect (eog_editor_text_effective_padding (&text) == 0, "legacy padding is ignored");
  expect (eog_editor_text_effective_radius (&text) == 0, "legacy corner radius is ignored");
  expect (eog_editor_sheet_add_text (sheet, &edit, &text, &id), "sheet stores a text annotation");
  expect (eog_editor_sheet_find_text (sheet, id, &found) && found.bold && found.underline,
          "text style is restored");
  expect (strcmp (found.content, "Olá, mundo!") == 0, "UTF-8 content round-trips");
  eog_editor_text_clear (&text);

  eog_editor_text_copy (&copy, &found);
  expect (copy.content != found.content, "text copy owns an independent content buffer");
  eog_editor_text_set_content (&copy, "informação");
  expect (eog_editor_sheet_set_text (sheet, &edit, &copy, TRUE), "content edit records history");
  expect (eog_editor_sheet_undo (sheet, &edit), "text content undoes");
  expect (eog_editor_sheet_find_text (sheet, id, &found) && strcmp (found.content, "Olá, mundo!") == 0,
          "undo restores exact Unicode content");
  expect (eog_editor_sheet_redo (sheet, &edit), "text content redoes");
  eog_editor_text_clear (&copy);

  eog_editor_sheet_find_text (sheet, id, &found);
  eog_editor_text_translate (&found, 8, 6, 400, 300);
  expect (eog_editor_sheet_set_text (sheet, &edit, &found, TRUE), "text translation records history");
  eog_editor_sheet_find_text (sheet, id, &found);
  {
    EogEditorText resized;
    memset (&resized, 0, sizeof resized);
    eog_editor_text_resize (&found, EOG_EDITOR_RECT_HIT_E, 40, 0, false, 400, 300, &resized);
    expect (eog_editor_sheet_set_text (sheet, &edit, &resized, TRUE), "width resize records history");
    expect (resized.font_size == found.font_size, "resize does not change font size");
    eog_editor_text_clear (&resized);
  }

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 8, 8);
  cr = cairo_create (surface);
  context = pango_cairo_create_context (cr);
  eog_editor_sheet_find_text (sheet, id, &found);
  expect (eog_editor_text_layout_height (context, &found) > 0.0, "pango layout measures text");
  for (index = 0; index < 3; index++) {
    found.align = index;
    eog_editor_text_paint (cr, &found, 0, 0);
    expect (cairo_status (cr) == CAIRO_STATUS_SUCCESS, "aligned text paints without cairo errors");
  }
  g_object_unref (context);
  cairo_destroy (cr);
  cairo_surface_destroy (surface);

  for (index = 0; index < (int) (sizeof samples / sizeof samples[0]) - 1; index++) {
    memset (&text, 0, sizeof text);
    eog_editor_text_init (&text, 5, 5, 180, 60, samples[index], "Sans", 24,
                          false, true, false, EOG_EDITOR_TEXT_ALIGN_LEFT, 0x1E88E5);
    expect (eog_editor_sheet_add_text (sheet, &edit, &text, &id),
            "portuguese samples commit");
    eog_editor_text_clear (&text);
  }
  memset (&text, 0, sizeof text);
  eog_editor_text_init (&text, 5, 5, 180, 60, "   ", "Sans", 24,
                        false, false, false, EOG_EDITOR_TEXT_ALIGN_LEFT, 0x1E88E5);
  expect (!eog_editor_sheet_add_text (sheet, &edit, &text, NULL),
          "whitespace-only annotations are rejected");
  eog_editor_text_clear (&text);

  {
    EogEditorRect rect;
    memset (&rect, 0, sizeof rect);
    rect.x = 2; rect.y = 2; rect.width = 30; rect.height = 20;
    rect.border_rgb = 0; rect.fill_rgb = 0xFFFFFF; rect.stroke = 2;
    rect.mode = EOG_EDITOR_RECT_OUTLINE;
    expect (eog_editor_sheet_add_rect (sheet, &edit, &rect, &rect_id), "mixed history accepts a rectangle");
  }

  expect (eog_editor_sheet_delete_text (sheet, &edit, id), "text deletion records history");
  expect (eog_editor_sheet_undo (sheet, &edit), "text deletion undoes");
  expect (eog_editor_sheet_find_text (sheet, id, &found), "undo restores deleted text");

  source = solid (120, 90, 20, 30, 40, 255);
  full.x = 0; full.y = 0; full.width = 120; full.height = 90;
  memset (stack, 0, sizeof stack);
  memset (&stack[0].text, 0, sizeof stack[0].text);
  eog_editor_text_init (&stack[0].text, 10, 10, 90, 50, "Ação", "Sans", 28,
                        false, false, false, EOG_EDITOR_TEXT_ALIGN_LEFT, 0xE53935);
  stack[0].text.background_enabled = true;
  stack[0].text.background_color = 0xFDD835;
  stack[0].kind = EOG_EDITOR_ITEM_TEXT;
  output = eog_editor_compose_items (source, &full, stack, 1);
  expect (output != NULL, "compose paints text with background");
  expect (near_color (output, 2, 2, 20, 30, 40), "pixels outside text stay unchanged");
  g_object_unref (output);
  eog_editor_text_clear (&stack[0].text);
  g_object_unref (source);

  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);

  directory = g_build_filename ("build", "editor-fixtures", "text", NULL);
  g_mkdir_with_parents (directory, 0700);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  memset (&prefs, 0, sizeof prefs);
  g_strlcpy (prefs.font_family, "Sans", sizeof prefs.font_family);
  prefs.font_size = 36;
  prefs.bold = TRUE;
  prefs.italic = TRUE;
  prefs.underline = FALSE;
  prefs.align = EOG_EDITOR_TEXT_ALIGN_RIGHT;
  prefs.color = 0x112233;
  prefs.outline_enabled = TRUE;
  prefs.outline_width = 3;
  prefs.outline_color = 0xAABBCC;
  prefs.background_enabled = TRUE;
  prefs.background_color = 0xFDD835;
  eog_editor_prefs_set_text (&prefs);
  eog_editor_prefs_set_style ("Line", 0xE53935, 2);
  eog_crop_memory_flush ();
  path = eog_crop_memory_config_path ();
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_get_text (&prefs);
  expect (prefs.font_size == 36 && prefs.bold && prefs.align == EOG_EDITOR_TEXT_ALIGN_RIGHT,
          "text preferences are restored");
  expect (prefs.outline_enabled && prefs.outline_width == 3 && prefs.background_enabled,
          "text outline and background preferences are restored");
  {
    guint32 line_color = 0;
    int line_stroke = 0;
    eog_editor_prefs_get_style ("Line", &line_color, &line_stroke);
    expect (line_color == 0xE53935 && line_stroke == 2, "text preferences do not change the line");
  }
  {
    char *ini = NULL;
    g_file_get_contents (path, &ini, NULL, NULL);
    expect (ini != NULL && strstr (ini, "[Text]") != NULL, "text preferences use the Text group");
    expect (ini != NULL && strstr (ini, "FontSize=36") != NULL, "font size is stored");
    g_free (ini);
  }
  eog_crop_memory_reset_for_tests ();
  g_free (path);
  g_free (directory);
}

static void
test_text_font_ownership_and_preview (void)
{
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogEditorText text;
  EogEditorText owned;
  EogEditorText before;
  EogEditorText view;
  EogEditorText style_before;
  unsigned id = 0;
  int index;
  static const char *families[] = {
    "Sans", "Serif", "Monospace", "Sans", "Serif", "Monospace"
  };
  static const int guide_sizes[][2] = {
    { 1, 1 }, { 10, 10 }, { 100, 100 }, { 500, 500 },
    { 800, 20 }, { 20, 800 }, { 64, 48 }, { 400, 300 }
  };

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 640, 480);
  sheet = eog_editor_sheet_new ();
  memset (&text, 0, sizeof text);
  eog_editor_text_init (&text, 20, 30, 240, 120, "informação", "Sans", 32,
                        false, false, false, EOG_EDITOR_TEXT_ALIGN_LEFT, 0x000000);
  expect (eog_editor_sheet_add_text (sheet, &edit, &text, &id), "font stress starts with a text item");
  eog_editor_text_clear (&text);

  memset (&style_before, 0, sizeof style_before);
  expect (eog_editor_sheet_find_text (sheet, id, &view), "find_text returns a non-owning view");
  eog_editor_text_copy (&style_before, &view);
  expect (style_before.font_family != view.font_family,
          "style snapshot owns an independent font_family");

  for (index = 0; index < 500; index++) {
    const char *family = families[index % (int) (sizeof families / sizeof families[0])];
    memset (&owned, 0, sizeof owned);
    expect (eog_editor_sheet_find_text (sheet, id, &view), "font change finds the annotation");
    eog_editor_text_copy (&owned, &view);
    expect (eog_editor_text_set_font_family (&owned, family), "owned font family updates");
    expect (eog_editor_text_set_font_family (&owned, family), "repeated same-family assignment is safe");
    eog_editor_sheet_set_text (sheet, NULL, &owned, FALSE);
    eog_editor_text_clear (&owned);
  }

  expect (eog_editor_sheet_find_text (sheet, id, &view), "annotation survives repeated font changes");
  expect (strcmp (view.content, "informação") == 0, "font stress preserves Unicode content");
  expect (eog_editor_sheet_record_text (sheet, &edit, &style_before),
          "deep style snapshot records one history entry");
  expect (eog_editor_sheet_undo (sheet, &edit), "font history undoes");
  expect (eog_editor_sheet_find_text (sheet, id, &view) &&
          strcmp (view.font_family, "Sans") == 0,
          "undo restores the original font family");
  expect (eog_editor_sheet_redo (sheet, &edit), "font history redoes");
  eog_editor_text_clear (&style_before);

  memset (&before, 0, sizeof before);
  eog_editor_text_init (&before, 1, 1, 10, 10, "A", "Sans", 12,
                        false, false, false, EOG_EDITOR_TEXT_ALIGN_LEFT, 0);
  eog_editor_text_set_font_family (&before, before.font_family);
  expect (before.font_family != NULL && strcmp (before.font_family, "Sans") == 0,
          "self font_family assignment keeps a valid owned string");
  eog_editor_text_copy (&before, &before);
  expect (before.font_family != NULL && before.content != NULL,
          "self text copy keeps owned buffers");
  eog_editor_text_clear (&before);

  memset (&text, 0, sizeof text);
  eog_editor_text_init (&text, 0, 0, 8, 8, "", "", 16,
                        false, false, false, EOG_EDITOR_TEXT_ALIGN_LEFT, 0);
  expect (strcmp (text.font_family, EOG_EDITOR_TEXT_FONT_DEFAULT) == 0,
          "empty font family falls back to Sans");
  expect (eog_editor_text_set_font_family (&text, NULL), "NULL family request falls back safely");
  expect (strcmp (text.font_family, EOG_EDITOR_TEXT_FONT_DEFAULT) == 0,
          "NULL family keeps the Sans fallback");
  eog_editor_text_clear (&text);

  for (index = 0; index < (int) (sizeof guide_sizes / sizeof guide_sizes[0]); index++) {
    int visible = eog_editor_text_creation_guide_visible_pixels (guide_sizes[index][0],
                                                                guide_sizes[index][1]);
    expect (visible > 0, "creation guide paints visible pixels for every tested size");
  }
  expect (eog_editor_text_creation_guide_visible_pixels (500, 500) >
          eog_editor_text_creation_guide_visible_pixels (10, 10),
          "larger creation guides remain painted instead of disappearing");

  eog_editor_sheet_delete_text (sheet, &edit, id);
  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);
}

static void
test_text_fixed_geometry_and_colors (void)
{
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogEditorText text;
  EogEditorText found;
  EogEditorText owned;
  EogEditorTextPrefs prefs;
  unsigned id = 0;
  cairo_surface_t *surface;
  cairo_t *cr;
  PangoContext *context;
  char *directory;
  char *path;
  char *ini = NULL;

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 800, 600);
  sheet = eog_editor_sheet_new ();
  memset (&text, 0, sizeof text);
  eog_editor_text_init (&text, 120, 85, 357, 106,
                        "Line one\n\nLine three with informação",
                        "Sans", 32, true, false, true,
                        EOG_EDITOR_TEXT_ALIGN_LEFT, 0xFFFFFF);
  text.outline_enabled = true;
  text.outline_width = 2;
  text.outline_color = 0x000000;
  text.background_enabled = true;
  text.background_color = 0x1E88E5;
  expect (eog_editor_sheet_add_text (sheet, &edit, &text, &id), "357x106 text box is stored");
  eog_editor_text_clear (&text);

  expect (eog_editor_sheet_find_text (sheet, id, &found), "fixed geometry lookup");
  expect (fabs (found.width - 357.0) < 0.001 && fabs (found.height - 106.0) < 0.001,
          "initial box is exactly 357x106");

  memset (&owned, 0, sizeof owned);
  eog_editor_text_copy (&owned, &found);
  eog_editor_text_set_content (&owned, "Short");
  eog_editor_text_set_font_family (&owned, "Serif");
  owned.font_size = 48;
  owned.align = EOG_EDITOR_TEXT_ALIGN_CENTER;
  owned.bold = false;
  owned.italic = true;
  owned.underline = false;
  owned.outline_enabled = false;
  owned.background_enabled = false;
  expect (!eog_editor_text_fit_height (&owned, NULL, 600), "fit_height never mutates geometry");
  expect (fabs (owned.width - 357.0) < 0.001 && fabs (owned.height - 106.0) < 0.001,
          "style and content changes keep 357x106");
  eog_editor_sheet_set_text (sheet, &edit, &owned, TRUE);
  eog_editor_text_clear (&owned);

  expect (eog_editor_sheet_find_text (sheet, id, &found), "after edit lookup");
  expect (fabs (found.width - 357.0) < 0.001 && fabs (found.height - 106.0) < 0.001,
          "confirmed edit keeps fixed geometry");
  expect (strcmp (found.content, "Short") == 0, "content updated without resize");

  memset (&owned, 0, sizeof owned);
  eog_editor_text_copy (&owned, &found);
  eog_editor_text_set_content (&owned,
      "Overflowing content\nline 2\nline 3\nline 4\nline 5\nline 6\nline 7\nline 8");
  owned.font_size = 36;
  owned.outline_enabled = true;
  owned.outline_color = 0xFF0000;
  owned.background_enabled = true;
  owned.background_color = 0x00FF00;
  eog_editor_sheet_set_text (sheet, &edit, &owned, TRUE);
  expect (fabs (owned.width - 357.0) < 0.001 && fabs (owned.height - 106.0) < 0.001,
          "overflow content keeps fixed geometry");
  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 8, 8);
  cr = cairo_create (surface);
  context = pango_cairo_create_context (cr);
  expect (eog_editor_text_overflows (context, &owned), "tall content overflows fixed height");
  eog_editor_text_paint (cr, &owned, 0, 0);
  eog_editor_text_paint_chrome (cr, &owned, 0, 0);
  expect (cairo_status (cr) == CAIRO_STATUS_SUCCESS, "chrome and full paint succeed");
  g_object_unref (context);
  cairo_destroy (cr);
  cairo_surface_destroy (surface);
  eog_editor_text_clear (&owned);

  expect (eog_editor_sheet_undo (sheet, &edit), "fixed geometry undoes");
  expect (eog_editor_sheet_find_text (sheet, id, &found) &&
          fabs (found.width - 357.0) < 0.001 && fabs (found.height - 106.0) < 0.001,
          "undo restores exact geometry");
  expect (eog_editor_sheet_redo (sheet, &edit), "fixed geometry redoes");

  {
    EogEditorText resized;
    memset (&resized, 0, sizeof resized);
    eog_editor_sheet_find_text (sheet, id, &found);
    eog_editor_text_resize (&found, EOG_EDITOR_RECT_HIT_SE, 40, 20, false, 800, 600, &resized);
    expect (resized.width > found.width && resized.height > found.height,
            "manual resize still changes geometry");
    eog_editor_sheet_set_text (sheet, &edit, &resized, TRUE);
    eog_editor_text_clear (&resized);
  }

  directory = g_build_filename ("build", "editor-fixtures", "text-prefs", NULL);
  g_mkdir_with_parents (directory, 0700);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  path = eog_crop_memory_config_path ();
  {
    char *parent = g_path_get_dirname (path);
    g_mkdir_with_parents (parent, 0700);
    g_free (parent);
  }
  g_file_set_contents (path,
                       "[Text]\nFontFamily=Sans\nFontSize=32\nPadding=99\nCornerRadius=77\n"
                       "OutlineEnabled=false\nBackgroundEnabled=false\n"
                       "Color=#000000\nOutlineColor=#FFFFFF\nBackgroundColor=#FDD835\n",
                       -1, NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_editor_prefs_get_text (&prefs);
  expect (!prefs.outline_enabled && !prefs.background_enabled,
          "legacy padding keys do not enable outline/background");
  expect (prefs.font_size == 32, "legacy Text group still loads valid keys");
  memset (&prefs, 0, sizeof prefs);
  g_strlcpy (prefs.font_family, "Sans", sizeof prefs.font_family);
  prefs.font_size = 32;
  prefs.color = 0x112233;
  prefs.outline_enabled = TRUE;
  prefs.outline_width = 4;
  prefs.outline_color = 0x445566;
  prefs.background_enabled = TRUE;
  prefs.background_color = 0x778899;
  eog_editor_prefs_set_text (&prefs);
  eog_crop_memory_flush ();
  g_free (ini);
  ini = NULL;
  g_free (path);
  path = eog_crop_memory_config_path ();
  g_file_get_contents (path, &ini, NULL, NULL);
  expect (ini != NULL && strstr (ini, "Padding") == NULL, "Padding is no longer written");
  expect (ini != NULL && strstr (ini, "CornerRadius") == NULL, "CornerRadius is no longer written");
  g_free (ini);
  eog_crop_memory_reset_for_tests ();
  g_free (path);
  g_free (directory);

  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);
}

static int
count_surface_ink_pixels (cairo_surface_t *surface, int bg_r, int bg_g, int bg_b)
{
  int width = cairo_image_surface_get_width (surface);
  int height = cairo_image_surface_get_height (surface);
  int stride = cairo_image_surface_get_stride (surface);
  unsigned char *data = cairo_image_surface_get_data (surface);
  int x;
  int y;
  int count = 0;

  for (y = 0; y < height; y++) {
    for (x = 0; x < width; x++) {
      guint32 pixel = ((guint32 *) (data + y * stride))[x];
      int r = (pixel >> 16) & 255;
      int g = (pixel >> 8) & 255;
      int b = pixel & 255;
      int a = (pixel >> 24) & 255;
      if (a > 8 && (abs (r - bg_r) > 20 || abs (g - bg_g) > 20 || abs (b - bg_b) > 20))
        count++;
    }
  }
  return count;
}

static void
test_recent_colors_and_text_chrome (void)
{
  guint32 recent[5];
  char *directory;
  char *path;
  int count;
  EogEditorText text;
  cairo_surface_t *surface;
  cairo_t *cr;
  unsigned char *data;
  EogEditorIconColor dark_ink = { 0.12, 0.12, 0.12, 1.0 };
  EogEditorIconColor light_ink = { 0.92, 0.92, 0.92, 1.0 };

  directory = g_build_filename ("build", "editor-fixtures", "recent-colors", NULL);
  g_mkdir_with_parents (directory, 0700);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  path = eog_crop_memory_config_path ();
  {
    char *parent = g_path_get_dirname (path);
    g_mkdir_with_parents (parent, 0700);
    g_free (parent);
  }
  g_file_set_contents (path, "[Colors]\nRecent=\n", -1, NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);

  eog_editor_prefs_push_recent (0xE53935);
  eog_editor_prefs_push_recent (0x1E88E5);
  eog_editor_prefs_push_recent (0xFDD835);
  eog_editor_prefs_push_recent (0xE53935);
  count = eog_editor_prefs_recent (recent, 5);
  expect (count == 3 && recent[0] == 0xE53935 && recent[1] == 0xFDD835 && recent[2] == 0x1E88E5,
          "recent reuse moves color to front without duplicates");

  eog_editor_prefs_push_recent (0x000000);
  count = eog_editor_prefs_recent (recent, 5);
  expect (count == 4 && recent[0] == 0x000000,
          "genuine black remains a valid recent color");

  eog_editor_prefs_push_recent (0x43A047);
  eog_editor_prefs_push_recent (0x8E24AA);
  eog_editor_prefs_push_recent (0xFB8C00);
  count = eog_editor_prefs_recent (recent, 5);
  /* After black + green + purple + orange, blue then yellow are evicted;
   * oldest remaining entry is the reused red. */
  expect (count == 5 && recent[0] == 0xFB8C00 && recent[4] == 0xE53935,
          "sixth distinct color evicts the oldest recent entry");

  eog_crop_memory_flush ();
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  count = eog_editor_prefs_recent (recent, 5);
  expect (count == 5 && recent[0] == 0xFB8C00, "recent colors persist across reload");
  eog_crop_memory_reset_for_tests ();
  g_free (path);
  g_free (directory);

  memset (&text, 0, sizeof text);
  eog_editor_text_init (&text, 4, 4, 48, 28, "", "Sans", 20,
                        false, false, false, EOG_EDITOR_TEXT_ALIGN_LEFT, 0x000000);
  text.background_enabled = true;
  text.background_color = 0x1E88E5;
  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 80, 80);
  cr = cairo_create (surface);
  cairo_set_operator (cr, CAIRO_OPERATOR_CLEAR);
  cairo_paint (cr);
  cairo_set_operator (cr, CAIRO_OPERATOR_OVER);
  eog_editor_text_paint_chrome (cr, &text, 0, 0);
  cairo_surface_flush (surface);
  data = cairo_image_surface_get_data (surface);
  expect (data[(20 * cairo_image_surface_get_stride (surface)) + (20 * 4) + 3] > 0,
          "empty new-text chrome paints background without content");
  {
    double width = text.width;
    double height = text.height;
    eog_editor_text_set_content (&text, "Hello");
    expect (text.width == width && text.height == height,
            "content changes keep fixed text box geometry");
    eog_editor_text_set_content (&text, "");
    expect (text.width == width && text.height == height,
            "clearing temporary content keeps fixed text box geometry");
  }
  cairo_destroy (cr);
  cairo_surface_destroy (surface);

  text.background_enabled = false;
  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 80, 80);
  cr = cairo_create (surface);
  cairo_set_operator (cr, CAIRO_OPERATOR_CLEAR);
  cairo_paint (cr);
  cairo_set_operator (cr, CAIRO_OPERATOR_OVER);
  eog_editor_text_paint_chrome (cr, &text, 0, 0);
  cairo_surface_flush (surface);
  data = cairo_image_surface_get_data (surface);
  expect (data[(20 * cairo_image_surface_get_stride (surface)) + (20 * 4) + 3] == 0,
          "background None keeps chrome transparent");
  cairo_destroy (cr);
  cairo_surface_destroy (surface);
  eog_editor_text_clear (&text);

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 18, 18);
  cr = cairo_create (surface);
  cairo_set_source_rgb (cr, 0.08, 0.08, 0.08);
  cairo_paint (cr);
  eog_editor_eyedropper_icon_paint_colored (cr, 18, 18, &light_ink, FALSE);
  cairo_surface_flush (surface);
  expect (count_surface_ink_pixels (surface, 20, 20, 20) > 12,
          "droplet eyedropper icon paints visible pixels on dark background");
  cairo_destroy (cr);
  cairo_surface_destroy (surface);

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 18, 18);
  cr = cairo_create (surface);
  cairo_set_source_rgb (cr, 0.95, 0.95, 0.95);
  cairo_paint (cr);
  eog_editor_eyedropper_icon_paint_colored (cr, 18, 18, &dark_ink, FALSE);
  cairo_surface_flush (surface);
  expect (count_surface_ink_pixels (surface, 242, 242, 242) > 12,
          "droplet eyedropper icon paints visible pixels on light background");
  cairo_destroy (cr);
  cairo_surface_destroy (surface);

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 16, 16);
  cr = cairo_create (surface);
  cairo_set_source_rgb (cr, 1, 1, 1);
  cairo_paint (cr);
  eog_editor_eyedropper_icon_paint (cr, 16, 16, FALSE);
  cairo_surface_flush (surface);
  expect (count_surface_ink_pixels (surface, 255, 255, 255) > 8,
          "default droplet eyedropper icon paints at normal allocation");
  cairo_destroy (cr);
  cairo_surface_destroy (surface);
}

static void
test_sample_and_recent_colors (void)
{
  GdkPixbuf *original;
  EogCropRect working;
  EogEditorItem items[3];
  EogEditorSample sample;
  GdkPixbuf *tile;
  guint32 recent[5];
  char *directory;
  char *path;
  int count = 0;

  original = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8, 40, 40);
  gdk_pixbuf_fill (original, 0x79B5E7FFu);
  working.x = 0;
  working.y = 0;
  working.width = 40;
  working.height = 40;
  memset (items, 0, sizeof items);
  expect (eog_editor_sample_pixel (original, &working, NULL, 0, 10.5, 12.5, &sample),
          "sample_pixel succeeds on opaque image");
  expect (!sample.outside_image && !sample.fully_transparent && sample.rgb == 0x79B5E7,
          "sample_pixel returns composed opaque RGB");
  expect (sample.alpha == 255, "sample_pixel reports opaque alpha");

  gdk_pixbuf_fill (original, 0x00000000u);
  expect (eog_editor_sample_pixel (original, &working, NULL, 0, 5, 5, &sample),
          "sample_pixel succeeds on transparent image");
  expect (sample.fully_transparent, "fully transparent pixels are reported");

  items[0].kind = EOG_EDITOR_ITEM_RECT;
  items[0].rect = sample_rect (8, 8, 16, 16);
  items[0].rect.mode = EOG_EDITOR_RECT_FILL;
  items[0].rect.fill_rgb = 0xE53935;
  items[0].rect.border_rgb = 0x000000;
  items[0].rect.stroke = 1;
  gdk_pixbuf_fill (original, 0xFFFFFFFF);
  expect (eog_editor_sample_pixel (original, &working, items, 1, 12, 12, &sample),
          "sample_pixel composes rectangle fill");
  expect (sample.rgb == 0xE53935, "sampled fill matches annotation");

  tile = eog_editor_sample_neighborhood (original, &working, items, 1, 12, 12, 11);
  expect (tile != NULL && gdk_pixbuf_get_width (tile) == 11, "neighborhood tile is 11x11");
  g_clear_object (&tile);

  expect (!eog_editor_sample_pixel (original, &working, NULL, 0, -1, 0, &sample) ||
          sample.outside_image,
          "outside-image sampling is marked outside");
  g_object_unref (original);

  directory = g_build_filename ("build", "editor-fixtures", "recent-reload", NULL);
  g_mkdir_with_parents (directory, 0700);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  path = eog_crop_memory_config_path ();
  {
    char *parent = g_path_get_dirname (path);
    g_mkdir_with_parents (parent, 0700);
    g_free (parent);
  }
  g_file_set_contents (path,
                       "[Colors]\nRecent=#000000;#000000;#E53935;#000000;#1E88E5\n",
                       -1, NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  count = eog_editor_prefs_recent (recent, 5);
  expect (count <= 5, "recent list stays within limit");
  {
    int index;
    int unique = 0;
    for (index = 0; index < count; index++) {
      int scan;
      int seen = 0;
      for (scan = 0; scan < index; scan++) {
        if (recent[scan] == recent[index])
          seen = 1;
      }
      if (!seen)
        unique++;
    }
    expect (unique == count, "legacy duplicate recent colors are collapsed");
  }
  eog_editor_prefs_push_recent (0xE53935);
  count = eog_editor_prefs_recent (recent, 5);
  expect (count >= 1 && recent[0] == 0xE53935, "reused recent color moves to front");
  eog_crop_memory_reset_for_tests ();
  g_free (path);
  g_free (directory);

  {
    EogEditorText text;
    cairo_surface_t *surface;
    cairo_t *cr;
    unsigned char *data;
    eog_editor_text_init (&text, 4, 4, 40, 24, "", "Sans", 18,
                          false, false, false, EOG_EDITOR_TEXT_ALIGN_LEFT, 0x112233);
    text.background_enabled = true;
    text.background_color = 0xFDD835;
    surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, 64, 64);
    cr = cairo_create (surface);
    cairo_set_source_rgba (cr, 0, 0, 0, 0);
    cairo_paint (cr);
    eog_editor_text_paint_chrome (cr, &text, 0, 0);
    cairo_surface_flush (surface);
    data = cairo_image_surface_get_data (surface);
    expect (data[(10 * 64 + 10) * 4 + 3] > 0, "empty text chrome paints background");
    cairo_destroy (cr);
    cairo_surface_destroy (surface);
    eog_editor_text_clear (&text);
  }
}

int
main (void)
{
  test_tools ();
  test_select_editing ();
  test_line_icon_pixels ();
  test_export_exit ();
  test_export_navigation ();
  test_rectangle_geometry ();
  test_rectangle_editing ();
  test_rectangle_pixels ();
  test_ellipse ();
  test_pencil ();
  test_pencil_ownership_crash_regression ();
  test_pencil_stress ();
  test_text ();
  test_text_font_ownership_and_preview ();
  test_text_fixed_geometry_and_colors ();
  test_sample_and_recent_colors ();
  test_recent_colors_and_text_chrome ();
  test_colors_and_preferences ();
  test_line_geometry ();
  test_history ();
  test_compose ();
  if (failed != 0) {
    fprintf (stderr, "%d failed\n", failed);
    return 1;
  }
  printf ("%d passed, %d failed\n", passed, failed);
  return 0;
}
