/*
 * Ellipse tool. Bounding geometry reuses the rectangle helpers. The popover
 * mirrors Rectangle Border/Fill sections without a corner radius.
 */

static void refresh_ellipse_controls (EogCropPlugin *plugin);
static void request_eyedropper (EogCropPlugin *plugin, EogEditorColorTarget target);
static void apply_color_target (EogCropPlugin *plugin,
                               EogEditorColorTarget target,
                               guint32 color,
                               gboolean enable,
                               gboolean push_recent);

static guint32
ellipse_target_color (const EogCropPlugin *plugin)
{
  if (plugin->ellipse_color_target == 1)
    return plugin->ellipse_fill;
  return plugin->ellipse_border;
}

static guint32
ellipse_icon_color (const EogCropPlugin *plugin)
{
  if (plugin->ellipse_mode == EOG_EDITOR_RECT_FILL)
    return plugin->ellipse_fill;
  return plugin->ellipse_border;
}

static void
load_ellipse_prefs (EogCropPlugin *plugin)
{
  eog_editor_prefs_get_ellipse (&plugin->ellipse_border,
                                &plugin->ellipse_fill,
                                &plugin->ellipse_stroke,
                                &plugin->ellipse_mode);
  if (plugin->ellipse_mode == EOG_EDITOR_RECT_FILL)
    plugin->ellipse_color_target = 1;
  else if (plugin->ellipse_mode == EOG_EDITOR_RECT_OUTLINE)
    plugin->ellipse_color_target = 0;
}

static void
remember_ellipse_style (EogCropPlugin *plugin)
{
  eog_editor_prefs_set_ellipse (plugin->ellipse_border,
                                plugin->ellipse_fill,
                                plugin->ellipse_stroke,
                                plugin->ellipse_mode);
}

static void
apply_ellipse_style (EogCropPlugin *plugin)
{
  EogEditorEllipse ellipse;

  remember_ellipse_style (plugin);
  if (!plugin->have_ellipse_selected || plugin->sheet == NULL)
    return;
  if (!plugin->ellipse_style_pending) {
    if (!eog_editor_sheet_find_ellipse (plugin->sheet, plugin->selected_ellipse, &plugin->ellipse_style_before))
      return;
    plugin->ellipse_style_pending = TRUE;
  }
  ellipse = plugin->ellipse_style_before;
  ellipse.border_rgb = plugin->ellipse_border;
  ellipse.fill_rgb = plugin->ellipse_fill;
  ellipse.stroke = plugin->ellipse_stroke;
  ellipse.mode = plugin->ellipse_mode;
  eog_editor_sheet_set_ellipse (plugin->sheet, NULL, &ellipse, FALSE);
  if (plugin->ellipse_icon != NULL)
    gtk_widget_queue_draw (plugin->ellipse_icon);
  invalidate_all (plugin);
}

static void
commit_ellipse_style (EogCropPlugin *plugin)
{
  if (!plugin->ellipse_style_pending || plugin->sheet == NULL)
    return;
  eog_editor_sheet_record_ellipse (plugin->sheet, &plugin->edit, &plugin->ellipse_style_before);
  plugin->ellipse_style_pending = FALSE;
}

static void
cancel_ellipse_gesture (EogCropPlugin *plugin)
{
  if (!plugin->ellipse_gesture)
    return;
  if (plugin->ellipse_gesture_kind != EOG_EDITOR_ELLIPSE_DRAW && plugin->sheet != NULL)
    eog_editor_sheet_set_ellipse (plugin->sheet, NULL, &plugin->ellipse_gesture_before, FALSE);
  plugin->ellipse_gesture = FALSE;
  plugin->ellipse_preview_active = FALSE;
  release_pointer (plugin);
  invalidate_all (plugin);
}

static void
clear_ellipse_selection (EogCropPlugin *plugin)
{
  cancel_ellipse_gesture (plugin);
  commit_ellipse_style (plugin);
  plugin->have_ellipse_selected = FALSE;
}

static void
adopt_ellipse_style (EogCropPlugin *plugin, const EogEditorEllipse *ellipse)
{
  plugin->ellipse_border = ellipse->border_rgb;
  plugin->ellipse_fill = ellipse->fill_rgb;
  plugin->ellipse_stroke = ellipse->stroke;
  plugin->ellipse_mode = ellipse->mode;
  if (plugin->ellipse_mode == EOG_EDITOR_RECT_FILL)
    plugin->ellipse_color_target = 1;
  else if (plugin->ellipse_mode == EOG_EDITOR_RECT_OUTLINE)
    plugin->ellipse_color_target = 0;
}

static gboolean
ellipse_widget_box (EogCropPlugin *plugin,
                    const EogEditorEllipse *ellipse,
                    double *x,
                    double *y,
                    double *width,
                    double *height)
{
  EogCropRect working = eog_crop_edit_working (&plugin->edit);
  double lx, ly, lx2, ly2, wx, wy, wx2, wy2;

  eog_editor_line_to_local (&working, ellipse->x, ellipse->y, &lx, &ly);
  eog_editor_line_to_local (&working, ellipse->x + ellipse->width, ellipse->y + ellipse->height, &lx2, &ly2);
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

static gboolean
pointer_hits_ellipse (EogCropPlugin *plugin, const EogEditorEllipse *ellipse, double widget_x, double widget_y)
{
  double image_x = 0.0;
  double image_y = 0.0;
  double original_x;
  double original_y;

  if (!pointer_to_image (plugin, widget_x, widget_y, &image_x, &image_y))
    return FALSE;
  local_to_original (plugin, image_x, image_y, &original_x, &original_y);
  return eog_editor_ellipse_contains (ellipse, original_x, original_y, rect_hit_tolerance (plugin));
}

static gboolean
selected_ellipse_handle (EogCropPlugin *plugin, double widget_x, double widget_y, EogEditorRectHit *hit)
{
  EogEditorEllipse ellipse;
  double x, y, width, height;

  if (!plugin->have_ellipse_selected || plugin->sheet == NULL)
    return FALSE;
  if (!eog_editor_sheet_find_ellipse (plugin->sheet, plugin->selected_ellipse, &ellipse))
    return FALSE;
  if (!ellipse_widget_box (plugin, &ellipse, &x, &y, &width, &height))
    return FALSE;
  *hit = eog_editor_rect_hit_handle (widget_x, widget_y, x, y, width, height,
                                     plugin->geom.viewport_width, plugin->geom.viewport_height);
  return *hit != EOG_EDITOR_RECT_HIT_NONE;
}

static EogEditorEllipse
ellipse_from_tool (const EogCropPlugin *plugin)
{
  EogEditorEllipse ellipse;

  memset (&ellipse, 0, sizeof ellipse);
  ellipse.border_rgb = plugin->ellipse_border;
  ellipse.fill_rgb = plugin->ellipse_fill;
  ellipse.stroke = plugin->ellipse_stroke;
  ellipse.mode = plugin->ellipse_mode;
  return ellipse;
}

static void
ellipse_preview_from_pointer (EogCropPlugin *plugin, double x, double y, gboolean shift)
{
  double x2 = x;
  double y2 = y;
  EogEditorEllipse preview = ellipse_from_tool (plugin);

  clamp_local (plugin, &x2, &y2);
  if (shift)
    eog_editor_ellipse_square (plugin->ellipse_press_x, plugin->ellipse_press_y, x2, y2,
                               plugin->geom.image_width, plugin->geom.image_height, &x2, &y2);
  eog_editor_ellipse_from_corners (plugin->ellipse_press_x, plugin->ellipse_press_y, x2, y2,
                                   &preview.x, &preview.y, &preview.width, &preview.height);
  local_to_original (plugin, preview.x, preview.y, &preview.x, &preview.y);
  plugin->ellipse_preview = preview;
  plugin->ellipse_preview_active = TRUE;
}

static void
update_ellipse_drag (EogCropPlugin *plugin, double widget_x, double widget_y, gboolean shift)
{
  double x = 0.0;
  double y = 0.0;
  EogEditorEllipse ellipse;

  if (!plugin->ellipse_gesture || !pointer_to_image (plugin, widget_x, widget_y, &x, &y))
    return;
  clamp_local (plugin, &x, &y);
  if (plugin->ellipse_gesture_kind == EOG_EDITOR_ELLIPSE_DRAW) {
    ellipse_preview_from_pointer (plugin, x, y, shift);
    refresh_status (plugin);
    invalidate_overlay (plugin);
    return;
  }
  if (plugin->sheet == NULL ||
      !eog_editor_sheet_find_ellipse (plugin->sheet, plugin->selected_ellipse, &ellipse))
    return;
  ellipse = plugin->ellipse_gesture_before;
  if (plugin->ellipse_gesture_kind == EOG_EDITOR_ELLIPSE_MOVE) {
    eog_editor_ellipse_translate (&ellipse,
                                  x - plugin->ellipse_press_x,
                                  y - plugin->ellipse_press_y,
                                  plugin->edit.original_width,
                                  plugin->edit.original_height);
  } else {
    eog_editor_ellipse_resize (&plugin->ellipse_gesture_before,
                               (EogEditorRectHit) plugin->ellipse_gesture_kind,
                               x - plugin->ellipse_press_x,
                               y - plugin->ellipse_press_y,
                               shift,
                               plugin->edit.original_width,
                               plugin->edit.original_height,
                               &ellipse);
  }
  eog_editor_sheet_set_ellipse (plugin->sheet, NULL, &ellipse, FALSE);
  refresh_status (plugin);
  invalidate_overlay (plugin);
}

static void
finish_ellipse_gesture (EogCropPlugin *plugin, GdkEvent *event)
{
  gboolean shift;

  if (!plugin->ellipse_gesture)
    return;
  shift = event != NULL && (((GdkEventButton *) event)->state & GDK_SHIFT_MASK) != 0;
  if (plugin->ellipse_gesture_kind == EOG_EDITOR_ELLIPSE_DRAW) {
    double x = 0.0;
    double y = 0.0;
    unsigned id = 0;

    if (pointer_to_image (plugin, plugin->last_x, plugin->last_y, &x, &y))
      ellipse_preview_from_pointer (plugin, x, y, shift);
    if (eog_editor_ellipse_is_drawable (plugin->ellipse_preview.width, plugin->ellipse_preview.height) &&
        eog_editor_sheet_add_ellipse (plugin->sheet, &plugin->edit, &plugin->ellipse_preview, &id)) {
      plugin->have_ellipse_selected = TRUE;
      plugin->selected_ellipse = id;
      plugin->have_line_selected = FALSE;
      plugin->have_rect_selected = FALSE;
      remember_ellipse_style (plugin);
    }
  } else if (plugin->sheet != NULL) {
    eog_editor_sheet_record_ellipse (plugin->sheet, &plugin->edit, &plugin->ellipse_gesture_before);
  }
  plugin->ellipse_gesture = FALSE;
  plugin->ellipse_preview_active = FALSE;
  release_pointer (plugin);
  refresh_ellipse_controls (plugin);
  refresh_status (plugin);
  invalidate_all (plugin);
}

static gboolean
nudge_selected_ellipse (EogCropPlugin *plugin, double dx, double dy)
{
  EogEditorEllipse ellipse;

  if (!plugin->have_ellipse_selected || plugin->sheet == NULL)
    return FALSE;
  if (!eog_editor_sheet_find_ellipse (plugin->sheet, plugin->selected_ellipse, &ellipse))
    return FALSE;
  eog_editor_ellipse_translate (&ellipse, dx, dy, plugin->edit.original_width, plugin->edit.original_height);
  eog_editor_sheet_set_ellipse (plugin->sheet, &plugin->edit, &ellipse, TRUE);
  refresh_status (plugin);
  invalidate_all (plugin);
  return TRUE;
}

static void
begin_ellipse_draw (EogCropPlugin *plugin, GdkEventButton *event, double x, double y)
{
  clear_line_selection (plugin);
  cancel_rect_gesture (plugin);
  commit_rect_style (plugin);
  plugin->have_rect_selected = FALSE;
  clear_pencil_selection (plugin);
  commit_ellipse_style (plugin);
  plugin->have_ellipse_selected = FALSE;
  plugin->ellipse_gesture = TRUE;
  plugin->ellipse_gesture_kind = EOG_EDITOR_ELLIPSE_DRAW;
  plugin->ellipse_press_x = x;
  plugin->ellipse_press_y = y;
  plugin->ellipse_preview_active = FALSE;
  grab_pointer (plugin, (GdkEvent *) event);
}

static void
begin_ellipse_edit (EogCropPlugin *plugin, GdkEventButton *event, const EogEditorEllipse *ellipse, int kind, double x, double y)
{
  commit_ellipse_style (plugin);
  cancel_rect_gesture (plugin);
  commit_rect_style (plugin);
  clear_line_selection (plugin);
  clear_pencil_selection (plugin);
  plugin->have_rect_selected = FALSE;
  plugin->have_ellipse_selected = TRUE;
  plugin->selected_ellipse = ellipse->id;
  plugin->ellipse_gesture_before = *ellipse;
  adopt_ellipse_style (plugin, ellipse);
  plugin->ellipse_gesture = TRUE;
  plugin->ellipse_gesture_kind = kind;
  plugin->ellipse_press_x = x;
  plugin->ellipse_press_y = y;
  grab_pointer (plugin, (GdkEvent *) event);
  refresh_ellipse_controls (plugin);
}

static void
paint_ellipse_widget (EogCropPlugin *plugin, cairo_t *cr, const EogCropRect *working, const EogEditorEllipse *ellipse, gboolean handles)
{
  double lx, ly, lx2, ly2, wx, wy, wx2, wy2;
  double zoom = plugin->geom.zoom > 0.0 ? plugin->geom.zoom : 1.0;
  EogCropHandles marks;
  EogCropHandleMark *points[8];
  int index;

  eog_editor_line_to_local (working, ellipse->x, ellipse->y, &lx, &ly);
  eog_editor_line_to_local (working, ellipse->x + ellipse->width, ellipse->y + ellipse->height, &lx2, &ly2);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx, ly, &wx, &wy);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx2, ly2, &wx2, &wy2);
  eog_editor_ellipse_paint (cr, wx, wy, wx2 - wx, wy2 - wy,
                            eog_editor_line_display_width (ellipse->stroke, zoom),
                            ellipse->mode, ellipse->border_rgb, ellipse->fill_rgb);
  if (!handles || !eog_editor_tool_manipulates (plugin->tools.active))
    return;
  cairo_save (cr);
  cairo_set_source_rgba (cr, 0.2, 0.45, 0.85, 0.55);
  cairo_set_line_width (cr, 1.0);
  cairo_rectangle (cr, wx + 0.5, wy + 0.5, (wx2 - wx) - 1.0, (wy2 - wy) - 1.0);
  cairo_stroke (cr);
  cairo_restore (cr);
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

static gboolean
on_ellipse_icon_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  EogEditorIconColor ink;

  gtk_widget_get_allocation (widget, &allocation);
  resolve_icon_ink (widget, &ink);
  eog_editor_ellipse_icon_paint (cr, allocation.width, allocation.height, &ink, ellipse_icon_color (plugin));
  return TRUE;
}

static gboolean
G_GNUC_UNUSED
on_ellipse_swatch_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  guint32 color = (guint32) GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (widget), "editor-color"));
  gboolean selected = color == ellipse_target_color (plugin);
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
on_ellipse_mode_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  int mode = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-mode"));
  double width;
  double height;

  gtk_widget_get_allocation (widget, &allocation);
  width = allocation.width - 10.0;
  height = allocation.height - 8.0;
  if (width < 4.0)
    width = 4.0;
  if (height < 4.0)
    height = 4.0;
  eog_editor_ellipse_paint (cr,
                            (allocation.width - width) / 2.0,
                            (allocation.height - height) / 2.0,
                            width,
                            height,
                            2.0,
                            mode,
                            plugin->ellipse_border,
                            plugin->ellipse_fill);
  return TRUE;
}

static gboolean
G_GNUC_UNUSED
on_ellipse_target_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  int target = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-target"));
  unsigned color = target == 1 ? plugin->ellipse_fill : plugin->ellipse_border;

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
on_ellipse_width_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  int width = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-width"));
  gboolean selected = width == plugin->ellipse_stroke;

  gtk_widget_get_allocation (widget, &allocation);
  if (selected) {
    cairo_set_source_rgba (cr, 0.2, 0.45, 0.85, 0.35);
    cairo_rectangle (cr, 1, 1, allocation.width - 2, allocation.height - 2);
    cairo_fill (cr);
  }
  eog_editor_compose_stroke (cr, 4, allocation.height / 2.0, allocation.width - 4, allocation.height / 2.0,
                             width, plugin->ellipse_border);
  return TRUE;
}

static void
G_GNUC_UNUSED
refresh_ellipse_recents (EogCropPlugin *plugin)
{
  guint32 stored[EOG_EDITOR_RECENT_LIMIT];
  int count = eog_editor_prefs_recent (stored, EOG_EDITOR_RECENT_LIMIT);
  int index;

  for (index = 0; index < EOG_EDITOR_RECENT_LIMIT; index++) {
    GtkWidget *button = plugin->ellipse_recent_buttons[index];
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
refresh_ellipse_controls (EogCropPlugin *plugin)
{
  gboolean border_on = plugin->ellipse_mode != EOG_EDITOR_RECT_FILL;
  gboolean fill_on = plugin->ellipse_mode != EOG_EDITOR_RECT_OUTLINE;

  if (plugin->ellipse_popover == NULL)
    return;
  plugin->updating_ellipse = TRUE;
  if (plugin->ellipse_width_spin != NULL)
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->ellipse_width_spin), plugin->ellipse_stroke);
  if (plugin->ellipse_width_box != NULL)
    gtk_widget_set_sensitive (plugin->ellipse_width_box, border_on);
  if (plugin->ellipse_border_palette.box != NULL)
    eog_editor_color_palette_refresh (&plugin->ellipse_border_palette, plugin->ellipse_border,
                                      border_on, fill_on);
  if (plugin->ellipse_fill_palette.box != NULL)
    eog_editor_color_palette_refresh (&plugin->ellipse_fill_palette, plugin->ellipse_fill,
                                      fill_on, border_on);
  plugin->updating_ellipse = FALSE;
  if (plugin->ellipse_icon != NULL)
    gtk_widget_queue_draw (plugin->ellipse_icon);
}

static void
G_GNUC_UNUSED
choose_ellipse_color (EogCropPlugin *plugin, guint32 color, gboolean recent)
{
  color &= 0xFFFFFFu;
  if (plugin->ellipse_color_target == 1)
    plugin->ellipse_fill = color;
  else
    plugin->ellipse_border = color;
  apply_ellipse_style (plugin);
  if (recent)
    eog_editor_prefs_push_recent (color);
  refresh_property_swatches (plugin);
  refresh_status (plugin);
}

static void
G_GNUC_UNUSED
on_ellipse_swatch_clicked (GtkButton *button, EogCropPlugin *plugin)
{
  guint32 color = (guint32) GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (button), "editor-color"));
  choose_ellipse_color (plugin, color, TRUE);
}

static void
G_GNUC_UNUSED
on_ellipse_mode_toggled (GtkToggleButton *button, EogCropPlugin *plugin)
{
  int mode;

  if (plugin->updating_ellipse)
    return;
  mode = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-mode"));
  if (!gtk_toggle_button_get_active (button)) {
    plugin->updating_ellipse = TRUE;
    gtk_toggle_button_set_active (button, TRUE);
    plugin->updating_ellipse = FALSE;
    return;
  }
  plugin->ellipse_mode = mode;
  if (mode == EOG_EDITOR_RECT_FILL)
    plugin->ellipse_color_target = 1;
  else if (mode == EOG_EDITOR_RECT_OUTLINE)
    plugin->ellipse_color_target = 0;
  apply_ellipse_style (plugin);
  refresh_ellipse_controls (plugin);
}

static void
on_ellipse_width_preset (GtkButton *button, EogCropPlugin *plugin)
{
  plugin->ellipse_stroke = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-width"));
  apply_ellipse_style (plugin);
  refresh_ellipse_controls (plugin);
}

static void
on_ellipse_width_spin (GtkSpinButton *spin, EogCropPlugin *plugin)
{
  int value;

  if (plugin->updating_ellipse)
    return;
  value = gtk_spin_button_get_value_as_int (spin);
  if (value < 1)
    value = 1;
  if (value > 100)
    value = 100;
  plugin->ellipse_stroke = value;
  apply_ellipse_style (plugin);
  refresh_ellipse_controls (plugin);
}

static void
G_GNUC_UNUSED
on_ellipse_target_toggled (GtkToggleButton *button, EogCropPlugin *plugin)
{
  int target;

  if (plugin->updating_ellipse)
    return;
  target = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-target"));
  if (!gtk_toggle_button_get_active (button)) {
    plugin->updating_ellipse = TRUE;
    gtk_toggle_button_set_active (button, TRUE);
    plugin->updating_ellipse = FALSE;
    return;
  }
  plugin->ellipse_color_target = target;
  refresh_ellipse_controls (plugin);
}

static void
G_GNUC_UNUSED
on_ellipse_custom_color (GtkButton *button G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  GtkWidget *dialog;
  GdkRGBA rgba;
  guint32 current = ellipse_target_color (plugin);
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
    choose_ellipse_color (plugin, color, TRUE);
  }
  gtk_widget_destroy (dialog);
  if (plugin->overlay != NULL)
    gtk_widget_grab_focus (plugin->overlay);
}

typedef struct {
  EogCropPlugin *plugin;
  EogEditorColorTarget target;
} EllipsePaletteCtx;

static void
on_ellipse_palette_color (gpointer user_data, guint32 color, gboolean enable)
{
  EllipsePaletteCtx *ctx = user_data;
  gboolean border_on = ctx->plugin->ellipse_mode != EOG_EDITOR_RECT_FILL;
  gboolean fill_on = ctx->plugin->ellipse_mode != EOG_EDITOR_RECT_OUTLINE;

  if (!enable) {
    if (ctx->target == EOG_EDITOR_COLOR_TARGET_ELLIPSE_BORDER && !fill_on)
      return;
    if (ctx->target == EOG_EDITOR_COLOR_TARGET_ELLIPSE_FILL && !border_on)
      return;
  }
  apply_color_target (ctx->plugin, ctx->target, color, enable, enable);
  refresh_ellipse_controls (ctx->plugin);
}

static void
on_ellipse_palette_eyedropper (gpointer user_data)
{
  EllipsePaletteCtx *ctx = user_data;
  request_eyedropper (ctx->plugin, ctx->target);
}

static void
build_ellipse_popover (EogCropPlugin *plugin)
{
  GtkWidget *box;
  GtkWidget *border_exp;
  GtkWidget *fill_exp;
  GtkWidget *border_inner;
  GtkWidget *fill_inner;
  GtkWidget *widths;
  EllipsePaletteCtx *border_ctx;
  EllipsePaletteCtx *fill_ctx;
  int index;

  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_widget_set_size_request (box, 440, -1);
  gtk_container_set_border_width (GTK_CONTAINER (box), 8);

  border_ctx = g_new0 (EllipsePaletteCtx, 1);
  border_ctx->plugin = plugin;
  border_ctx->target = EOG_EDITOR_COLOR_TARGET_ELLIPSE_BORDER;
  fill_ctx = g_new0 (EllipsePaletteCtx, 1);
  fill_ctx->plugin = plugin;
  fill_ctx->target = EOG_EDITOR_COLOR_TARGET_ELLIPSE_FILL;

  border_exp = gtk_expander_new (_("Border"));
  gtk_expander_set_expanded (GTK_EXPANDER (border_exp), TRUE);
  border_inner = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  eog_editor_color_palette_init (&plugin->ellipse_border_palette, TRUE,
                                 on_ellipse_palette_color, on_ellipse_palette_eyedropper, border_ctx);
  g_object_set_data_full (G_OBJECT (plugin->ellipse_border_palette.box), "editor-ellipse-ctx",
                          border_ctx, g_free);
  gtk_box_pack_start (GTK_BOX (border_inner), plugin->ellipse_border_palette.box, FALSE, FALSE, 0);
  widths = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  plugin->ellipse_width_box = widths;
  for (index = 0; index < 4; index++) {
    GtkWidget *button = gtk_button_new ();
    GtkWidget *area = gtk_drawing_area_new ();
    char *tip = g_strdup_printf (_("%d px"), editor_widths[index]);
    gtk_widget_set_size_request (area, 36, 18);
    g_object_set_data (G_OBJECT (area), "editor-width", GINT_TO_POINTER (editor_widths[index]));
    g_object_set_data (G_OBJECT (button), "editor-width", GINT_TO_POINTER (editor_widths[index]));
    g_signal_connect (area, "draw", G_CALLBACK (on_ellipse_width_draw), plugin);
    gtk_container_add (GTK_CONTAINER (button), area);
    gtk_widget_set_tooltip_text (button, tip);
    atk_object_set_name (gtk_widget_get_accessible (button), tip);
    g_free (tip);
    g_signal_connect (button, "clicked", G_CALLBACK (on_ellipse_width_preset), plugin);
    plugin->ellipse_width_presets[index] = button;
    gtk_box_pack_start (GTK_BOX (widths), button, FALSE, FALSE, 0);
  }
  plugin->ellipse_width_spin = gtk_spin_button_new_with_range (1, 100, 1);
  gtk_entry_set_width_chars (GTK_ENTRY (plugin->ellipse_width_spin), 4);
  g_signal_connect (plugin->ellipse_width_spin, "value-changed", G_CALLBACK (on_ellipse_width_spin), plugin);
  gtk_box_pack_end (GTK_BOX (widths), plugin->ellipse_width_spin, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (border_inner), widths, FALSE, FALSE, 0);
  gtk_container_add (GTK_CONTAINER (border_exp), border_inner);
  gtk_box_pack_start (GTK_BOX (box), border_exp, FALSE, FALSE, 0);

  fill_exp = gtk_expander_new (_("Fill"));
  gtk_expander_set_expanded (GTK_EXPANDER (fill_exp), TRUE);
  fill_inner = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  eog_editor_color_palette_init (&plugin->ellipse_fill_palette, TRUE,
                                 on_ellipse_palette_color, on_ellipse_palette_eyedropper, fill_ctx);
  g_object_set_data_full (G_OBJECT (plugin->ellipse_fill_palette.box), "editor-ellipse-fill-ctx",
                          fill_ctx, g_free);
  gtk_box_pack_start (GTK_BOX (fill_inner), plugin->ellipse_fill_palette.box, FALSE, FALSE, 0);
  gtk_container_add (GTK_CONTAINER (fill_exp), fill_inner);
  gtk_box_pack_start (GTK_BOX (box), fill_exp, FALSE, FALSE, 0);

  plugin->ellipse_mode_buttons[0] = plugin->ellipse_mode_buttons[1] = plugin->ellipse_mode_buttons[2] = NULL;
  plugin->ellipse_border_target = NULL;
  plugin->ellipse_fill_target = NULL;
  for (index = 0; index < 5; index++)
    plugin->ellipse_recent_buttons[index] = NULL;

  plugin->ellipse_popover = gtk_popover_new (plugin->ellipse_tool_button);
  gtk_popover_set_position (GTK_POPOVER (plugin->ellipse_popover), GTK_POS_RIGHT);
  gtk_container_add (GTK_CONTAINER (plugin->ellipse_popover), box);
  gtk_widget_show_all (box);
  refresh_ellipse_controls (plugin);
  g_signal_connect (plugin->ellipse_popover, "closed", G_CALLBACK (on_popover_closed), plugin);
}
