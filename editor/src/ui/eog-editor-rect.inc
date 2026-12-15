/*
 * Rectangle tool. Geometry stays in original-image pixels. The popover
 * uses independent Border and Fill color sections.
 */

static void request_eyedropper (EogCropPlugin *plugin, EogEditorColorTarget target);
static void apply_color_target (EogCropPlugin *plugin,
                               EogEditorColorTarget target,
                               guint32 color,
                               gboolean enable,
                               gboolean push_recent);

static guint32
rect_target_color (const EogCropPlugin *plugin)
{
  if (plugin->rect_color_target == 1)
    return plugin->rect_fill;
  return plugin->rect_border;
}

static guint32
rect_icon_color (const EogCropPlugin *plugin)
{
  if (plugin->rect_mode == EOG_EDITOR_RECT_FILL)
    return plugin->rect_fill;
  return plugin->rect_border;
}

static void
load_rectangle_prefs (EogCropPlugin *plugin)
{
  eog_editor_prefs_get_rectangle (&plugin->rect_border,
                                  &plugin->rect_fill,
                                  &plugin->rect_stroke,
                                  &plugin->rect_mode,
                                  &plugin->rect_radius);
  if (plugin->rect_mode == EOG_EDITOR_RECT_FILL)
    plugin->rect_color_target = 1;
  else if (plugin->rect_mode == EOG_EDITOR_RECT_OUTLINE)
    plugin->rect_color_target = 0;
}

static void
remember_rectangle_style (EogCropPlugin *plugin)
{
  eog_editor_prefs_set_rectangle (plugin->rect_border,
                                  plugin->rect_fill,
                                  plugin->rect_stroke,
                                  plugin->rect_mode,
                                  plugin->rect_radius);
}

static void
apply_rectangle_style (EogCropPlugin *plugin)
{
  EogEditorRect rect;

  remember_rectangle_style (plugin);
  if (!plugin->have_rect_selected || plugin->sheet == NULL)
    return;
  if (!plugin->rect_style_pending) {
    if (!eog_editor_sheet_find_rect (plugin->sheet, plugin->selected_rect, &plugin->rect_style_before))
      return;
    plugin->rect_style_pending = TRUE;
  }
  rect = plugin->rect_style_before;
  rect.border_rgb = plugin->rect_border;
  rect.fill_rgb = plugin->rect_fill;
  rect.stroke = plugin->rect_stroke;
  rect.mode = plugin->rect_mode;
  rect.radius = plugin->rect_radius;
  eog_editor_sheet_set_rect (plugin->sheet, NULL, &rect, FALSE);
  if (plugin->rect_icon != NULL)
    gtk_widget_queue_draw (plugin->rect_icon);
  invalidate_all (plugin);
}

static void
commit_rect_style (EogCropPlugin *plugin)
{
  if (!plugin->rect_style_pending || plugin->sheet == NULL)
    return;
  eog_editor_sheet_record_rect (plugin->sheet, &plugin->edit, &plugin->rect_style_before);
  plugin->rect_style_pending = FALSE;
}

static void
cancel_rect_gesture (EogCropPlugin *plugin)
{
  if (!plugin->rect_gesture)
    return;
  if (plugin->rect_gesture_kind != EOG_EDITOR_RECT_DRAW && plugin->sheet != NULL)
    eog_editor_sheet_set_rect (plugin->sheet, NULL, &plugin->rect_gesture_before, FALSE);
  plugin->rect_gesture = FALSE;
  plugin->rect_preview_active = FALSE;
  release_pointer (plugin);
  invalidate_all (plugin);
}

static void
adopt_rect_style (EogCropPlugin *plugin, const EogEditorRect *rect)
{
  plugin->rect_border = rect->border_rgb;
  plugin->rect_fill = rect->fill_rgb;
  plugin->rect_stroke = rect->stroke;
  plugin->rect_mode = rect->mode;
  plugin->rect_radius = (int) (rect->radius + 0.5);
  if (plugin->rect_mode == EOG_EDITOR_RECT_FILL)
    plugin->rect_color_target = 1;
  else if (plugin->rect_mode == EOG_EDITOR_RECT_OUTLINE)
    plugin->rect_color_target = 0;
}

static gboolean
rect_widget_box (EogCropPlugin *plugin,
                 const EogEditorRect *rect,
                 double *x,
                 double *y,
                 double *width,
                 double *height)
{
  EogCropRect working = eog_crop_edit_working (&plugin->edit);
  double lx, ly, lx2, ly2, wx, wy, wx2, wy2;

  eog_editor_line_to_local (&working, rect->x, rect->y, &lx, &ly);
  eog_editor_line_to_local (&working, rect->x + rect->width, rect->y + rect->height, &lx2, &ly2);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx, ly, &wx, &wy);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx2, ly2, &wx2, &wy2);
  *x = wx;
  *y = wy;
  *width = wx2 - wx;
  *height = wy2 - wy;
  return TRUE;
}

static int
cursor_for_rect_handle (int hit)
{
  switch (hit) {
    case EOG_EDITOR_RECT_HIT_N:
    case EOG_EDITOR_RECT_HIT_S:
      return EOG_CROP_CURSOR_NS;
    case EOG_EDITOR_RECT_HIT_E:
    case EOG_EDITOR_RECT_HIT_W:
      return EOG_CROP_CURSOR_EW;
    case EOG_EDITOR_RECT_HIT_NW:
    case EOG_EDITOR_RECT_HIT_SE:
      return EOG_CROP_CURSOR_NWSE;
    case EOG_EDITOR_RECT_HIT_NE:
    case EOG_EDITOR_RECT_HIT_SW:
      return EOG_CROP_CURSOR_NESW;
    case EOG_EDITOR_RECT_HIT_BODY:
      return EOG_CROP_CURSOR_MOVE;
    default:
      return EOG_CROP_CURSOR_ARROW;
  }
}

static double
rect_hit_tolerance (const EogCropPlugin *plugin)
{
  if (plugin->geom.zoom <= 0.0)
    return 4.0;
  return 4.0 / plugin->geom.zoom;
}

static gboolean
pointer_hits_rect (EogCropPlugin *plugin, const EogEditorRect *rect, double widget_x, double widget_y)
{
  double image_x = 0.0;
  double image_y = 0.0;
  double original_x;
  double original_y;

  if (!pointer_to_image (plugin, widget_x, widget_y, &image_x, &image_y))
    return FALSE;
  local_to_original (plugin, image_x, image_y, &original_x, &original_y);
  return eog_editor_rect_contains (rect, original_x, original_y, rect_hit_tolerance (plugin));
}

static gboolean
selected_rect_handle (EogCropPlugin *plugin, double widget_x, double widget_y, EogEditorRectHit *hit)
{
  EogEditorRect rect;
  double x, y, width, height;

  if (!plugin->have_rect_selected || plugin->sheet == NULL)
    return FALSE;
  if (!eog_editor_sheet_find_rect (plugin->sheet, plugin->selected_rect, &rect))
    return FALSE;
  if (!rect_widget_box (plugin, &rect, &x, &y, &width, &height))
    return FALSE;
  *hit = eog_editor_rect_hit_handle (widget_x, widget_y, x, y, width, height,
                                     plugin->geom.viewport_width, plugin->geom.viewport_height);
  return *hit != EOG_EDITOR_RECT_HIT_NONE;
}

static int
rect_cursor_at (EogCropPlugin *plugin, double x, double y)
{
  EogEditorRectHit handle = EOG_EDITOR_RECT_HIT_NONE;
  int count = 0;
  const EogEditorItem *items;
  int index;

  if (selected_rect_handle (plugin, x, y, &handle))
    return cursor_for_rect_handle (handle);
  if (selected_ellipse_handle (plugin, x, y, &handle))
    return cursor_for_rect_handle (handle);
  if (selected_pencil_handle (plugin, x, y, &handle))
    return cursor_for_rect_handle (handle);
  items = eog_editor_sheet_items (plugin->sheet, &count);
  for (index = count - 1; index >= 0; index--) {
    if (items[index].kind == EOG_EDITOR_ITEM_LINE) {
      EogEditorLineHit line_hit = EOG_EDITOR_LINE_HIT_NONE;
      if (eog_editor_line_pick (&items[index].line, 1, &plugin->frame,
                                plugin->geom.image_width, plugin->geom.image_height,
                                eog_crop_edit_working (&plugin->edit).x,
                                eog_crop_edit_working (&plugin->edit).y,
                                x, y, &line_hit) >= 0)
        return -1;
    } else if (items[index].kind == EOG_EDITOR_ITEM_RECT &&
               pointer_hits_rect (plugin, &items[index].rect, x, y)) {
      return EOG_CROP_CURSOR_MOVE;
    } else if (items[index].kind == EOG_EDITOR_ITEM_ELLIPSE &&
               pointer_hits_ellipse (plugin, &items[index].ellipse, x, y)) {
      return EOG_CROP_CURSOR_MOVE;
    } else if (items[index].kind == EOG_EDITOR_ITEM_PENCIL &&
               pointer_hits_pencil (plugin, &items[index].pencil, x, y)) {
      return EOG_CROP_CURSOR_MOVE;
    }
  }
  return -1;
}

static void
clear_line_selection (EogCropPlugin *plugin)
{
  plugin->have_line_selected = FALSE;
  plugin->line_gesture = FALSE;
  plugin->preview_active = FALSE;
}

static void
clear_rect_selection (EogCropPlugin *plugin)
{
  commit_rect_style (plugin);
  plugin->have_rect_selected = FALSE;
  plugin->rect_gesture = FALSE;
  plugin->rect_preview_active = FALSE;
}

static EogEditorRect
rectangle_from_tool (const EogCropPlugin *plugin)
{
  EogEditorRect rect;

  memset (&rect, 0, sizeof rect);
  rect.border_rgb = plugin->rect_border;
  rect.fill_rgb = plugin->rect_fill;
  rect.stroke = plugin->rect_stroke;
  rect.mode = plugin->rect_mode;
  rect.radius = plugin->rect_radius;
  return rect;
}

static void
preview_from_pointer (EogCropPlugin *plugin, double x, double y, gboolean shift)
{
  double x2 = x;
  double y2 = y;
  EogEditorRect preview = rectangle_from_tool (plugin);
  EogCropRect working = eog_crop_edit_working (&plugin->edit);

  clamp_local (plugin, &x2, &y2);
  if (shift)
    eog_editor_rect_square (plugin->rect_press_x, plugin->rect_press_y, x2, y2,
                            plugin->geom.image_width, plugin->geom.image_height, &x2, &y2);
  eog_editor_rect_from_corners (plugin->rect_press_x, plugin->rect_press_y, x2, y2,
                                &preview.x, &preview.y, &preview.width, &preview.height);
  local_to_original (plugin, preview.x, preview.y, &preview.x, &preview.y);
  (void) working;
  plugin->rect_preview = preview;
  plugin->rect_preview_active = TRUE;
}

static void
update_rect_drag (EogCropPlugin *plugin, double widget_x, double widget_y, gboolean shift)
{
  double x = 0.0;
  double y = 0.0;
  EogEditorRect rect;

  if (!plugin->rect_gesture || !pointer_to_image (plugin, widget_x, widget_y, &x, &y))
    return;
  clamp_local (plugin, &x, &y);
  if (plugin->rect_gesture_kind == EOG_EDITOR_RECT_DRAW) {
    preview_from_pointer (plugin, x, y, shift);
    refresh_status (plugin);
    invalidate_overlay (plugin);
    return;
  }
  if (plugin->sheet == NULL ||
      !eog_editor_sheet_find_rect (plugin->sheet, plugin->selected_rect, &rect))
    return;
  rect = plugin->rect_gesture_before;
  if (plugin->rect_gesture_kind == EOG_EDITOR_RECT_MOVE) {
    eog_editor_rect_translate (&rect,
                               x - plugin->rect_press_x,
                               y - plugin->rect_press_y,
                               plugin->edit.original_width,
                               plugin->edit.original_height);
  } else {
    eog_editor_rect_resize (&plugin->rect_gesture_before,
                            (EogEditorRectHit) plugin->rect_gesture_kind,
                            x - plugin->rect_press_x,
                            y - plugin->rect_press_y,
                            shift,
                            plugin->edit.original_width,
                            plugin->edit.original_height,
                            &rect);
  }
  eog_editor_sheet_set_rect (plugin->sheet, NULL, &rect, FALSE);
  refresh_status (plugin);
  invalidate_overlay (plugin);
}

static void
finish_rect_gesture (EogCropPlugin *plugin, GdkEvent *event)
{
  gboolean shift;

  if (!plugin->rect_gesture)
    return;
  shift = event != NULL && (((GdkEventButton *) event)->state & GDK_SHIFT_MASK) != 0;
  if (plugin->rect_gesture_kind == EOG_EDITOR_RECT_DRAW) {
    double x = 0.0;
    double y = 0.0;
    unsigned id = 0;

    if (pointer_to_image (plugin, plugin->last_x, plugin->last_y, &x, &y))
      preview_from_pointer (plugin, x, y, shift);
    if (eog_editor_rect_is_drawable (plugin->rect_preview.width, plugin->rect_preview.height) &&
        eog_editor_sheet_add_rect (plugin->sheet, &plugin->edit, &plugin->rect_preview, &id)) {
      plugin->have_rect_selected = TRUE;
      plugin->selected_rect = id;
      plugin->have_line_selected = FALSE;
      remember_rectangle_style (plugin);
    }
  } else if (plugin->sheet != NULL) {
    eog_editor_sheet_record_rect (plugin->sheet, &plugin->edit, &plugin->rect_gesture_before);
  }
  plugin->rect_gesture = FALSE;
  plugin->rect_preview_active = FALSE;
  release_pointer (plugin);
  refresh_rect_controls (plugin);
  refresh_status (plugin);
  invalidate_all (plugin);
}

static gboolean
nudge_selected_rect (EogCropPlugin *plugin, double dx, double dy)
{
  EogEditorRect rect;

  if (!plugin->have_rect_selected || plugin->sheet == NULL)
    return FALSE;
  if (!eog_editor_sheet_find_rect (plugin->sheet, plugin->selected_rect, &rect))
    return FALSE;
  eog_editor_rect_translate (&rect, dx, dy, plugin->edit.original_width, plugin->edit.original_height);
  eog_editor_sheet_set_rect (plugin->sheet, &plugin->edit, &rect, TRUE);
  refresh_status (plugin);
  invalidate_all (plugin);
  return TRUE;
}

static void
begin_rect_draw (EogCropPlugin *plugin, GdkEventButton *event, double x, double y)
{
  clear_line_selection (plugin);
  commit_rect_style (plugin);
  clear_ellipse_selection (plugin);
  clear_pencil_selection (plugin);
  plugin->have_rect_selected = FALSE;
  plugin->rect_gesture = TRUE;
  plugin->rect_gesture_kind = EOG_EDITOR_RECT_DRAW;
  plugin->rect_press_x = x;
  plugin->rect_press_y = y;
  plugin->rect_preview_active = FALSE;
  grab_pointer (plugin, (GdkEvent *) event);
}

static void
begin_rect_edit (EogCropPlugin *plugin, GdkEventButton *event, const EogEditorRect *rect, int kind, double x, double y)
{
  commit_rect_style (plugin);
  clear_line_selection (plugin);
  clear_ellipse_selection (plugin);
  clear_pencil_selection (plugin);
  plugin->have_rect_selected = TRUE;
  plugin->selected_rect = rect->id;
  plugin->rect_gesture_before = *rect;
  adopt_rect_style (plugin, rect);
  plugin->rect_gesture = TRUE;
  plugin->rect_gesture_kind = kind;
  plugin->rect_press_x = x;
  plugin->rect_press_y = y;
  grab_pointer (plugin, (GdkEvent *) event);
  refresh_rect_controls (plugin);
}

static gboolean
annotation_press (EogCropPlugin *plugin, GdkEventButton *event)
{
  double x = 0.0;
  double y = 0.0;
  EogEditorRectHit handle = EOG_EDITOR_RECT_HIT_NONE;
  int count = 0;
  const EogEditorItem *items;
  int index;

  commit_line_style (plugin);
  commit_rect_style (plugin);
  commit_ellipse_style (plugin);
  commit_pencil_style (plugin);
  commit_text_style (plugin);
  update_transform (NULL, plugin);
  if (!pointer_to_image (plugin, event->x, event->y, &x, &y))
    return TRUE;
  clamp_local (plugin, &x, &y);

  if (plugin->text_editing) {
    if (plugin->have_text_selected &&
        eog_editor_sheet_find_text (plugin->sheet, plugin->selected_text, NULL) &&
        pointer_hits_text (plugin, &plugin->text_edit_snapshot, event->x, event->y))
      return TRUE;
    confirm_text_editing (plugin);
  }

  if (tool_is_pencil (plugin)) {
    begin_pencil_draw (plugin, event, x, y);
    apply_cursor (plugin, EOG_CROP_CURSOR_CROSSHAIR);
    gtk_widget_grab_focus (plugin->overlay);
    refresh_status (plugin);
    invalidate_all (plugin);
    return TRUE;
  }
  if (tool_is_text (plugin)) {
    begin_text_draw (plugin, event, x, y);
    apply_cursor (plugin, EOG_CROP_CURSOR_CROSSHAIR);
    gtk_widget_grab_focus (plugin->overlay);
    refresh_status (plugin);
    invalidate_all (plugin);
    return TRUE;
  }

  if (selected_rect_handle (plugin, event->x, event->y, &handle)) {
    EogEditorRect rect;
    if (eog_editor_sheet_find_rect (plugin->sheet, plugin->selected_rect, &rect)) {
      begin_rect_edit (plugin, event, &rect, handle, x, y);
      apply_cursor (plugin, cursor_for_rect_handle (handle));
      gtk_widget_grab_focus (plugin->overlay);
      refresh_status (plugin);
      invalidate_all (plugin);
      return TRUE;
    }
  }
  if (selected_ellipse_handle (plugin, event->x, event->y, &handle)) {
    EogEditorEllipse ellipse;
    if (eog_editor_sheet_find_ellipse (plugin->sheet, plugin->selected_ellipse, &ellipse)) {
      begin_ellipse_edit (plugin, event, &ellipse, handle, x, y);
      apply_cursor (plugin, cursor_for_rect_handle (handle));
      gtk_widget_grab_focus (plugin->overlay);
      refresh_status (plugin);
      invalidate_all (plugin);
      return TRUE;
    }
  }
  if (selected_pencil_handle (plugin, event->x, event->y, &handle)) {
    EogEditorPencil pencil;
    if (eog_editor_sheet_find_pencil (plugin->sheet, plugin->selected_pencil, &pencil)) {
      begin_pencil_edit (plugin, event, &pencil, handle, x, y);
      apply_cursor (plugin, cursor_for_rect_handle (handle));
      gtk_widget_grab_focus (plugin->overlay);
      refresh_status (plugin);
      invalidate_all (plugin);
      return TRUE;
    }
  }
  if (selected_text_handle (plugin, event->x, event->y, &handle)) {
    EogEditorText text;
    if (eog_editor_sheet_find_text (plugin->sheet, plugin->selected_text, &text)) {
      begin_text_edit (plugin, event, &text, handle, x, y);
      apply_cursor (plugin, cursor_for_rect_handle (handle));
      gtk_widget_grab_focus (plugin->overlay);
      refresh_status (plugin);
      invalidate_all (plugin);
      return TRUE;
    }
  }

  items = eog_editor_sheet_items (plugin->sheet, &count);
  for (index = count - 1; index >= 0; index--) {
    if (items[index].kind == EOG_EDITOR_ITEM_LINE) {
      EogEditorLineHit line_hit = EOG_EDITOR_LINE_HIT_NONE;
      EogCropRect working = eog_crop_edit_working (&plugin->edit);
      if (eog_editor_line_pick (&items[index].line, 1, &plugin->frame,
                                plugin->geom.image_width, plugin->geom.image_height,
                                working.x, working.y, event->x, event->y, &line_hit) >= 0)
        break;
    } else if (items[index].kind == EOG_EDITOR_ITEM_RECT &&
               pointer_hits_rect (plugin, &items[index].rect, event->x, event->y)) {
      begin_rect_edit (plugin, event, &items[index].rect, EOG_EDITOR_RECT_MOVE, x, y);
      apply_cursor (plugin, EOG_CROP_CURSOR_MOVE);
      gtk_widget_grab_focus (plugin->overlay);
      refresh_status (plugin);
      invalidate_all (plugin);
      return TRUE;
    } else if (items[index].kind == EOG_EDITOR_ITEM_ELLIPSE &&
               pointer_hits_ellipse (plugin, &items[index].ellipse, event->x, event->y)) {
      begin_ellipse_edit (plugin, event, &items[index].ellipse, EOG_EDITOR_ELLIPSE_MOVE, x, y);
      apply_cursor (plugin, EOG_CROP_CURSOR_MOVE);
      gtk_widget_grab_focus (plugin->overlay);
      refresh_status (plugin);
      invalidate_all (plugin);
      return TRUE;
    } else if (items[index].kind == EOG_EDITOR_ITEM_PENCIL &&
               pointer_hits_pencil (plugin, &items[index].pencil, event->x, event->y)) {
      begin_pencil_edit (plugin, event, &items[index].pencil, EOG_EDITOR_PENCIL_MOVE, x, y);
      apply_cursor (plugin, EOG_CROP_CURSOR_MOVE);
      gtk_widget_grab_focus (plugin->overlay);
      refresh_status (plugin);
      invalidate_all (plugin);
      return TRUE;
    } else if (items[index].kind == EOG_EDITOR_ITEM_TEXT &&
               pointer_hits_text (plugin, &items[index].text, event->x, event->y)) {
      if (event->type == GDK_2BUTTON_PRESS) {
        begin_text_inline_edit (plugin, &items[index].text, FALSE);
        return TRUE;
      }
      begin_text_edit (plugin, event, &items[index].text, EOG_EDITOR_TEXT_MOVE, x, y);
      apply_cursor (plugin, EOG_CROP_CURSOR_MOVE);
      gtk_widget_grab_focus (plugin->overlay);
      refresh_status (plugin);
      invalidate_all (plugin);
      return TRUE;
    }
  }

  if (index >= 0)
    return line_press (plugin, event, tool_is_line (plugin));

  if (tool_is_rectangle (plugin)) {
    begin_rect_draw (plugin, event, x, y);
    apply_cursor (plugin, EOG_CROP_CURSOR_CROSSHAIR);
    gtk_widget_grab_focus (plugin->overlay);
    refresh_status (plugin);
    invalidate_all (plugin);
    return TRUE;
  }
  if (tool_is_ellipse (plugin)) {
    begin_ellipse_draw (plugin, event, x, y);
    apply_cursor (plugin, EOG_CROP_CURSOR_CROSSHAIR);
    gtk_widget_grab_focus (plugin->overlay);
    refresh_status (plugin);
    invalidate_all (plugin);
    return TRUE;
  }

  clear_rect_selection (plugin);
  clear_ellipse_selection (plugin);
  clear_pencil_selection (plugin);
  clear_text_selection (plugin);
  return line_press (plugin, event, tool_is_line (plugin));
}

static gboolean
on_rect_icon_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  EogEditorIconColor ink;

  gtk_widget_get_allocation (widget, &allocation);
  resolve_icon_ink (widget, &ink);
  eog_editor_rect_icon_paint (cr, allocation.width, allocation.height, &ink, rect_icon_color (plugin));
  return TRUE;
}

static gboolean
G_GNUC_UNUSED
on_rect_swatch_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  guint32 color = (guint32) GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (widget), "editor-color"));
  gboolean selected = color == rect_target_color (plugin);
  double luminance;

  gtk_widget_get_allocation (widget, &allocation);
  cairo_set_source_rgba (cr,
                         ((color >> 16) & 255) / 255.0,
                         ((color >> 8) & 255) / 255.0,
                         (color & 255) / 255.0,
                         1);
  cairo_arc (cr, allocation.width / 2.0, allocation.height / 2.0, 8.0, 0, G_PI * 2);
  cairo_fill (cr);
  luminance = (0.2126 * ((color >> 16) & 255) +
               0.7152 * ((color >> 8) & 255) +
               0.0722 * (color & 255)) / 255.0;
  cairo_set_source_rgba (cr, luminance > 0.65 ? 0 : 1, luminance > 0.65 ? 0 : 1, luminance > 0.65 ? 0 : 1, selected ? 1 : 0.55);
  cairo_set_line_width (cr, selected ? 2.0 : 1.0);
  cairo_arc (cr, allocation.width / 2.0, allocation.height / 2.0, selected ? 9.0 : 8.5, 0, G_PI * 2);
  cairo_stroke (cr);
  return TRUE;
}

static gboolean
G_GNUC_UNUSED
on_rect_mode_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  int mode = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-mode"));
  unsigned fill = plugin->rect_fill;
  unsigned border = plugin->rect_border;

  gtk_widget_get_allocation (widget, &allocation);
  if (mode != EOG_EDITOR_RECT_OUTLINE) {
    cairo_set_source_rgba (cr,
                           ((fill >> 16) & 255) / 255.0,
                           ((fill >> 8) & 255) / 255.0,
                           (fill & 255) / 255.0,
                           1);
    cairo_rectangle (cr, 5, 4, allocation.width - 10, allocation.height - 8);
    cairo_fill (cr);
  }
  if (mode != EOG_EDITOR_RECT_FILL) {
    cairo_set_source_rgba (cr,
                           ((border >> 16) & 255) / 255.0,
                           ((border >> 8) & 255) / 255.0,
                           (border & 255) / 255.0,
                           1);
    cairo_set_line_width (cr, 2);
    cairo_rectangle (cr, 5, 4, allocation.width - 10, allocation.height - 8);
    cairo_stroke (cr);
  }
  return TRUE;
}

static gboolean
G_GNUC_UNUSED
on_rect_target_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  int target = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-target"));
  unsigned color = target == 1 ? plugin->rect_fill : plugin->rect_border;

  gtk_widget_get_allocation (widget, &allocation);
  cairo_set_source_rgba (cr,
                         ((color >> 16) & 255) / 255.0,
                         ((color >> 8) & 255) / 255.0,
                         (color & 255) / 255.0,
                         1);
  cairo_rectangle (cr, 1, 1, allocation.width - 2, allocation.height - 2);
  cairo_fill (cr);
  return TRUE;
}

static gboolean
on_rect_width_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  int width = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-width"));
  gboolean selected = width == plugin->rect_stroke;

  gtk_widget_get_allocation (widget, &allocation);
  if (selected) {
    cairo_set_source_rgba (cr, 0.2, 0.45, 0.85, 0.35);
    cairo_rectangle (cr, 1, 1, allocation.width - 2, allocation.height - 2);
    cairo_fill (cr);
  }
  eog_editor_compose_stroke (cr, 4, allocation.height / 2.0, allocation.width - 4, allocation.height / 2.0,
                             width, plugin->rect_border);
  return TRUE;
}

static void
G_GNUC_UNUSED
refresh_rect_recents (EogCropPlugin *plugin)
{
  guint32 stored[EOG_EDITOR_RECENT_LIMIT];
  int count = eog_editor_prefs_recent (stored, EOG_EDITOR_RECENT_LIMIT);
  int index;

  for (index = 0; index < EOG_EDITOR_RECENT_LIMIT; index++) {
    GtkWidget *button = plugin->rect_recent_buttons[index];
    GtkWidget *area;

    if (button == NULL)
      continue;
    if (index >= count) {
      gtk_widget_hide (button);
      continue;
    }
    area = gtk_bin_get_child (GTK_BIN (button));
    g_object_set_data (G_OBJECT (button), "editor-color", GUINT_TO_POINTER (stored[index]));
    if (area != NULL)
      g_object_set_data (G_OBJECT (area), "editor-color", GUINT_TO_POINTER (stored[index]));
    gtk_widget_show (button);
    gtk_widget_queue_draw (button);
  }
}

static void
refresh_rect_controls (EogCropPlugin *plugin)
{
  gboolean border_on = plugin->rect_mode != EOG_EDITOR_RECT_FILL;
  gboolean fill_on = plugin->rect_mode != EOG_EDITOR_RECT_OUTLINE;

  if (plugin->rect_popover == NULL)
    return;
  plugin->updating_rect = TRUE;
  if (plugin->rect_width_spin != NULL)
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->rect_width_spin), plugin->rect_stroke);
  if (plugin->rect_radius_spin != NULL)
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->rect_radius_spin), plugin->rect_radius);
  if (plugin->rect_width_box != NULL)
    gtk_widget_set_sensitive (plugin->rect_width_box, border_on);
  if (plugin->rect_border_palette.box != NULL)
    eog_editor_color_palette_refresh (&plugin->rect_border_palette, plugin->rect_border,
                                      border_on, fill_on);
  if (plugin->rect_fill_palette.box != NULL)
    eog_editor_color_palette_refresh (&plugin->rect_fill_palette, plugin->rect_fill,
                                      fill_on, border_on);
  plugin->updating_rect = FALSE;
  if (plugin->rect_icon != NULL)
    gtk_widget_queue_draw (plugin->rect_icon);
}

static void
G_GNUC_UNUSED
choose_rect_color (EogCropPlugin *plugin, guint32 color, gboolean recent)
{
  color &= 0xFFFFFFu;
  if (plugin->rect_color_target == 1)
    plugin->rect_fill = color;
  else
    plugin->rect_border = color;
  apply_rectangle_style (plugin);
  if (recent)
    eog_editor_prefs_push_recent (color);
  refresh_property_swatches (plugin);
  refresh_status (plugin);
}

static void
G_GNUC_UNUSED
on_rect_swatch_clicked (GtkButton *button, EogCropPlugin *plugin)
{
  guint32 color = (guint32) GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (button), "editor-color"));
  choose_rect_color (plugin, color, TRUE);
}

static void
G_GNUC_UNUSED
on_rect_mode_toggled (GtkToggleButton *button, EogCropPlugin *plugin)
{
  int mode;

  if (plugin->updating_rect)
    return;
  mode = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-mode"));
  if (!gtk_toggle_button_get_active (button)) {
    plugin->updating_rect = TRUE;
    gtk_toggle_button_set_active (button, TRUE);
    plugin->updating_rect = FALSE;
    return;
  }
  plugin->rect_mode = mode;
  if (mode == EOG_EDITOR_RECT_FILL)
    plugin->rect_color_target = 1;
  else if (mode == EOG_EDITOR_RECT_OUTLINE)
    plugin->rect_color_target = 0;
  apply_rectangle_style (plugin);
  refresh_rect_controls (plugin);
}

static void
on_rect_width_preset (GtkButton *button, EogCropPlugin *plugin)
{
  plugin->rect_stroke = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-width"));
  apply_rectangle_style (plugin);
  refresh_rect_controls (plugin);
}

static void
on_rect_width_spin (GtkSpinButton *spin, EogCropPlugin *plugin)
{
  int value;

  if (plugin->updating_rect)
    return;
  value = gtk_spin_button_get_value_as_int (spin);
  if (value < 1)
    value = 1;
  if (value > 100)
    value = 100;
  plugin->rect_stroke = value;
  apply_rectangle_style (plugin);
  refresh_rect_controls (plugin);
}

static void
on_rect_radius_spin (GtkSpinButton *spin, EogCropPlugin *plugin)
{
  int value;

  if (plugin->updating_rect)
    return;
  value = gtk_spin_button_get_value_as_int (spin);
  if (value < 0)
    value = 0;
  if (value > EOG_EDITOR_RECT_RADIUS_MAX)
    value = EOG_EDITOR_RECT_RADIUS_MAX;
  plugin->rect_radius = value;
  apply_rectangle_style (plugin);
  refresh_status (plugin);
}

static void
G_GNUC_UNUSED
on_rect_target_toggled (GtkToggleButton *button, EogCropPlugin *plugin)
{
  int target;

  if (plugin->updating_rect)
    return;
  target = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-target"));
  if (!gtk_toggle_button_get_active (button)) {
    plugin->updating_rect = TRUE;
    gtk_toggle_button_set_active (button, TRUE);
    plugin->updating_rect = FALSE;
    return;
  }
  plugin->rect_color_target = target;
  refresh_rect_controls (plugin);
}

static void
G_GNUC_UNUSED
on_rect_custom_color (GtkButton *button G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  GtkWidget *dialog;
  GdkRGBA rgba;
  guint32 current = rect_target_color (plugin);
  gint response;

  dialog = gtk_color_chooser_dialog_new (_("Choose a Color"), GTK_WINDOW (plugin->window));
  gtk_color_chooser_set_use_alpha (GTK_COLOR_CHOOSER (dialog), FALSE);
  rgba.red = ((current >> 16) & 255) / 255.0;
  rgba.green = ((current >> 8) & 255) / 255.0;
  rgba.blue = (current & 255) / 255.0;
  rgba.alpha = 1;
  gtk_color_chooser_set_rgba (GTK_COLOR_CHOOSER (dialog), &rgba);
  response = gtk_dialog_run (GTK_DIALOG (dialog));
  if (response == GTK_RESPONSE_OK) {
    guint32 color;
    gtk_color_chooser_get_rgba (GTK_COLOR_CHOOSER (dialog), &rgba);
    color = ((guint32) (rgba.red * 255.0 + 0.5) << 16) |
            ((guint32) (rgba.green * 255.0 + 0.5) << 8) |
            (guint32) (rgba.blue * 255.0 + 0.5);
    choose_rect_color (plugin, color, TRUE);
  }
  gtk_widget_destroy (dialog);
  if (plugin->overlay != NULL)
    gtk_widget_grab_focus (plugin->overlay);
}

typedef struct {
  EogCropPlugin *plugin;
  EogEditorColorTarget target;
} RectPaletteCtx;

static void
on_rect_palette_color (gpointer user_data, guint32 color, gboolean enable)
{
  RectPaletteCtx *ctx = user_data;
  gboolean border_on = ctx->plugin->rect_mode != EOG_EDITOR_RECT_FILL;
  gboolean fill_on = ctx->plugin->rect_mode != EOG_EDITOR_RECT_OUTLINE;

  if (!enable) {
    if (ctx->target == EOG_EDITOR_COLOR_TARGET_RECT_BORDER && !fill_on)
      return;
    if (ctx->target == EOG_EDITOR_COLOR_TARGET_RECT_FILL && !border_on)
      return;
  }
  apply_color_target (ctx->plugin, ctx->target, color, enable, enable);
  refresh_rect_controls (ctx->plugin);
}

static void
on_rect_palette_eyedropper (gpointer user_data)
{
  RectPaletteCtx *ctx = user_data;
  request_eyedropper (ctx->plugin, ctx->target);
}

static void
build_rect_popover (EogCropPlugin *plugin)
{
  GtkWidget *box;
  GtkWidget *border_exp;
  GtkWidget *fill_exp;
  GtkWidget *border_inner;
  GtkWidget *fill_inner;
  GtkWidget *widths;
  GtkWidget *radius_row;
  RectPaletteCtx *border_ctx;
  RectPaletteCtx *fill_ctx;
  int index;

  plugin->rect_popover = gtk_popover_new (plugin->rect_tool_button);
  gtk_popover_set_position (GTK_POPOVER (plugin->rect_popover), GTK_POS_RIGHT);
  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_widget_set_size_request (box, 440, -1);
  gtk_container_set_border_width (GTK_CONTAINER (box), 8);

  border_ctx = g_new0 (RectPaletteCtx, 1);
  border_ctx->plugin = plugin;
  border_ctx->target = EOG_EDITOR_COLOR_TARGET_RECT_BORDER;
  fill_ctx = g_new0 (RectPaletteCtx, 1);
  fill_ctx->plugin = plugin;
  fill_ctx->target = EOG_EDITOR_COLOR_TARGET_RECT_FILL;

  border_exp = gtk_expander_new (_("Border"));
  gtk_expander_set_expanded (GTK_EXPANDER (border_exp), TRUE);
  border_inner = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  eog_editor_color_palette_init (&plugin->rect_border_palette, TRUE,
                                 on_rect_palette_color, on_rect_palette_eyedropper, border_ctx);
  g_object_set_data_full (G_OBJECT (plugin->rect_border_palette.box), "editor-rect-ctx",
                          border_ctx, g_free);
  gtk_box_pack_start (GTK_BOX (border_inner), plugin->rect_border_palette.box, FALSE, FALSE, 0);
  widths = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  plugin->rect_width_box = widths;
  for (index = 0; index < 4; index++) {
    GtkWidget *button = gtk_button_new ();
    GtkWidget *area = gtk_drawing_area_new ();
    char *tip = g_strdup_printf (_("%d px"), editor_widths[index]);
    gtk_widget_set_size_request (area, 36, 22);
    g_object_set_data (G_OBJECT (area), "editor-width", GINT_TO_POINTER (editor_widths[index]));
    g_object_set_data (G_OBJECT (button), "editor-width", GINT_TO_POINTER (editor_widths[index]));
    g_signal_connect (area, "draw", G_CALLBACK (on_rect_width_draw), plugin);
    gtk_container_add (GTK_CONTAINER (button), area);
    gtk_widget_set_tooltip_text (button, tip);
    g_free (tip);
    g_signal_connect (button, "clicked", G_CALLBACK (on_rect_width_preset), plugin);
    plugin->rect_width_presets[index] = button;
    gtk_box_pack_start (GTK_BOX (widths), button, FALSE, FALSE, 0);
  }
  plugin->rect_width_spin = gtk_spin_button_new_with_range (1, 100, 1);
  gtk_entry_set_width_chars (GTK_ENTRY (plugin->rect_width_spin), 3);
  g_signal_connect (plugin->rect_width_spin, "value-changed", G_CALLBACK (on_rect_width_spin), plugin);
  gtk_box_pack_start (GTK_BOX (widths), plugin->rect_width_spin, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (border_inner), widths, FALSE, FALSE, 0);
  gtk_container_add (GTK_CONTAINER (border_exp), border_inner);
  gtk_box_pack_start (GTK_BOX (box), border_exp, FALSE, FALSE, 0);

  fill_exp = gtk_expander_new (_("Fill"));
  gtk_expander_set_expanded (GTK_EXPANDER (fill_exp), TRUE);
  fill_inner = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  eog_editor_color_palette_init (&plugin->rect_fill_palette, TRUE,
                                 on_rect_palette_color, on_rect_palette_eyedropper, fill_ctx);
  g_object_set_data_full (G_OBJECT (plugin->rect_fill_palette.box), "editor-rect-fill-ctx",
                          fill_ctx, g_free);
  gtk_box_pack_start (GTK_BOX (fill_inner), plugin->rect_fill_palette.box, FALSE, FALSE, 0);
  gtk_container_add (GTK_CONTAINER (fill_exp), fill_inner);
  gtk_box_pack_start (GTK_BOX (box), fill_exp, FALSE, FALSE, 0);

  radius_row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  gtk_box_pack_start (GTK_BOX (radius_row), gtk_label_new (_("Corner radius")), FALSE, FALSE, 0);
  plugin->rect_radius_spin = gtk_spin_button_new_with_range (0, EOG_EDITOR_RECT_RADIUS_MAX, 1);
  gtk_entry_set_width_chars (GTK_ENTRY (plugin->rect_radius_spin), 4);
  g_signal_connect (plugin->rect_radius_spin, "value-changed", G_CALLBACK (on_rect_radius_spin), plugin);
  gtk_box_pack_end (GTK_BOX (radius_row), plugin->rect_radius_spin, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), radius_row, FALSE, FALSE, 0);

  plugin->rect_mode_buttons[0] = plugin->rect_mode_buttons[1] = plugin->rect_mode_buttons[2] = NULL;
  plugin->rect_border_target = NULL;
  plugin->rect_fill_target = NULL;
  for (index = 0; index < 5; index++)
    plugin->rect_recent_buttons[index] = NULL;

  gtk_container_add (GTK_CONTAINER (plugin->rect_popover), box);
  gtk_widget_show_all (box);
  refresh_rect_controls (plugin);
  g_signal_connect (plugin->rect_popover, "closed", G_CALLBACK (on_popover_closed), plugin);
}
