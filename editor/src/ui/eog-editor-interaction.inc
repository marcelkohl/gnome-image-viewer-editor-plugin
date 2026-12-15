#include <math.h>

#define EOG_EDITOR_GESTURE_DRAW 1
#define EOG_EDITOR_GESTURE_MOVE 2
#define EOG_EDITOR_GESTURE_START 3
#define EOG_EDITOR_GESTURE_END 4
#define EOG_EDITOR_RECT_DRAW 100
#define EOG_EDITOR_RECT_MOVE 101
#define EOG_EDITOR_ELLIPSE_DRAW 110
#define EOG_EDITOR_ELLIPSE_MOVE 111
#define EOG_EDITOR_PENCIL_DRAW 120
#define EOG_EDITOR_PENCIL_MOVE 121
#define EOG_EDITOR_TEXT_DRAW 130
#define EOG_EDITOR_TEXT_MOVE 131

static const int editor_widths[] = { 1, 2, 4, 8 };

static void build_rect_popover (EogCropPlugin *plugin);
static void refresh_rect_controls (EogCropPlugin *plugin);
static void cancel_rect_gesture (EogCropPlugin *plugin);
static void commit_rect_style (EogCropPlugin *plugin);
static void clear_rect_selection (EogCropPlugin *plugin);
static void load_rectangle_prefs (EogCropPlugin *plugin);
static void adopt_rect_style (EogCropPlugin *plugin, const EogEditorRect *rect);
static gboolean on_rect_icon_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin);
static gboolean annotation_press (EogCropPlugin *plugin, GdkEventButton *event);
static void update_rect_drag (EogCropPlugin *plugin, double widget_x, double widget_y, gboolean shift);
static void finish_rect_gesture (EogCropPlugin *plugin, GdkEvent *event);
static gboolean nudge_selected_rect (EogCropPlugin *plugin, double dx, double dy);
static int cursor_for_rect_handle (int hit);
static int rect_cursor_at (EogCropPlugin *plugin, double x, double y);
static void build_ellipse_popover (EogCropPlugin *plugin);
static void refresh_ellipse_controls (EogCropPlugin *plugin);
static void cancel_ellipse_gesture (EogCropPlugin *plugin);
static void commit_ellipse_style (EogCropPlugin *plugin);
static void clear_ellipse_selection (EogCropPlugin *plugin);
static void load_ellipse_prefs (EogCropPlugin *plugin);
static void adopt_ellipse_style (EogCropPlugin *plugin, const EogEditorEllipse *ellipse);
static gboolean on_ellipse_icon_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin);
static void update_ellipse_drag (EogCropPlugin *plugin, double widget_x, double widget_y, gboolean shift);
static void finish_ellipse_gesture (EogCropPlugin *plugin, GdkEvent *event);
static gboolean nudge_selected_ellipse (EogCropPlugin *plugin, double dx, double dy);
static gboolean pointer_hits_ellipse (EogCropPlugin *plugin, const EogEditorEllipse *ellipse, double widget_x, double widget_y);
static gboolean selected_ellipse_handle (EogCropPlugin *plugin, double widget_x, double widget_y, EogEditorRectHit *hit);
static void begin_ellipse_draw (EogCropPlugin *plugin, GdkEventButton *event, double x, double y);
static void begin_ellipse_edit (EogCropPlugin *plugin, GdkEventButton *event, const EogEditorEllipse *ellipse, int kind, double x, double y);
static void paint_ellipse_widget (EogCropPlugin *plugin, cairo_t *cr, const EogCropRect *working, const EogEditorEllipse *ellipse, gboolean handles);
static void build_pencil_popover (EogCropPlugin *plugin);
static void refresh_pencil_controls (EogCropPlugin *plugin);
static void cancel_pencil_gesture (EogCropPlugin *plugin);
static void commit_pencil_style (EogCropPlugin *plugin);
static void clear_pencil_selection (EogCropPlugin *plugin);
static void load_pencil_prefs (EogCropPlugin *plugin);
static void adopt_pencil_style (EogCropPlugin *plugin, const EogEditorPencil *pencil);
static gboolean on_pencil_icon_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin);
static void update_pencil_drag (EogCropPlugin *plugin, double widget_x, double widget_y, gboolean shift);
static void finish_pencil_gesture (EogCropPlugin *plugin, GdkEvent *event);
static gboolean nudge_selected_pencil (EogCropPlugin *plugin, double dx, double dy);
static gboolean pointer_hits_pencil (EogCropPlugin *plugin, const EogEditorPencil *pencil, double widget_x, double widget_y);
static gboolean selected_pencil_handle (EogCropPlugin *plugin, double widget_x, double widget_y, EogEditorRectHit *hit);
static void begin_pencil_draw (EogCropPlugin *plugin, GdkEventButton *event, double x, double y);
static void begin_pencil_edit (EogCropPlugin *plugin, GdkEventButton *event, const EogEditorPencil *pencil, int kind, double x, double y);
static void paint_pencil_widget (EogCropPlugin *plugin, cairo_t *cr, const EogCropRect *working, const EogEditorPencil *pencil, gboolean handles);
static void paint_pencil_brush_cursor (EogCropPlugin *plugin, cairo_t *cr);
static void build_text_popover (EogCropPlugin *plugin);
static void refresh_text_controls (EogCropPlugin *plugin);
static void cancel_text_gesture (EogCropPlugin *plugin);
static void commit_text_style (EogCropPlugin *plugin);
static void clear_text_selection (EogCropPlugin *plugin);
static void load_text_prefs (EogCropPlugin *plugin);
static void adopt_text_style (EogCropPlugin *plugin, const EogEditorText *text);
static gboolean on_text_icon_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin);
static void update_text_drag (EogCropPlugin *plugin, double widget_x, double widget_y, gboolean shift);
static void finish_text_gesture (EogCropPlugin *plugin, GdkEvent *event);
static gboolean nudge_selected_text (EogCropPlugin *plugin, double dx, double dy);
static gboolean pointer_hits_text (EogCropPlugin *plugin, const EogEditorText *text, double widget_x, double widget_y);
static gboolean selected_text_handle (EogCropPlugin *plugin, double widget_x, double widget_y, EogEditorRectHit *hit);
static void begin_text_draw (EogCropPlugin *plugin, GdkEventButton *event, double x, double y);
static void begin_text_edit (EogCropPlugin *plugin, GdkEventButton *event, const EogEditorText *text, int kind, double x, double y);
static void paint_text_widget (EogCropPlugin *plugin, cairo_t *cr, const EogCropRect *working, const EogEditorText *text, gboolean handles);
static void paint_text_creation_preview (EogCropPlugin *plugin, cairo_t *cr, const EogCropRect *working, const EogEditorText *text);
static void paint_text_edit_chrome (EogCropPlugin *plugin, cairo_t *cr, const EogCropRect *working);
static void confirm_text_editing (EogCropPlugin *plugin);
static void cancel_text_editing (EogCropPlugin *plugin);
static void begin_text_inline_edit (EogCropPlugin *plugin, const EogEditorText *text, gboolean is_new);
static void destroy_text_editor (EogCropPlugin *plugin);


static const char *
export_marker (const EogCropPlugin *plugin)
{
  if (plugin->sheet != NULL && eog_editor_sheet_has_annotations (plugin->sheet))
    return "edited";
  return "crop";
}

static void
clamp_local (const EogCropPlugin *plugin, double *x, double *y)
{
  if (*x < 0.0)
    *x = 0.0;
  if (*y < 0.0)
    *y = 0.0;
  if (*x > plugin->geom.image_width)
    *x = plugin->geom.image_width;
  if (*y > plugin->geom.image_height)
    *y = plugin->geom.image_height;
}

static void
local_to_original (const EogCropPlugin *plugin, double x, double y, double *ox, double *oy)
{
  EogCropRect working = eog_crop_edit_working (&plugin->edit);
  eog_editor_line_to_original (&working, x, y, ox, oy);
}

static void
commit_line_style (EogCropPlugin *plugin)
{
  if (!plugin->style_pending || plugin->sheet == NULL)
    return;
  eog_editor_sheet_record_line (plugin->sheet, &plugin->edit, &plugin->style_before);
  plugin->style_pending = FALSE;
}

static void
remember_line_style (EogCropPlugin *plugin)
{
  eog_editor_prefs_set_style ("Line", plugin->line_color, plugin->line_stroke);
}

static void
apply_selected_style (EogCropPlugin *plugin)
{
  EogEditorLine line;

  remember_line_style (plugin);
  if (!plugin->have_line_selected || plugin->sheet == NULL)
    return;
  if (!plugin->style_pending) {
    if (!eog_editor_sheet_find (plugin->sheet, plugin->selected_line, &plugin->style_before))
      return;
    plugin->style_pending = TRUE;
  }
  line = plugin->style_before;
  line.rgb = plugin->line_color;
  line.stroke = plugin->line_stroke;
  eog_editor_sheet_set_line (plugin->sheet, NULL, &line, FALSE);
  if (plugin->line_icon != NULL)
    gtk_widget_queue_draw (plugin->line_icon);
  invalidate_all (plugin);
}

static void
cancel_line_gesture (EogCropPlugin *plugin)
{
  if (!plugin->line_gesture)
    return;
  if (plugin->line_gesture_kind != EOG_EDITOR_GESTURE_DRAW && plugin->sheet != NULL)
    eog_editor_sheet_set_line (plugin->sheet, NULL, &plugin->gesture_before, FALSE);
  plugin->line_gesture = FALSE;
  plugin->preview_active = FALSE;
  release_pointer (plugin);
  invalidate_all (plugin);
}

static void
finish_line_gesture (EogCropPlugin *plugin, GdkEvent *event)
{
  double x = 0.0;
  double y = 0.0;
  double ox1, oy1, ox2, oy2;
  gboolean shift;

  if (!plugin->line_gesture)
    return;
  if (event != NULL && pointer_to_image (plugin, plugin->last_x, plugin->last_y, &x, &y))
    clamp_local (plugin, &x, &y);

  if (plugin->line_gesture_kind == EOG_EDITOR_GESTURE_DRAW) {
    shift = event != NULL && (((GdkEventButton *) event)->state & GDK_SHIFT_MASK) != 0;
    if (shift)
      eog_editor_line_constrain (plugin->preview_x1, plugin->preview_y1, x, y,
                                 plugin->geom.image_width, plugin->geom.image_height, &x, &y);
    else
      clamp_local (plugin, &x, &y);
    if (eog_editor_line_is_drawable (plugin->preview_x1, plugin->preview_y1, x, y)) {
      unsigned id = 0;
      local_to_original (plugin, plugin->preview_x1, plugin->preview_y1, &ox1, &oy1);
      local_to_original (plugin, x, y, &ox2, &oy2);
      if (eog_editor_sheet_add_line (plugin->sheet, &plugin->edit, ox1, oy1, ox2, oy2,
                                     plugin->line_color, plugin->line_stroke, &id)) {
        plugin->have_line_selected = TRUE;
        plugin->selected_line = id;
        remember_line_style (plugin);
      }
    }
  } else if (plugin->sheet != NULL) {
    eog_editor_sheet_record_line (plugin->sheet, &plugin->edit, &plugin->gesture_before);
  }

  plugin->line_gesture = FALSE;
  plugin->preview_active = FALSE;
  release_pointer (plugin);
  refresh_status (plugin);
  invalidate_all (plugin);
}

static gboolean
nudge_selected_line (EogCropPlugin *plugin, double dx, double dy)
{
  EogEditorLine line;

  if (!plugin->have_line_selected || plugin->sheet == NULL)
    return FALSE;
  if (!eog_editor_sheet_find (plugin->sheet, plugin->selected_line, &line))
    return FALSE;
  eog_editor_line_translate (&line.x1, &line.y1, &line.x2, &line.y2, dx, dy,
                             plugin->edit.original_width, plugin->edit.original_height);
  if (!eog_editor_sheet_set_line (plugin->sheet, &plugin->edit, &line, TRUE))
    return TRUE;
  refresh_status (plugin);
  invalidate_all (plugin);
  return TRUE;
}

static void
update_line_drag (EogCropPlugin *plugin, double widget_x, double widget_y, gboolean shift)
{
  double x = 0.0;
  double y = 0.0;
  EogEditorLine line;
  EogCropRect working;

  if (!plugin->line_gesture || !pointer_to_image (plugin, widget_x, widget_y, &x, &y))
    return;
  clamp_local (plugin, &x, &y);

  if (plugin->line_gesture_kind == EOG_EDITOR_GESTURE_DRAW) {
    plugin->preview_x2 = x;
    plugin->preview_y2 = y;
    if (shift)
      eog_editor_line_constrain (plugin->preview_x1, plugin->preview_y1, x, y,
                                 plugin->geom.image_width, plugin->geom.image_height,
                                 &plugin->preview_x2, &plugin->preview_y2);
    plugin->preview_active = TRUE;
    refresh_status (plugin);
    invalidate_overlay (plugin);
    return;
  }

  if (plugin->sheet == NULL || !eog_editor_sheet_find (plugin->sheet, plugin->selected_line, &line))
    return;
  working = eog_crop_edit_working (&plugin->edit);
  if (plugin->line_gesture_kind == EOG_EDITOR_GESTURE_MOVE) {
    double dx = x - plugin->gesture_image_x;
    double dy = y - plugin->gesture_image_y;
    line = plugin->gesture_before;
    eog_editor_line_translate (&line.x1, &line.y1, &line.x2, &line.y2, dx, dy,
                               plugin->edit.original_width, plugin->edit.original_height);
  } else {
    double ox, oy;
    local_to_original (plugin, x, y, &ox, &oy);
    line = plugin->gesture_before;
    if (plugin->line_gesture_kind == EOG_EDITOR_GESTURE_START) {
      line.x1 = ox;
      line.y1 = oy;
    } else {
      line.x2 = ox;
      line.y2 = oy;
    }
    (void) working;
  }
  eog_editor_sheet_set_line (plugin->sheet, NULL, &line, FALSE);
  refresh_status (plugin);
  invalidate_overlay (plugin);
}

static int
cursor_for_line (const EogEditorLine *line, EogEditorLineHit hit)
{
  double angle;
  double dx;
  double dy;

  if (hit == EOG_EDITOR_LINE_HIT_BODY || hit == EOG_EDITOR_LINE_HIT_NONE)
    return hit == EOG_EDITOR_LINE_HIT_BODY ? EOG_CROP_CURSOR_MOVE : EOG_CROP_CURSOR_ARROW;
  dx = line->x2 - line->x1;
  dy = line->y2 - line->y1;
  angle = fabs (atan2 (dy, dx)) * 180.0 / G_PI;
  if (angle < 22.5 || angle > 157.5)
    return EOG_CROP_CURSOR_EW;
  if (angle >= 67.5 && angle <= 112.5)
    return EOG_CROP_CURSOR_NS;
  return (dx * dy) >= 0.0 ? EOG_CROP_CURSOR_NWSE : EOG_CROP_CURSOR_NESW;
}

static int
line_cursor (EogCropPlugin *plugin, double x, double y)
{
  EogEditorLineHit hit = EOG_EDITOR_LINE_HIT_NONE;
  int count = 0;
  const EogEditorLine *lines;
  EogCropRect working;
  int index;

  if (!plugin->pointer_on_image)
    return EOG_CROP_CURSOR_DEFAULT;
  if (plugin->pencil_gesture && plugin->pencil_gesture_kind == EOG_EDITOR_PENCIL_DRAW)
    return EOG_CROP_CURSOR_CROSSHAIR;
  if (plugin->pencil_gesture && plugin->pencil_gesture_kind == EOG_EDITOR_PENCIL_MOVE)
    return EOG_CROP_CURSOR_MOVE;
  if (plugin->pencil_gesture && plugin->pencil_gesture_kind >= EOG_EDITOR_RECT_HIT_N)
    return cursor_for_rect_handle (plugin->pencil_gesture_kind);
  if (plugin->ellipse_gesture && plugin->ellipse_gesture_kind == EOG_EDITOR_ELLIPSE_DRAW)
    return EOG_CROP_CURSOR_CROSSHAIR;
  if (plugin->ellipse_gesture && plugin->ellipse_gesture_kind == EOG_EDITOR_ELLIPSE_MOVE)
    return EOG_CROP_CURSOR_MOVE;
  if (plugin->ellipse_gesture && plugin->ellipse_gesture_kind >= EOG_EDITOR_RECT_HIT_N)
    return cursor_for_rect_handle (plugin->ellipse_gesture_kind);
  if (plugin->rect_gesture && plugin->rect_gesture_kind == EOG_EDITOR_RECT_DRAW)
    return EOG_CROP_CURSOR_CROSSHAIR;
  if (plugin->rect_gesture && plugin->rect_gesture_kind == EOG_EDITOR_RECT_MOVE)
    return EOG_CROP_CURSOR_MOVE;
  if (plugin->rect_gesture && plugin->rect_gesture_kind >= EOG_EDITOR_RECT_HIT_N)
    return cursor_for_rect_handle (plugin->rect_gesture_kind);
  if (plugin->line_gesture && plugin->line_gesture_kind == EOG_EDITOR_GESTURE_DRAW)
    return EOG_CROP_CURSOR_CROSSHAIR;
  if (plugin->line_gesture && plugin->line_gesture_kind == EOG_EDITOR_GESTURE_MOVE)
    return EOG_CROP_CURSOR_MOVE;
  {
    int rect_cursor = rect_cursor_at (plugin, x, y);
    if (rect_cursor >= 0)
      return rect_cursor;
  }
  lines = eog_editor_sheet_lines (plugin->sheet, &count);
  working = eog_crop_edit_working (&plugin->edit);
  index = eog_editor_line_pick (lines, count, &plugin->frame,
                                plugin->geom.image_width, plugin->geom.image_height,
                                working.x, working.y, x, y, &hit);
  if (plugin->line_gesture &&
      (plugin->line_gesture_kind == EOG_EDITOR_GESTURE_START ||
       plugin->line_gesture_kind == EOG_EDITOR_GESTURE_END) &&
      plugin->sheet != NULL) {
    EogEditorLine selected;
    if (eog_editor_sheet_find (plugin->sheet, plugin->selected_line, &selected))
      return cursor_for_line (&selected, plugin->line_gesture_kind == EOG_EDITOR_GESTURE_START
                                          ? EOG_EDITOR_LINE_HIT_START
                                          : EOG_EDITOR_LINE_HIT_END);
  }
  if (index < 0)
    return (tool_is_line (plugin) || tool_is_rectangle (plugin) ||
            tool_is_ellipse (plugin) || tool_is_pencil (plugin))
           ? EOG_CROP_CURSOR_CROSSHAIR
           : EOG_CROP_CURSOR_ARROW;
  return cursor_for_line (&lines[index], hit);
}

static void
paint_line_widget (EogCropPlugin *plugin,
                   cairo_t *cr,
                   const EogCropRect *working,
                   double x1,
                   double y1,
                   double x2,
                   double y2,
                   int stroke,
                   unsigned rgb,
                   gboolean handles)
{
  double lx1, ly1, lx2, ly2, wx1, wy1, wx2, wy2;

  eog_editor_line_to_local (working, x1, y1, &lx1, &ly1);
  eog_editor_line_to_local (working, x2, y2, &lx2, &ly2);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx1, ly1, &wx1, &wy1);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx2, ly2, &wx2, &wy2);
  eog_editor_compose_stroke (cr, wx1, wy1, wx2, wy2,
                             eog_editor_line_display_width (stroke, plugin->geom.zoom),
                             rgb);
  if (!handles)
    return;
  cairo_set_source_rgba (cr, 1, 1, 1, 0.95);
  cairo_arc (cr, wx1, wy1, 4.0, 0, G_PI * 2);
  cairo_fill_preserve (cr);
  cairo_set_source_rgba (cr, 0.1, 0.1, 0.1, 0.9);
  cairo_stroke (cr);
  cairo_arc (cr, wx2, wy2, 4.0, 0, G_PI * 2);
  cairo_set_source_rgba (cr, 1, 1, 1, 0.95);
  cairo_fill_preserve (cr);
  cairo_set_source_rgba (cr, 0.1, 0.1, 0.1, 0.9);
  cairo_stroke (cr);
}

static void
paint_rect_widget (EogCropPlugin *plugin, cairo_t *cr, const EogCropRect *working, const EogEditorRect *rect, gboolean handles)
{
  double lx, ly, lx2, ly2, wx, wy, wx2, wy2;
  double zoom = plugin->geom.zoom > 0.0 ? plugin->geom.zoom : 1.0;
  EogCropHandles marks;
  EogCropHandleMark *points[8];
  int index;

  eog_editor_line_to_local (working, rect->x, rect->y, &lx, &ly);
  eog_editor_line_to_local (working, rect->x + rect->width, rect->y + rect->height, &lx2, &ly2);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx, ly, &wx, &wy);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx2, ly2, &wx2, &wy2);
  eog_editor_rect_paint (cr, wx, wy, wx2 - wx, wy2 - wy,
                         rect->radius * zoom,
                         eog_editor_line_display_width (rect->stroke, zoom),
                         rect->mode, rect->border_rgb, rect->fill_rgb);
  if (!handles || !eog_editor_tool_manipulates (plugin->tools.active))
    return;
  eog_crop_handles (wx, wy, wx2 - wx, wy2 - wy,
                    plugin->geom.viewport_width, plugin->geom.viewport_height, &marks);
  points[0] = &marks.nw;
  points[1] = &marks.n;
  points[2] = &marks.ne;
  points[3] = &marks.e;
  points[4] = &marks.se;
  points[5] = &marks.s;
  points[6] = &marks.sw;
  points[7] = &marks.w;
  for (index = 0; index < 8; index++) {
    if (!points[index]->visible)
      continue;
    cairo_rectangle (cr, points[index]->x - 4.0, points[index]->y - 4.0, 8.0, 8.0);
    cairo_set_source_rgba (cr, 1, 1, 1, 0.95);
    cairo_fill_preserve (cr);
    cairo_set_source_rgba (cr, 0.1, 0.1, 0.1, 0.9);
    cairo_set_line_width (cr, 1.0);
    cairo_stroke (cr);
  }
}

static void
draw_editor_lines (EogCropPlugin *plugin, cairo_t *cr)
{
  int count = 0;
  const EogEditorItem *items;
  EogCropRect working;
  int index;

  if (plugin->sheet == NULL)
    return;
  items = eog_editor_sheet_items (plugin->sheet, &count);
  if (count == 0 && !plugin->preview_active && !plugin->rect_preview_active &&
      !plugin->ellipse_preview_active && !plugin->pencil_preview_active && !plugin->text_preview_active)
    return;

  working = eog_crop_edit_working (&plugin->edit);
  cairo_save (cr);
  cairo_rectangle (cr, plugin->frame.origin_x, plugin->frame.origin_y,
                   plugin->frame.scaled_width, plugin->frame.scaled_height);
  cairo_clip (cr);

  for (index = 0; index < count; index++) {
    if (items[index].kind == EOG_EDITOR_ITEM_RECT) {
      paint_rect_widget (plugin, cr, &working, &items[index].rect,
                         plugin->have_rect_selected &&
                         items[index].rect.id == plugin->selected_rect);
    } else if (items[index].kind == EOG_EDITOR_ITEM_ELLIPSE) {
      paint_ellipse_widget (plugin, cr, &working, &items[index].ellipse,
                            plugin->have_ellipse_selected &&
                            items[index].ellipse.id == plugin->selected_ellipse);
    } else if (items[index].kind == EOG_EDITOR_ITEM_PENCIL) {
      paint_pencil_widget (plugin, cr, &working, &items[index].pencil,
                           plugin->have_pencil_selected &&
                           items[index].pencil.id == plugin->selected_pencil);
    } else if (items[index].kind == EOG_EDITOR_ITEM_TEXT) {
      paint_text_widget (plugin, cr, &working, &items[index].text,
                         plugin->have_text_selected &&
                         items[index].text.id == plugin->selected_text);
    } else if (items[index].kind == EOG_EDITOR_ITEM_LINE) {
      paint_line_widget (plugin, cr, &working,
                         items[index].line.x1, items[index].line.y1,
                         items[index].line.x2, items[index].line.y2,
                         items[index].line.stroke, items[index].line.rgb,
                         plugin->have_line_selected &&
                         items[index].line.id == plugin->selected_line);
    }
  }

  if (plugin->preview_active) {
    double ox1, oy1, ox2, oy2;
    local_to_original (plugin, plugin->preview_x1, plugin->preview_y1, &ox1, &oy1);
    local_to_original (plugin, plugin->preview_x2, plugin->preview_y2, &ox2, &oy2);
    paint_line_widget (plugin, cr, &working, ox1, oy1, ox2, oy2,
                       plugin->line_stroke, plugin->line_color, FALSE);
  }
  if (plugin->rect_preview_active)
    paint_rect_widget (plugin, cr, &working, &plugin->rect_preview, FALSE);
  if (plugin->ellipse_preview_active)
    paint_ellipse_widget (plugin, cr, &working, &plugin->ellipse_preview, FALSE);
  if (plugin->pencil_preview_active)
    paint_pencil_widget (plugin, cr, &working, &plugin->pencil_preview, FALSE);
  if (plugin->text_preview_active)
    paint_text_creation_preview (plugin, cr, &working, &plugin->text_preview);
  if (plugin->text_editing)
    paint_text_edit_chrome (plugin, cr, &working);
  cairo_restore (cr);
}

static gboolean
line_press (EogCropPlugin *plugin, GdkEventButton *event, gboolean allow_draw)
{
  double x = 0.0;
  double y = 0.0;
  int count = 0;
  const EogEditorLine *lines;
  EogCropRect working;
  EogEditorLineHit hit = EOG_EDITOR_LINE_HIT_NONE;
  int index;

  commit_line_style (plugin);
  clear_rect_selection (plugin);
  clear_ellipse_selection (plugin);
  clear_pencil_selection (plugin);
  clear_text_selection (plugin);
  update_transform (NULL, plugin);
  if (!pointer_to_image (plugin, event->x, event->y, &x, &y))
    return TRUE;
  clamp_local (plugin, &x, &y);
  lines = eog_editor_sheet_lines (plugin->sheet, &count);
  working = eog_crop_edit_working (&plugin->edit);
  index = eog_editor_line_pick (lines, count, &plugin->frame,
                                plugin->geom.image_width, plugin->geom.image_height,
                                working.x, working.y, event->x, event->y, &hit);
  plugin->gesture_image_x = x;
  plugin->gesture_image_y = y;
  if (index >= 0) {
    plugin->gesture_before = lines[index];
    plugin->have_line_selected = TRUE;
    plugin->selected_line = lines[index].id;
    plugin->line_color = lines[index].rgb;
    plugin->line_stroke = lines[index].stroke;
    plugin->line_gesture_kind = hit == EOG_EDITOR_LINE_HIT_START ? EOG_EDITOR_GESTURE_START :
                                hit == EOG_EDITOR_LINE_HIT_END ? EOG_EDITOR_GESTURE_END :
                                EOG_EDITOR_GESTURE_MOVE;
  } else if (!allow_draw) {
    plugin->have_line_selected = FALSE;
    plugin->line_gesture = FALSE;
    plugin->preview_active = FALSE;
    apply_cursor (plugin, line_cursor (plugin, event->x, event->y));
    gtk_widget_grab_focus (plugin->overlay);
    refresh_status (plugin);
    invalidate_all (plugin);
    return TRUE;
  } else {
    plugin->have_line_selected = FALSE;
    plugin->line_gesture_kind = EOG_EDITOR_GESTURE_DRAW;
    plugin->preview_x1 = x;
    plugin->preview_y1 = y;
    plugin->preview_x2 = x;
    plugin->preview_y2 = y;
    plugin->preview_active = FALSE;
  }
  plugin->line_gesture = TRUE;
  grab_pointer (plugin, (GdkEvent *) event);
  apply_cursor (plugin, line_cursor (plugin, event->x, event->y));
  gtk_widget_grab_focus (plugin->overlay);
  refresh_status (plugin);
  invalidate_all (plugin);
  return TRUE;
}

static void
refresh_recent_buttons (EogCropPlugin *plugin)
{
  if (plugin->line_colors.box != NULL)
    eog_editor_color_palette_refresh (&plugin->line_colors, plugin->line_color, TRUE, TRUE);
  else
    eog_editor_color_palettes_refresh_all_recents ();
}

static void
refresh_property_swatches (EogCropPlugin *plugin)
{
  refresh_recent_buttons (plugin);
  eog_editor_color_palettes_refresh_all_recents ();
  if (plugin->line_popover != NULL)
    gtk_widget_queue_draw (plugin->line_popover);
  if (plugin->line_icon != NULL)
    gtk_widget_queue_draw (plugin->line_icon);
  refresh_rect_controls (plugin);
  refresh_ellipse_controls (plugin);
  refresh_pencil_controls (plugin);
  refresh_text_controls (plugin);
}

static void
choose_line_color (EogCropPlugin *plugin, guint32 color, gboolean recent)
{
  plugin->line_color = color & 0xFFFFFFu;
  if (plugin->width_spin != NULL) {
    plugin->updating_width = TRUE;
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->width_spin), plugin->line_stroke);
    plugin->updating_width = FALSE;
  }
  apply_selected_style (plugin);
  if (recent)
    eog_editor_prefs_push_recent (plugin->line_color);
  refresh_property_swatches (plugin);
  refresh_status (plugin);
}

static void
on_width_preset (GtkButton *button, EogCropPlugin *plugin)
{
  plugin->line_stroke = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-width"));
  plugin->updating_width = TRUE;
  if (plugin->width_spin != NULL)
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->width_spin), plugin->line_stroke);
  plugin->updating_width = FALSE;
  apply_selected_style (plugin);
  refresh_property_swatches (plugin);
}

static void
on_width_spin (GtkSpinButton *spin, EogCropPlugin *plugin)
{
  int value;

  if (plugin->updating_width)
    return;
  value = gtk_spin_button_get_value_as_int (spin);
  if (value < 1)
    value = 1;
  if (value > 100)
    value = 100;
  plugin->line_stroke = value;
  apply_selected_style (plugin);
  refresh_property_swatches (plugin);
}


static gboolean
on_preset_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  int width = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-width"));
  gboolean selected = width == plugin->line_stroke;
  GtkStyleContext *context = gtk_widget_get_style_context (widget);

  gtk_widget_get_allocation (widget, &allocation);
  gtk_render_background (context, cr, 0, 0, allocation.width, allocation.height);
  if (selected) {
    cairo_set_source_rgba (cr, 0.2, 0.45, 0.85, 0.35);
    cairo_rectangle (cr, 1, 1, allocation.width - 2, allocation.height - 2);
    cairo_fill (cr);
  }
  eog_editor_compose_stroke (cr, 4, allocation.height / 2.0, allocation.width - 4, allocation.height / 2.0,
                             width + 2, 0x808080);
  eog_editor_compose_stroke (cr, 4, allocation.height / 2.0, allocation.width - 4, allocation.height / 2.0,
                             width, plugin->line_color);
  return TRUE;
}


static void
on_popover_closed (GtkPopover *popover G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  commit_line_style (plugin);
  commit_rect_style (plugin);
  commit_ellipse_style (plugin);
  commit_pencil_style (plugin);
  commit_text_style (plugin);
  plugin->tools.popover_open = FALSE;
}

static void
sync_tool_buttons (EogCropPlugin *plugin)
{
  plugin->updating_tools = TRUE;
  if (plugin->select_tool_button != NULL)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->select_tool_button),
                                  plugin->tools.active == EOG_EDITOR_TOOL_SELECT);
  if (plugin->crop_tool_button != NULL)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->crop_tool_button),
                                  plugin->tools.active == EOG_EDITOR_TOOL_CROP);
  if (plugin->line_tool_button != NULL)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->line_tool_button),
                                  plugin->tools.active == EOG_EDITOR_TOOL_LINE);
  if (plugin->rect_tool_button != NULL)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->rect_tool_button),
                                  plugin->tools.active == EOG_EDITOR_TOOL_RECTANGLE);
  if (plugin->ellipse_tool_button != NULL)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->ellipse_tool_button),
                                  plugin->tools.active == EOG_EDITOR_TOOL_ELLIPSE);
  if (plugin->pencil_tool_button != NULL)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->pencil_tool_button),
                                  plugin->tools.active == EOG_EDITOR_TOOL_PENCIL);
  if (plugin->text_tool_button != NULL)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->text_tool_button),
                                  plugin->tools.active == EOG_EDITOR_TOOL_TEXT);
  plugin->updating_tools = FALSE;
  if (plugin->line_popover != NULL) {
    if (plugin->tools.popover_open && plugin->tools.active == EOG_EDITOR_TOOL_LINE)
      gtk_popover_popup (GTK_POPOVER (plugin->line_popover));
    else
      gtk_popover_popdown (GTK_POPOVER (plugin->line_popover));
  }
  if (plugin->rect_popover != NULL) {
    if (plugin->tools.popover_open && plugin->tools.active == EOG_EDITOR_TOOL_RECTANGLE)
      gtk_popover_popup (GTK_POPOVER (plugin->rect_popover));
    else
      gtk_popover_popdown (GTK_POPOVER (plugin->rect_popover));
  }
  if (plugin->ellipse_popover != NULL) {
    if (plugin->tools.popover_open && plugin->tools.active == EOG_EDITOR_TOOL_ELLIPSE)
      gtk_popover_popup (GTK_POPOVER (plugin->ellipse_popover));
    else
      gtk_popover_popdown (GTK_POPOVER (plugin->ellipse_popover));
  }
  if (plugin->pencil_popover != NULL) {
    if (plugin->tools.popover_open && plugin->tools.active == EOG_EDITOR_TOOL_PENCIL)
      gtk_popover_popup (GTK_POPOVER (plugin->pencil_popover));
    else
      gtk_popover_popdown (GTK_POPOVER (plugin->pencil_popover));
  }
  if (plugin->text_popover != NULL) {
    if (plugin->tools.popover_open && plugin->tools.active == EOG_EDITOR_TOOL_TEXT)
      gtk_popover_popup (GTK_POPOVER (plugin->text_popover));
    else
      gtk_popover_popdown (GTK_POPOVER (plugin->text_popover));
  }
  refresh_rect_controls (plugin);
  refresh_ellipse_controls (plugin);
  refresh_pencil_controls (plugin);
  refresh_text_controls (plugin);
  if (plugin->line_popover == NULL)
    return;
  if (plugin->width_spin != NULL) {
    plugin->updating_width = TRUE;
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->width_spin), plugin->line_stroke);
    plugin->updating_width = FALSE;
  }
  refresh_property_swatches (plugin);
  invalidate_all (plugin);
  refresh_status (plugin);
}

static void
activate_tool (EogCropPlugin *plugin, EogEditorToolId tool, EogEditorToolClick click)
{
  EogEditorToolId previous = plugin->tools.active;

  if (tool != previous) {
    cancel_line_gesture (plugin);
    cancel_rect_gesture (plugin);
    cancel_ellipse_gesture (plugin);
    cancel_pencil_gesture (plugin);
    cancel_text_gesture (plugin);
    if (plugin->text_editing)
      confirm_text_editing (plugin);
  }
  if (tool != EOG_EDITOR_TOOL_CROP) {
    commit_line_style (plugin);
    commit_rect_style (plugin);
    commit_ellipse_style (plugin);
    commit_pencil_style (plugin);
    commit_text_style (plugin);
  }
  eog_editor_tools_click (&plugin->tools, tool, click);
  if (tool == EOG_EDITOR_TOOL_CROP && previous != EOG_EDITOR_TOOL_CROP) {
    plugin->have_line_selected = FALSE;
    plugin->have_rect_selected = FALSE;
    plugin->have_ellipse_selected = FALSE;
    plugin->have_pencil_selected = FALSE;
    plugin->have_text_selected = FALSE;
    if (!plugin->session.has_selection)
      restore_remembered_selection (plugin);
  }
  if (tool == EOG_EDITOR_TOOL_LINE && previous != EOG_EDITOR_TOOL_LINE) {
    plugin->have_rect_selected = FALSE;
    plugin->have_ellipse_selected = FALSE;
    plugin->have_pencil_selected = FALSE;
    plugin->have_text_selected = FALSE;
    eog_editor_prefs_get_style ("Line", &plugin->line_color, &plugin->line_stroke);
  }
  if (tool == EOG_EDITOR_TOOL_RECTANGLE && previous != EOG_EDITOR_TOOL_RECTANGLE) {
    EogEditorRect selected;
    plugin->have_line_selected = FALSE;
    plugin->have_ellipse_selected = FALSE;
    plugin->have_pencil_selected = FALSE;
    plugin->have_text_selected = FALSE;
    if (plugin->have_rect_selected &&
        eog_editor_sheet_find_rect (plugin->sheet, plugin->selected_rect, &selected))
      adopt_rect_style (plugin, &selected);
    else
      load_rectangle_prefs (plugin);
  }
  if (tool == EOG_EDITOR_TOOL_ELLIPSE && previous != EOG_EDITOR_TOOL_ELLIPSE) {
    EogEditorEllipse selected;
    plugin->have_line_selected = FALSE;
    plugin->have_rect_selected = FALSE;
    plugin->have_pencil_selected = FALSE;
    plugin->have_text_selected = FALSE;
    if (plugin->have_ellipse_selected &&
        eog_editor_sheet_find_ellipse (plugin->sheet, plugin->selected_ellipse, &selected))
      adopt_ellipse_style (plugin, &selected);
    else
      load_ellipse_prefs (plugin);
  }
  if (tool == EOG_EDITOR_TOOL_PENCIL && previous != EOG_EDITOR_TOOL_PENCIL) {
    EogEditorPencil selected;
    plugin->have_line_selected = FALSE;
    plugin->have_rect_selected = FALSE;
    plugin->have_ellipse_selected = FALSE;
    plugin->have_text_selected = FALSE;
    if (plugin->have_pencil_selected &&
        eog_editor_sheet_find_pencil (plugin->sheet, plugin->selected_pencil, &selected))
      adopt_pencil_style (plugin, &selected);
    else
      load_pencil_prefs (plugin);
  }
  if (tool == EOG_EDITOR_TOOL_TEXT && previous != EOG_EDITOR_TOOL_TEXT) {
    EogEditorText selected;
    plugin->have_line_selected = FALSE;
    plugin->have_rect_selected = FALSE;
    plugin->have_ellipse_selected = FALSE;
    plugin->have_pencil_selected = FALSE;
    if (plugin->have_text_selected &&
        eog_editor_sheet_find_text (plugin->sheet, plugin->selected_text, &selected))
      adopt_text_style (plugin, &selected);
    else
      load_text_prefs (plugin);
  }
  sync_tool_buttons (plugin);
  editor_debug ("[Editor][Tools]", "active tool %s, properties %s",
                eog_editor_tool_name (plugin->tools.active),
                plugin->tools.popover_open ? "open" : "closed");
}

static void
on_tool_toggled (GtkToggleButton *button, EogCropPlugin *plugin)
{
  EogEditorToolId tool;

  if (plugin->updating_tools)
    return;
  if (button == GTK_TOGGLE_BUTTON (plugin->line_tool_button))
    tool = EOG_EDITOR_TOOL_LINE;
  else if (button == GTK_TOGGLE_BUTTON (plugin->rect_tool_button))
    tool = EOG_EDITOR_TOOL_RECTANGLE;
  else if (button == GTK_TOGGLE_BUTTON (plugin->ellipse_tool_button))
    tool = EOG_EDITOR_TOOL_ELLIPSE;
  else if (button == GTK_TOGGLE_BUTTON (plugin->pencil_tool_button))
    tool = EOG_EDITOR_TOOL_PENCIL;
  else if (button == GTK_TOGGLE_BUTTON (plugin->text_tool_button))
    tool = EOG_EDITOR_TOOL_TEXT;
  else if (button == GTK_TOGGLE_BUTTON (plugin->crop_tool_button))
    tool = EOG_EDITOR_TOOL_CROP;
  else
    tool = EOG_EDITOR_TOOL_SELECT;
  activate_tool (plugin, tool, EOG_EDITOR_TOOL_PRIMARY);
}

static gboolean
on_tool_button_press (GtkWidget *widget, GdkEventButton *event, EogCropPlugin *plugin)
{
  EogEditorToolId tool;

  if (event->button != GDK_BUTTON_SECONDARY)
    return FALSE;
  if (widget == plugin->line_tool_button)
    tool = EOG_EDITOR_TOOL_LINE;
  else if (widget == plugin->rect_tool_button)
    tool = EOG_EDITOR_TOOL_RECTANGLE;
  else if (widget == plugin->ellipse_tool_button)
    tool = EOG_EDITOR_TOOL_ELLIPSE;
  else if (widget == plugin->pencil_tool_button)
    tool = EOG_EDITOR_TOOL_PENCIL;
  else if (widget == plugin->text_tool_button)
    tool = EOG_EDITOR_TOOL_TEXT;
  else if (widget == plugin->crop_tool_button)
    tool = EOG_EDITOR_TOOL_CROP;
  else
    tool = EOG_EDITOR_TOOL_SELECT;
  activate_tool (plugin, tool, EOG_EDITOR_TOOL_SECONDARY);
  return TRUE;
}

static gboolean
style_rgba (GtkWidget *widget, const char *property, EogEditorIconColor *color)
{
  GtkWidget *button = gtk_widget_get_ancestor (widget, GTK_TYPE_BUTTON);
  GtkStyleContext *context = gtk_widget_get_style_context (button != NULL ? button : widget);
  GValue value = G_VALUE_INIT;
  gboolean found = FALSE;

  gtk_style_context_get_property (context, property, gtk_style_context_get_state (context), &value);
  if (G_VALUE_HOLDS (&value, GDK_TYPE_RGBA)) {
    GdkRGBA *rgba = g_value_get_boxed (&value);
    color->red = rgba->red;
    color->green = rgba->green;
    color->blue = rgba->blue;
    color->alpha = rgba->alpha;
    found = TRUE;
  }
  g_value_unset (&value);
  return found;
}

static void
resolve_icon_ink (GtkWidget *widget, EogEditorIconColor *ink)
{
  EogEditorIconColor background;

  ink->red = 0.0;
  ink->green = 0.0;
  ink->blue = 0.0;
  ink->alpha = 0.0;
  style_rgba (widget, "color", ink);
  if (style_rgba (widget, "background-color", &background))
    eog_editor_icon_foreground (ink, &background);
  else
    eog_editor_icon_foreground (ink, NULL);
}

static void
log_icon_widget (EogCropPlugin *plugin,
                 const char *tag,
                 GtkWidget *widget,
                 cairo_t *cr,
                 const EogEditorIconColor *ink,
                 const EogEditorLineIconGeometry *geometry,
                 int *seen_width,
                 int *seen_height,
                 unsigned *seen_flags,
                 gboolean *seen)
{
  GtkAllocation allocation;
  GtkAllocation button_allocation;
  GtkRequisition preferred;
  GtkWidget *button;
  double clip_x1 = 0;
  double clip_y1 = 0;
  double clip_x2 = 0;
  double clip_y2 = 0;
  unsigned flags;
  gboolean changed;

  if (!editor_debug_enabled () || widget == NULL)
    return;

  gtk_widget_get_allocation (widget, &allocation);
  gtk_widget_get_preferred_size (widget, NULL, &preferred);
  button = gtk_widget_get_ancestor (widget, GTK_TYPE_BUTTON);
  if (button != NULL)
    gtk_widget_get_allocation (button, &button_allocation);
  else
    button_allocation = allocation;
  flags = gtk_widget_get_state_flags (button != NULL ? button : widget);
  changed = !*seen || allocation.width != *seen_width || allocation.height != *seen_height ||
            (seen_flags != NULL && flags != *seen_flags);
  if (!changed)
    return;

  *seen = TRUE;
  *seen_width = allocation.width;
  *seen_height = allocation.height;
  if (seen_flags != NULL)
    *seen_flags = flags;
  if (cr != NULL)
    cairo_clip_extents (cr, &clip_x1, &clip_y1, &clip_x2, &clip_y2);
  editor_debug (tag,
                "button %dx%d allocation %dx%d preferred %dx%d visible %d mapped %d realized %d flags %u rgba %.2f %.2f %.2f %.2f clip %.1f,%.1f %.1fx%.1f",
                button_allocation.width,
                button_allocation.height,
                allocation.width,
                allocation.height,
                preferred.width,
                preferred.height,
                gtk_widget_get_visible (widget),
                gtk_widget_get_mapped (widget),
                gtk_widget_get_realized (widget),
                flags,
                ink != NULL ? ink->red : 0.0,
                ink != NULL ? ink->green : 0.0,
                ink != NULL ? ink->blue : 0.0,
                ink != NULL ? ink->alpha : 0.0,
                clip_x1,
                clip_y1,
                clip_x2 - clip_x1,
                clip_y2 - clip_y1);
  if (geometry != NULL) {
    editor_debug (tag,
                  "line %.1f,%.1f to %.1f,%.1f strip %.1f,%.1f %.1fx%.1f",
                  geometry->x1,
                  geometry->y1,
                  geometry->x2,
                  geometry->y2,
                  geometry->strip_x,
                  geometry->strip_y,
                  geometry->strip_width,
                  geometry->strip_height);
  }
  if (allocation.width < 2 || allocation.height < 2 || !gtk_widget_get_visible (widget)) {
    if (widget == plugin->line_icon && !plugin->line_icon_warned) {
      plugin->line_icon_warned = TRUE;
      g_warning ("Editor: the Line icon is not drawable (%dx%d, visible %d, mapped %d)",
                 allocation.width,
                 allocation.height,
                 gtk_widget_get_visible (widget),
                 gtk_widget_get_mapped (widget));
    }
  }
}

static gboolean
on_select_icon_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  EogEditorIconColor ink;

  gtk_widget_get_allocation (widget, &allocation);
  resolve_icon_ink (widget, &ink);
  log_icon_widget (plugin,
                   "[Editor][SelectIcon]",
                   widget,
                   cr,
                   &ink,
                   NULL,
                   &plugin->select_icon_log_width,
                   &plugin->select_icon_log_height,
                   NULL,
                   &plugin->select_icon_log_seen);
  cairo_set_source_rgba (cr, ink.red, ink.green, ink.blue, ink.alpha);
  cairo_translate (cr, (allocation.width - 16) / 2.0, (allocation.height - 16) / 2.0);
  cairo_move_to (cr, 3, 2);
  cairo_line_to (cr, 3, 13);
  cairo_line_to (cr, 6.2, 9.6);
  cairo_line_to (cr, 9.4, 13.2);
  cairo_line_to (cr, 11.2, 11.6);
  cairo_line_to (cr, 8.0, 8.0);
  cairo_line_to (cr, 13, 7.6);
  cairo_close_path (cr);
  cairo_fill (cr);
  return TRUE;
}

static gboolean
on_line_icon_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  EogEditorIconColor ink;
  EogEditorLineIconGeometry geometry;

  gtk_widget_get_allocation (widget, &allocation);
  resolve_icon_ink (widget, &ink);
  eog_editor_line_icon_geometry (20, 22, &geometry);
  log_icon_widget (plugin,
                   "[Editor][LineIcon]",
                   widget,
                   cr,
                   &ink,
                   &geometry,
                   &plugin->line_icon_log_width,
                   &plugin->line_icon_log_height,
                   &plugin->line_icon_log_flags,
                   &plugin->line_icon_log_seen);
  eog_editor_line_icon_paint (cr, allocation.width, allocation.height, &ink, plugin->line_color);
  return TRUE;
}

static void
on_tool_state_changed (GtkWidget *button, GtkStateFlags flags G_GNUC_UNUSED, gpointer data G_GNUC_UNUSED)
{
  GtkWidget *icon = g_object_get_data (G_OBJECT (button), "editor-icon");
  if (icon != NULL)
    gtk_widget_queue_draw (icon);
}

static void
on_tool_style_updated (GtkWidget *button, gpointer data G_GNUC_UNUSED)
{
  on_tool_state_changed (button, 0, NULL);
}

static GtkCssProvider *
editor_tool_css (void)
{
  static GtkCssProvider *provider;
  const char *css =
    ".editor-toolbar {"
    "  background-color: @theme_bg_color;"
    "  padding: 6px 4px 4px 4px;"
    "}"
    ".editor-tool-button {"
    "  background-image: none;"
    "  background-color: transparent;"
    "  border: none;"
    "  box-shadow: none;"
    "  padding: 0;"
    "  min-width: 34px;"
    "  min-height: 34px;"
    "}"
    ".editor-tool-button:hover:not(:checked) {"
    "  background-color: alpha(currentColor, 0.10);"
    "}"
    ".editor-tool-button:checked,"
    ".editor-tool-button:checked:hover {"
    "  background-color: @theme_selected_bg_color;"
    "  color: @theme_selected_fg_color;"
    "}"
".editor-tool-button:disabled {"
"  opacity: 0.45;"
"}"
".editor-export-notice {"
"  background-color: @theme_bg_color;"
"  color: @theme_fg_color;"
"  padding: 6px 10px;"
"  border-radius: 4px;"
"}";

  if (provider == NULL) {
    provider = gtk_css_provider_new ();
    gtk_css_provider_load_from_data (provider, css, -1, NULL);
  }
  return provider;
}

static GtkWidget *
make_tool_button (const char *tooltip, const char *accessible)
{
  GtkWidget *button = gtk_toggle_button_new ();
  GtkStyleContext *context = gtk_widget_get_style_context (button);

  gtk_style_context_add_class (context, "editor-tool-button");
  gtk_style_context_add_provider (context,
                                  GTK_STYLE_PROVIDER (editor_tool_css ()),
                                  GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  gtk_button_set_always_show_image (GTK_BUTTON (button), TRUE);
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_widget_set_tooltip_text (button, tooltip);
  atk_object_set_name (gtk_widget_get_accessible (button), accessible);
  gtk_widget_set_size_request (button, 34, 34);
  g_signal_connect (button, "state-flags-changed", G_CALLBACK (on_tool_state_changed), NULL);
  g_signal_connect (button, "style-updated", G_CALLBACK (on_tool_style_updated), NULL);
  return button;
}

static GtkWidget *
select_tool_icon (EogCropPlugin *plugin)
{
  GtkWidget *area = gtk_drawing_area_new ();
  gtk_widget_set_size_request (area, 16, 16);
  g_signal_connect (area, "draw", G_CALLBACK (on_select_icon_draw), plugin);
  return area;
}

static void request_eyedropper (EogCropPlugin *plugin, EogEditorColorTarget target);



static void
on_line_palette_color (gpointer user_data, guint32 color, gboolean enable G_GNUC_UNUSED)
{
  EogCropPlugin *plugin = user_data;
  choose_line_color (plugin, color, TRUE);
  eog_editor_color_palettes_refresh_all_recents ();
}

static void
on_line_palette_eyedropper (gpointer user_data)
{
  request_eyedropper (user_data, EOG_EDITOR_COLOR_TARGET_LINE);
}

static void
build_line_popover (EogCropPlugin *plugin)
{
  GtkWidget *box;
  GtkWidget *widths;
  int index;

  plugin->line_popover = gtk_popover_new (plugin->line_tool_button);
  gtk_popover_set_position (GTK_POPOVER (plugin->line_popover), GTK_POS_RIGHT);
  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_widget_set_size_request (box, 440, -1);
  gtk_container_set_border_width (GTK_CONTAINER (box), 8);
  widths = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  for (index = 0; index < 4; index++) {
    GtkWidget *button = gtk_button_new ();
    GtkWidget *area = gtk_drawing_area_new ();
    gtk_widget_set_size_request (area, 36, 22);
    g_object_set_data (G_OBJECT (area), "editor-width", GINT_TO_POINTER (editor_widths[index]));
    g_object_set_data (G_OBJECT (button), "editor-width", GINT_TO_POINTER (editor_widths[index]));
    g_signal_connect (area, "draw", G_CALLBACK (on_preset_draw), plugin);
    gtk_container_add (GTK_CONTAINER (button), area);
    {
      char *tip = g_strdup_printf (_("%d px"), editor_widths[index]);
      gtk_widget_set_tooltip_text (button, tip);
      g_free (tip);
    }
    g_signal_connect (button, "clicked", G_CALLBACK (on_width_preset), plugin);
    plugin->width_presets[index] = button;
    gtk_box_pack_start (GTK_BOX (widths), button, FALSE, FALSE, 0);
  }
  plugin->width_spin = gtk_spin_button_new_with_range (1, 100, 1);
  gtk_entry_set_width_chars (GTK_ENTRY (plugin->width_spin), 3);
  gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->width_spin), plugin->line_stroke);
  g_signal_connect (plugin->width_spin, "value-changed", G_CALLBACK (on_width_spin), plugin);
  gtk_box_pack_start (GTK_BOX (widths), plugin->width_spin, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), widths, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), gtk_separator_new (GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 0);

  eog_editor_color_palette_init (&plugin->line_colors, FALSE,
                                 on_line_palette_color, on_line_palette_eyedropper, plugin);
  gtk_box_pack_start (GTK_BOX (box), plugin->line_colors.box, FALSE, FALSE, 0);
  for (index = 0; index < EOG_EDITOR_RECENT_LIMIT; index++)
    plugin->recent_buttons[index] = plugin->line_colors.recent[index];

  gtk_container_add (GTK_CONTAINER (plugin->line_popover), box);
  gtk_widget_show_all (box);
  eog_editor_color_palette_refresh (&plugin->line_colors, plugin->line_color, TRUE, TRUE);
  g_signal_connect (plugin->line_popover, "closed", G_CALLBACK (on_popover_closed), plugin);
}

#define EOG_EDITOR_TOOLBAR_WIDTH 42

static GtkWidget *
toolbar_overlay_host (GtkWidget *view)
{
  GtkWidget *cursor;

  for (cursor = gtk_widget_get_parent (view); cursor != NULL; cursor = gtk_widget_get_parent (cursor)) {
    if (GTK_IS_OVERLAY (cursor))
      return cursor;
  }
  return NULL;
}

static void
restore_toolbar_margin (EogCropPlugin *plugin)
{
  GtkWidget *view;

  if (!plugin->toolbar_margin_active || plugin->window == NULL) {
    plugin->toolbar_margin_active = FALSE;
    return;
  }

  view = eog_window_get_view (plugin->window);
  if (view != NULL)
    gtk_widget_set_margin_start (view, plugin->saved_margin_start);
  plugin->toolbar_margin_active = FALSE;
}

static gboolean
on_toolbar_child_position (GtkOverlay *overlay,
                           GtkWidget *widget,
                           GdkRectangle *allocation,
                           EogCropPlugin *plugin)
{
  GtkWidget *view;
  int view_x = 0;
  int view_y = 0;
  int gap;

  if (widget != plugin->toolbar)
    return FALSE;
  view = plugin->window != NULL ? eog_window_get_view (plugin->window) : NULL;
  if (view == NULL ||
      !gtk_widget_translate_coordinates (view, GTK_WIDGET (overlay), 0, 0, &view_x, &view_y))
    return FALSE;

  gap = view_x;
  if (gap >= 36 && gap <= 64) {
    allocation->x = 0;
    allocation->width = gap;
  } else {
    allocation->width = EOG_EDITOR_TOOLBAR_WIDTH;
    allocation->x = view_x - EOG_EDITOR_TOOLBAR_WIDTH;
    if (allocation->x < 0)
      allocation->x = 0;
  }
  allocation->y = view_y;
  allocation->height = gtk_widget_get_allocated_height (view);
  if (allocation->height < 80)
    allocation->height = 80;
  return TRUE;
}

static void
install_toolbar (EogCropPlugin *plugin, GtkWidget *view)
{
  GtkWidget *host;
  GtkWidget *crop_image;
  GtkWidget *line_icon;
  GtkStyleContext *context;

  if (plugin->toolbar != NULL)
    return;

  editor_debug_ancestors ("[Editor][Toolbar]", view);
  host = toolbar_overlay_host (view);
  if (host == NULL) {
    g_warning ("Editor: no overlay is available for the tool toolbar");
    editor_debug ("[Editor][Toolbar]", "no overlay host; toolbar was not created");
    return;
  }

  plugin->saved_margin_start = gtk_widget_get_margin_start (view);
  gtk_widget_set_margin_start (view, plugin->saved_margin_start + EOG_EDITOR_TOOLBAR_WIDTH);
  plugin->toolbar_margin_active = TRUE;

  plugin->toolbar = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  gtk_widget_set_size_request (plugin->toolbar, EOG_EDITOR_TOOLBAR_WIDTH, -1);
  context = gtk_widget_get_style_context (plugin->toolbar);
  gtk_style_context_add_class (context, "editor-toolbar");
  gtk_style_context_add_provider (context,
                                  GTK_STYLE_PROVIDER (editor_tool_css ()),
                                  GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

  plugin->select_tool_button = make_tool_button (_("Select (V)"), _("Select"));
  g_object_set_data (G_OBJECT (plugin->select_tool_button), "editor-icon", select_tool_icon (plugin));
  gtk_widget_show (g_object_get_data (G_OBJECT (plugin->select_tool_button), "editor-icon"));
  gtk_button_set_image (GTK_BUTTON (plugin->select_tool_button),
                        g_object_get_data (G_OBJECT (plugin->select_tool_button), "editor-icon"));

  plugin->crop_tool_button = make_tool_button (_("Crop (C)"), _("Crop"));
  crop_image = crop_button_image (GTK_WIDGET (plugin->window));
  gtk_button_set_image (GTK_BUTTON (plugin->crop_tool_button), crop_image);
  gtk_button_set_always_show_image (GTK_BUTTON (plugin->crop_tool_button), TRUE);

  plugin->line_tool_button = make_tool_button (_("Line (L)"), _("Line"));
  /* GtkButton shows only the image widget. An overlay's children stay
   * invisible, which left this button empty. The drawing area itself is
   * the image, the same arrangement Select uses. */
  line_icon = gtk_drawing_area_new ();
  gtk_widget_set_size_request (line_icon, 20, 22);
  g_signal_connect (line_icon, "draw", G_CALLBACK (on_line_icon_draw), plugin);
  plugin->line_icon = line_icon;
  g_object_set_data (G_OBJECT (plugin->line_tool_button), "editor-icon", line_icon);
  gtk_widget_show (line_icon);
  gtk_button_set_image (GTK_BUTTON (plugin->line_tool_button), line_icon);
  gtk_button_set_always_show_image (GTK_BUTTON (plugin->line_tool_button), TRUE);

  g_signal_connect (plugin->select_tool_button, "toggled", G_CALLBACK (on_tool_toggled), plugin);
  g_signal_connect (plugin->crop_tool_button, "toggled", G_CALLBACK (on_tool_toggled), plugin);
  g_signal_connect (plugin->line_tool_button, "toggled", G_CALLBACK (on_tool_toggled), plugin);
  g_signal_connect (plugin->select_tool_button, "button-press-event", G_CALLBACK (on_tool_button_press), plugin);
  g_signal_connect (plugin->crop_tool_button, "button-press-event", G_CALLBACK (on_tool_button_press), plugin);
  g_signal_connect (plugin->line_tool_button, "button-press-event", G_CALLBACK (on_tool_button_press), plugin);
  gtk_box_pack_start (GTK_BOX (plugin->toolbar), plugin->select_tool_button, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (plugin->toolbar), plugin->crop_tool_button, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (plugin->toolbar), plugin->line_tool_button, FALSE, FALSE, 0);

  plugin->rect_tool_button = make_tool_button (_("Rectangle (R)"), _("Rectangle"));
  {
    GtkWidget *rect_icon = gtk_drawing_area_new ();
    gtk_widget_set_size_request (rect_icon, 20, 22);
    g_signal_connect (rect_icon, "draw", G_CALLBACK (on_rect_icon_draw), plugin);
    plugin->rect_icon = rect_icon;
    g_object_set_data (G_OBJECT (plugin->rect_tool_button), "editor-icon", rect_icon);
    gtk_widget_show (rect_icon);
    gtk_button_set_image (GTK_BUTTON (plugin->rect_tool_button), rect_icon);
    gtk_button_set_always_show_image (GTK_BUTTON (plugin->rect_tool_button), TRUE);
  }
  g_signal_connect (plugin->rect_tool_button, "toggled", G_CALLBACK (on_tool_toggled), plugin);
  g_signal_connect (plugin->rect_tool_button, "button-press-event", G_CALLBACK (on_tool_button_press), plugin);
  gtk_box_pack_start (GTK_BOX (plugin->toolbar), plugin->rect_tool_button, FALSE, FALSE, 0);

  plugin->ellipse_tool_button = make_tool_button (_("Ellipse (O)"), _("Ellipse"));
  {
    GtkWidget *ellipse_icon = gtk_drawing_area_new ();
    gtk_widget_set_size_request (ellipse_icon, 20, 22);
    g_signal_connect (ellipse_icon, "draw", G_CALLBACK (on_ellipse_icon_draw), plugin);
    plugin->ellipse_icon = ellipse_icon;
    g_object_set_data (G_OBJECT (plugin->ellipse_tool_button), "editor-icon", ellipse_icon);
    gtk_widget_show (ellipse_icon);
    gtk_button_set_image (GTK_BUTTON (plugin->ellipse_tool_button), ellipse_icon);
    gtk_button_set_always_show_image (GTK_BUTTON (plugin->ellipse_tool_button), TRUE);
  }
  g_signal_connect (plugin->ellipse_tool_button, "toggled", G_CALLBACK (on_tool_toggled), plugin);
  g_signal_connect (plugin->ellipse_tool_button, "button-press-event", G_CALLBACK (on_tool_button_press), plugin);
  gtk_box_pack_start (GTK_BOX (plugin->toolbar), plugin->ellipse_tool_button, FALSE, FALSE, 0);

  plugin->pencil_tool_button = make_tool_button (_("Pencil (P)"), _("Pencil"));
  {
    GtkWidget *pencil_icon = gtk_drawing_area_new ();
    gtk_widget_set_size_request (pencil_icon, 20, 22);
    g_signal_connect (pencil_icon, "draw", G_CALLBACK (on_pencil_icon_draw), plugin);
    plugin->pencil_icon = pencil_icon;
    g_object_set_data (G_OBJECT (plugin->pencil_tool_button), "editor-icon", pencil_icon);
    gtk_widget_show (pencil_icon);
    gtk_button_set_image (GTK_BUTTON (plugin->pencil_tool_button), pencil_icon);
    gtk_button_set_always_show_image (GTK_BUTTON (plugin->pencil_tool_button), TRUE);
  }
  g_signal_connect (plugin->pencil_tool_button, "toggled", G_CALLBACK (on_tool_toggled), plugin);
  g_signal_connect (plugin->pencil_tool_button, "button-press-event", G_CALLBACK (on_tool_button_press), plugin);
  gtk_box_pack_start (GTK_BOX (plugin->toolbar), plugin->pencil_tool_button, FALSE, FALSE, 0);


  plugin->text_tool_button = make_tool_button (_("Text (T)"), _("Text"));
  {
    GtkWidget *text_icon = gtk_drawing_area_new ();
    gtk_widget_set_size_request (text_icon, 20, 22);
    g_signal_connect (text_icon, "draw", G_CALLBACK (on_text_icon_draw), plugin);
    plugin->text_icon = text_icon;
    g_object_set_data (G_OBJECT (plugin->text_tool_button), "editor-icon", text_icon);
    gtk_widget_show (text_icon);
    gtk_button_set_image (GTK_BUTTON (plugin->text_tool_button), text_icon);
    gtk_button_set_always_show_image (GTK_BUTTON (plugin->text_tool_button), TRUE);
  }
  g_signal_connect (plugin->text_tool_button, "toggled", G_CALLBACK (on_tool_toggled), plugin);
  g_signal_connect (plugin->text_tool_button, "button-press-event", G_CALLBACK (on_tool_button_press), plugin);
  gtk_box_pack_start (GTK_BOX (plugin->toolbar), plugin->text_tool_button, FALSE, FALSE, 0);

  build_line_popover (plugin);
  build_rect_popover (plugin);
  build_ellipse_popover (plugin);
  build_pencil_popover (plugin);
  build_text_popover (plugin);

  plugin->toolbar_position_id =
    g_signal_connect (host, "get-child-position", G_CALLBACK (on_toolbar_child_position), plugin);
  gtk_overlay_add_overlay (GTK_OVERLAY (host), plugin->toolbar);
  gtk_overlay_set_overlay_pass_through (GTK_OVERLAY (host), plugin->toolbar, FALSE);
  gtk_overlay_reorder_overlay (GTK_OVERLAY (host), plugin->toolbar, -1);
  gtk_widget_show_all (plugin->toolbar);
  if (plugin->line_popover != NULL)
    gtk_widget_hide (plugin->line_popover);
  if (plugin->rect_popover != NULL)
    gtk_widget_hide (plugin->rect_popover);
  if (plugin->ellipse_popover != NULL)
    gtk_widget_hide (plugin->ellipse_popover);
  if (plugin->pencil_popover != NULL)
    gtk_widget_hide (plugin->pencil_popover);
  if (plugin->text_popover != NULL)
    gtk_widget_hide (plugin->text_popover);
  sync_tool_buttons (plugin);
  editor_debug ("[Editor][Toolbar]",
                "created on %s using a %d px start margin; visible %d",
                editor_widget_type (host),
                EOG_EDITOR_TOOLBAR_WIDTH,
                gtk_widget_get_visible (plugin->toolbar));
}

static void
remove_toolbar (EogCropPlugin *plugin)
{
  int index;

  commit_line_style (plugin);
  commit_rect_style (plugin);
  commit_ellipse_style (plugin);
  commit_pencil_style (plugin);
  commit_text_style (plugin);
  cancel_line_gesture (plugin);
  cancel_rect_gesture (plugin);
  cancel_ellipse_gesture (plugin);
  cancel_pencil_gesture (plugin);
  cancel_text_gesture (plugin);
  if (plugin->text_editing)
    destroy_text_editor (plugin);
  if (plugin->line_popover != NULL)
    gtk_widget_destroy (plugin->line_popover);
  if (plugin->rect_popover != NULL)
    gtk_widget_destroy (plugin->rect_popover);
  if (plugin->ellipse_popover != NULL)
    gtk_widget_destroy (plugin->ellipse_popover);
  if (plugin->pencil_popover != NULL)
    gtk_widget_destroy (plugin->pencil_popover);
  if (plugin->text_popover != NULL)
    gtk_widget_destroy (plugin->text_popover);
  plugin->line_popover = NULL;
  plugin->rect_popover = NULL;
  plugin->ellipse_popover = NULL;
  plugin->pencil_popover = NULL;
  plugin->text_popover = NULL;
  plugin->rect_icon = NULL;
  plugin->rect_width_box = NULL;
  plugin->rect_width_spin = NULL;
  plugin->rect_radius_spin = NULL;
  plugin->rect_border_target = NULL;
  plugin->rect_fill_target = NULL;
  plugin->width_spin = NULL;
  plugin->line_icon = NULL;
  if (plugin->toolbar != NULL) {
    GtkWidget *host = gtk_widget_get_parent (plugin->toolbar);
    if (host != NULL && plugin->toolbar_position_id != 0)
      g_signal_handler_disconnect (host, plugin->toolbar_position_id);
    plugin->toolbar_position_id = 0;
    gtk_widget_destroy (plugin->toolbar);
  }
  plugin->toolbar = NULL;
  plugin->tool_row = NULL;
  plugin->select_tool_button = NULL;
  plugin->crop_tool_button = NULL;
  plugin->line_tool_button = NULL;
  plugin->rect_tool_button = NULL;
  plugin->ellipse_tool_button = NULL;
  plugin->ellipse_icon = NULL;
  plugin->ellipse_width_box = NULL;
  plugin->ellipse_width_spin = NULL;
  plugin->ellipse_border_target = NULL;
  plugin->ellipse_fill_target = NULL;
  plugin->pencil_tool_button = NULL;
  plugin->pencil_icon = NULL;
  plugin->pencil_width_spin = NULL;
  plugin->text_tool_button = NULL;
  plugin->text_icon = NULL;
  for (index = 0; index < 5; index++) {
    plugin->recent_buttons[index] = NULL;
    plugin->rect_recent_buttons[index] = NULL;
    plugin->ellipse_recent_buttons[index] = NULL;
    plugin->pencil_recent_buttons[index] = NULL;
  }
  for (index = 0; index < 3; index++) {
    plugin->rect_mode_buttons[index] = NULL;
    plugin->ellipse_mode_buttons[index] = NULL;
  }
  for (index = 0; index < 4; index++) {
    plugin->pencil_width_presets[index] = NULL;
    plugin->pencil_smooth_buttons[index] = NULL;
  }
  restore_toolbar_margin (plugin);
  editor_debug ("[Editor][Toolbar]", "removed");
}

#include "eog-editor-rect.inc"
#include "eog-editor-ellipse.inc"
#include "eog-editor-pencil.inc"
#include "eog-editor-text.inc"
#include "eog-editor-eyedropper.inc"
