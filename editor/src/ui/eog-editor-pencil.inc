/*
 * Pencil tool. Properties follow the Line popover layout with a Smoothing
 * control. Drawing always creates a new stroke while Pencil is active.
 */

static void request_eyedropper (EogCropPlugin *plugin, EogEditorColorTarget target);


#define EOG_EDITOR_PENCIL_BRUSH_THRESHOLD 8.0

static void refresh_pencil_controls (EogCropPlugin *plugin);
static void cancel_pencil_gesture (EogCropPlugin *plugin);

static void
load_pencil_prefs (EogCropPlugin *plugin)
{
  eog_editor_prefs_get_pencil (&plugin->pencil_color,
                               &plugin->pencil_stroke,
                               &plugin->pencil_smoothing);
}

static void
remember_pencil_style (EogCropPlugin *plugin)
{
  eog_editor_prefs_set_pencil (plugin->pencil_color,
                               plugin->pencil_stroke,
                               plugin->pencil_smoothing);
}

static void
adopt_pencil_style (EogCropPlugin *plugin, const EogEditorPencil *pencil)
{
  plugin->pencil_color = pencil->rgb;
  plugin->pencil_stroke = pencil->stroke;
  plugin->pencil_smoothing = pencil->smoothing;
  refresh_pencil_controls (plugin);
}

static void
commit_pencil_style (EogCropPlugin *plugin)
{
  if (!plugin->pencil_style_pending || plugin->sheet == NULL)
    return;
  eog_editor_sheet_record_pencil (plugin->sheet, &plugin->edit, &plugin->pencil_style_before);
  plugin->pencil_style_pending = FALSE;
  remember_pencil_style (plugin);
}

static void
clear_pencil_selection (EogCropPlugin *plugin)
{
  commit_pencil_style (plugin);
  if (plugin->pencil_gesture)
    cancel_pencil_gesture (plugin);
  plugin->have_pencil_selected = FALSE;
  plugin->pencil_gesture = FALSE;
  plugin->pencil_preview_active = FALSE;
}

static void
cancel_pencil_gesture (EogCropPlugin *plugin)
{
  if (!plugin->pencil_gesture)
    return;
  editor_debug ("[Editor][Pencil]", "stroke cancelled");
  if (plugin->pencil_gesture_kind != EOG_EDITOR_PENCIL_DRAW && plugin->sheet != NULL)
    eog_editor_sheet_set_pencil (plugin->sheet, NULL, &plugin->pencil_gesture_before, FALSE);
  if (plugin->pencil_live_points != NULL) {
    eog_editor_pencil_points_unref (plugin->pencil_live_points);
    plugin->pencil_live_points = NULL;
  }
  eog_editor_pencil_clear (&plugin->pencil_preview);
  plugin->pencil_gesture = FALSE;
  plugin->pencil_preview_active = FALSE;
  plugin->pencil_pen_down = FALSE;
  release_pointer (plugin);
  invalidate_all (plugin);
}

static void
apply_selected_pencil_style (EogCropPlugin *plugin)
{
  EogEditorPencil pencil;

  remember_pencil_style (plugin);
  if (!plugin->have_pencil_selected || plugin->sheet == NULL)
    return;
  if (!plugin->pencil_style_pending) {
    if (!eog_editor_sheet_find_pencil (plugin->sheet, plugin->selected_pencil, &plugin->pencil_style_before))
      return;
    plugin->pencil_style_pending = TRUE;
  }
  pencil = plugin->pencil_style_before;
  pencil.rgb = plugin->pencil_color;
  pencil.stroke = plugin->pencil_stroke;
  pencil.smoothing = plugin->pencil_smoothing;
  eog_editor_sheet_set_pencil (plugin->sheet, NULL, &pencil, FALSE);
  if (plugin->pencil_icon != NULL)
    gtk_widget_queue_draw (plugin->pencil_icon);
  invalidate_all (plugin);
}

static gboolean
pointer_hits_pencil (EogCropPlugin *plugin, const EogEditorPencil *pencil, double widget_x, double widget_y)
{
  double image_x = 0.0;
  double image_y = 0.0;
  double tolerance;

  if (!pointer_to_image (plugin, widget_x, widget_y, &image_x, &image_y))
    return FALSE;
  tolerance = plugin->geom.zoom > 0.0 ? 4.0 / plugin->geom.zoom : 4.0;
  return eog_editor_pencil_contains (pencil, image_x, image_y, tolerance);
}

static gboolean
selected_pencil_handle (EogCropPlugin *plugin, double widget_x, double widget_y, EogEditorRectHit *hit)
{
  EogEditorPencil pencil;
  double x;
  double y;
  double width;
  double height;
  double lx1;
  double ly1;
  double lx2;
  double ly2;
  double wx;
  double wy;
  double wx2;
  double wy2;
  EogCropRect working;

  if (hit != NULL)
    *hit = EOG_EDITOR_RECT_HIT_NONE;
  if (!plugin->have_pencil_selected || plugin->sheet == NULL)
    return FALSE;
  if (!eog_editor_sheet_find_pencil (plugin->sheet, plugin->selected_pencil, &pencil))
    return FALSE;
  if (eog_editor_pencil_is_dot (&pencil))
    return FALSE;
  eog_editor_pencil_bounds (&pencil, &x, &y, &width, &height);
  working = eog_crop_edit_working (&plugin->edit);
  eog_editor_line_to_local (&working, x, y, &lx1, &ly1);
  eog_editor_line_to_local (&working, x + width, y + height, &lx2, &ly2);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx1, ly1, &wx, &wy);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx2, ly2, &wx2, &wy2);
  {
    EogEditorRectHit found = eog_editor_rect_hit_handle (widget_x, widget_y,
                                                         wx, wy, wx2 - wx, wy2 - wy,
                                                         plugin->geom.viewport_width,
                                                         plugin->geom.viewport_height);
    if (found == EOG_EDITOR_RECT_HIT_NONE)
      return FALSE;
    if (hit != NULL)
      *hit = found;
    return TRUE;
  }
}

static void
paint_pencil_widget (EogCropPlugin *plugin,
                     cairo_t *cr,
                     const EogCropRect *working,
                     const EogEditorPencil *pencil,
                     gboolean handles)
{
  EogEditorPencil local = *pencil;
  double zoom = plugin->geom.zoom > 0.0 ? plugin->geom.zoom : 1.0;
  double x;
  double y;
  double width;
  double height;
  double lx1, ly1, lx2, ly2;
  double wx, wy, wx2, wy2;
  EogCropHandles marks;
  EogCropHandleMark *points[8];
  int index;

  local.origin_x -= working->x;
  local.origin_y -= working->y;
  cairo_save (cr);
  cairo_translate (cr, plugin->frame.origin_x, plugin->frame.origin_y);
  cairo_scale (cr, zoom, zoom);
  eog_editor_pencil_paint (cr, &local, eog_editor_line_display_width (pencil->stroke, 1.0));
  cairo_restore (cr);

  if (!handles || !eog_editor_tool_manipulates (plugin->tools.active) ||
      plugin->tools.active == EOG_EDITOR_TOOL_PENCIL)
    return;
  if (eog_editor_pencil_is_dot (pencil)) {
    eog_editor_pencil_bounds (pencil, &x, &y, &width, &height);
    eog_editor_line_to_local (working, x, y, &lx1, &ly1);
    eog_editor_line_to_local (working, x + width, y + height, &lx2, &ly2);
    eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                              lx1, ly1, &wx, &wy);
    eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                              lx2, ly2, &wx2, &wy2);
    cairo_set_source_rgba (cr, 1, 1, 1, 0.7);
    cairo_set_line_width (cr, 1.0);
    cairo_rectangle (cr, wx, wy, wx2 - wx, wy2 - wy);
    cairo_stroke (cr);
    return;
  }

  eog_editor_pencil_bounds (pencil, &x, &y, &width, &height);
  eog_editor_line_to_local (working, x, y, &lx1, &ly1);
  eog_editor_line_to_local (working, x + width, y + height, &lx2, &ly2);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx1, ly1, &wx, &wy);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height,
                            lx2, ly2, &wx2, &wy2);
  cairo_set_source_rgba (cr, 1, 1, 1, 0.55);
  cairo_set_line_width (cr, 1.0);
  cairo_rectangle (cr, wx, wy, wx2 - wx, wy2 - wy);
  cairo_stroke (cr);
  cairo_set_source_rgba (cr, 0.1, 0.1, 0.1, 0.45);
  cairo_rectangle (cr, wx + 1.0, wy + 1.0, wx2 - wx - 2.0, wy2 - wy - 2.0);
  cairo_stroke (cr);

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
paint_pencil_brush_cursor (EogCropPlugin *plugin, cairo_t *cr)
{
  double diameter;
  double wx = 0.0;
  double wy = 0.0;

  if (!tool_is_pencil (plugin) || !plugin->pointer_on_image || plugin->pencil_gesture)
    return;
  diameter = plugin->pencil_stroke * (plugin->geom.zoom > 0.0 ? plugin->geom.zoom : 1.0);
  if (diameter < EOG_EDITOR_PENCIL_BRUSH_THRESHOLD)
    return;
  eog_crop_image_to_widget (&plugin->frame,
                            plugin->geom.image_width,
                            plugin->geom.image_height,
                            plugin->pointer_image_x,
                            plugin->pointer_image_y,
                            &wx,
                            &wy);
  cairo_save (cr);
  cairo_set_line_width (cr, 1.0);
  cairo_set_source_rgba (cr, 1, 1, 1, 0.9);
  cairo_arc (cr, wx, wy, diameter * 0.5, 0, G_PI * 2);
  cairo_stroke (cr);
  cairo_set_source_rgba (cr, 0, 0, 0, 0.75);
  cairo_arc (cr, wx, wy, diameter * 0.5 - 1.0, 0, G_PI * 2);
  cairo_stroke (cr);
  cairo_restore (cr);
}

static void
append_pencil_sample (EogCropPlugin *plugin, double original_x, double original_y, gboolean force_subpath)
{
  if (plugin->pencil_live_points == NULL)
    return;
  if (force_subpath)
    eog_editor_pencil_points_begin_subpath (plugin->pencil_live_points);
  eog_editor_pencil_points_append (plugin->pencil_live_points, original_x, original_y);
  eog_editor_pencil_clear (&plugin->pencil_preview);
  eog_editor_pencil_init (&plugin->pencil_preview,
                          plugin->pencil_live_points,
                          plugin->pencil_color,
                          plugin->pencil_stroke,
                          plugin->pencil_smoothing);
  plugin->pencil_preview_active = TRUE;
}

static void
update_pencil_drag (EogCropPlugin *plugin, double widget_x, double widget_y, gboolean shift)
{
  double x = 0.0;
  double y = 0.0;
  gboolean on_image;
  EogEditorPencil pencil;

  (void) shift;
  if (!plugin->pencil_gesture)
    return;

  on_image = pointer_to_image (plugin, widget_x, widget_y, &x, &y);
  if (plugin->pencil_gesture_kind == EOG_EDITOR_PENCIL_DRAW) {
    double ox;
    double oy;

    if (!on_image) {
      plugin->pencil_pen_down = FALSE;
      return;
    }
    clamp_local (plugin, &x, &y);
    local_to_original (plugin, x, y, &ox, &oy);
    if (!plugin->pencil_pen_down) {
      append_pencil_sample (plugin, ox, oy, TRUE);
      plugin->pencil_pen_down = TRUE;
    } else {
      append_pencil_sample (plugin, ox, oy, FALSE);
    }
    plugin->pencil_status_x = x;
    plugin->pencil_status_y = y;
    refresh_status (plugin);
    invalidate_overlay (plugin);
    return;
  }

  if (!on_image || plugin->sheet == NULL ||
      !eog_editor_sheet_find_pencil (plugin->sheet, plugin->selected_pencil, &pencil))
    return;
  pencil = plugin->pencil_gesture_before;
  if (plugin->pencil_gesture_kind == EOG_EDITOR_PENCIL_MOVE) {
    eog_editor_pencil_translate (&pencil,
                                 x - plugin->pencil_press_x,
                                 y - plugin->pencil_press_y,
                                 plugin->edit.original_width,
                                 plugin->edit.original_height);
  } else {
    eog_editor_pencil_resize (&plugin->pencil_gesture_before,
                              (EogEditorRectHit) plugin->pencil_gesture_kind,
                              x - plugin->pencil_press_x,
                              y - plugin->pencil_press_y,
                              shift,
                              plugin->edit.original_width,
                              plugin->edit.original_height,
                              &pencil);
  }
  eog_editor_sheet_set_pencil (plugin->sheet, NULL, &pencil, FALSE);
  refresh_status (plugin);
  invalidate_overlay (plugin);
}

static void
finish_pencil_gesture (EogCropPlugin *plugin, GdkEvent *event G_GNUC_UNUSED)
{
  if (!plugin->pencil_gesture)
    return;

  if (plugin->pencil_gesture_kind == EOG_EDITOR_PENCIL_DRAW) {
    unsigned id = 0;
    EogEditorPencil stroke;
    int point_count = plugin->pencil_live_points != NULL ? plugin->pencil_live_points->count : 0;

    memset (&stroke, 0, sizeof stroke);
    editor_debug ("[Editor][Pencil]", "stroke complete with %d points", point_count);
    if (plugin->pencil_live_points != NULL && point_count > 0) {
      eog_editor_pencil_init (&stroke,
                              plugin->pencil_live_points,
                              plugin->pencil_color,
                              plugin->pencil_stroke,
                              plugin->pencil_smoothing);
      editor_debug ("[Editor][Pencil]", "committing annotation");
      if (eog_editor_sheet_add_pencil (plugin->sheet, &plugin->edit, &stroke, &id)) {
        plugin->have_pencil_selected = TRUE;
        plugin->selected_pencil = id;
        plugin->have_line_selected = FALSE;
        plugin->have_rect_selected = FALSE;
        plugin->have_ellipse_selected = FALSE;
        remember_pencil_style (plugin);
        editor_debug ("[Editor][Pencil]", "history create id=%u", id);
      }
      eog_editor_pencil_clear (&stroke);
    }
    if (plugin->pencil_live_points != NULL) {
      eog_editor_pencil_points_unref (plugin->pencil_live_points);
      plugin->pencil_live_points = NULL;
      editor_debug ("[Editor][Pencil]", "released live point buffer");
    }
  } else if (plugin->sheet != NULL) {
    eog_editor_sheet_record_pencil (plugin->sheet, &plugin->edit, &plugin->pencil_gesture_before);
  }

  eog_editor_pencil_clear (&plugin->pencil_preview);
  plugin->pencil_gesture = FALSE;
  plugin->pencil_preview_active = FALSE;
  plugin->pencil_pen_down = FALSE;
  release_pointer (plugin);
  refresh_pencil_controls (plugin);
  refresh_status (plugin);
  invalidate_all (plugin);
}

static gboolean
nudge_selected_pencil (EogCropPlugin *plugin, double dx, double dy)
{
  EogEditorPencil pencil;

  if (!plugin->have_pencil_selected || plugin->sheet == NULL)
    return FALSE;
  if (!eog_editor_sheet_find_pencil (plugin->sheet, plugin->selected_pencil, &pencil))
    return FALSE;
  eog_editor_pencil_translate (&pencil, dx, dy,
                               plugin->edit.original_width,
                               plugin->edit.original_height);
  eog_editor_sheet_set_pencil (plugin->sheet, &plugin->edit, &pencil, TRUE);
  refresh_status (plugin);
  invalidate_all (plugin);
  return TRUE;
}

static void
begin_pencil_draw (EogCropPlugin *plugin, GdkEventButton *event, double x, double y)
{
  double ox;
  double oy;

  clear_line_selection (plugin);
  clear_rect_selection (plugin);
  clear_ellipse_selection (plugin);
  commit_pencil_style (plugin);
  plugin->have_pencil_selected = FALSE;
  if (plugin->pencil_live_points != NULL)
    eog_editor_pencil_points_unref (plugin->pencil_live_points);
  eog_editor_pencil_clear (&plugin->pencil_preview);
  plugin->pencil_live_points = eog_editor_pencil_points_new ();
  local_to_original (plugin, x, y, &ox, &oy);
  eog_editor_pencil_points_begin_subpath (plugin->pencil_live_points);
  eog_editor_pencil_points_append (plugin->pencil_live_points, ox, oy);
  eog_editor_pencil_init (&plugin->pencil_preview,
                          plugin->pencil_live_points,
                          plugin->pencil_color,
                          plugin->pencil_stroke,
                          plugin->pencil_smoothing);
  plugin->pencil_preview_active = TRUE;
  editor_debug ("[Editor][Pencil]",
                "stroke begin at %.1f,%.1f (initial allocation)",
                ox,
                oy);
  plugin->pencil_gesture = TRUE;
  plugin->pencil_gesture_kind = EOG_EDITOR_PENCIL_DRAW;
  plugin->pencil_press_x = x;
  plugin->pencil_press_y = y;
  plugin->pencil_status_x = x;
  plugin->pencil_status_y = y;
  plugin->pencil_pen_down = TRUE;
  grab_pointer (plugin, (GdkEvent *) event);
}

static void
begin_pencil_edit (EogCropPlugin *plugin,
                   GdkEventButton *event,
                   const EogEditorPencil *pencil,
                   int kind,
                   double x,
                   double y)
{
  commit_pencil_style (plugin);
  clear_line_selection (plugin);
  clear_rect_selection (plugin);
  clear_ellipse_selection (plugin);
  plugin->have_pencil_selected = TRUE;
  plugin->selected_pencil = pencil->id;
  plugin->pencil_gesture_before = *pencil;
  adopt_pencil_style (plugin, pencil);
  plugin->pencil_gesture = TRUE;
  plugin->pencil_gesture_kind = kind;
  plugin->pencil_press_x = x;
  plugin->pencil_press_y = y;
  grab_pointer (plugin, (GdkEvent *) event);
  refresh_pencil_controls (plugin);
}

static gboolean
on_pencil_icon_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  EogEditorIconColor ink;

  gtk_widget_get_allocation (widget, &allocation);
  resolve_icon_ink (widget, &ink);
  eog_editor_pencil_icon_paint (cr, allocation.width, allocation.height, &ink, plugin->pencil_color);
  return TRUE;
}

static gboolean
on_pencil_preset_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  int width = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-width"));
  gboolean selected = width == plugin->pencil_stroke;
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
                             width, plugin->pencil_color);
  return TRUE;
}

static void
choose_pencil_color (EogCropPlugin *plugin, guint32 color, gboolean recent)
{
  plugin->pencil_color = color & 0xFFFFFFu;
  apply_selected_pencil_style (plugin);
  if (recent)
    eog_editor_prefs_push_recent (plugin->pencil_color);
  refresh_pencil_controls (plugin);
  refresh_property_swatches (plugin);
  refresh_status (plugin);
}

static void
on_pencil_width_preset (GtkButton *button, EogCropPlugin *plugin)
{
  plugin->pencil_stroke = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-width"));
  plugin->updating_pencil = TRUE;
  if (plugin->pencil_width_spin != NULL)
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->pencil_width_spin), plugin->pencil_stroke);
  plugin->updating_pencil = FALSE;
  apply_selected_pencil_style (plugin);
  refresh_pencil_controls (plugin);
}

static void
on_pencil_width_spin (GtkSpinButton *spin, EogCropPlugin *plugin)
{
  int value;

  if (plugin->updating_pencil)
    return;
  value = gtk_spin_button_get_value_as_int (spin);
  if (value < 1)
    value = 1;
  if (value > 100)
    value = 100;
  plugin->pencil_stroke = value;
  apply_selected_pencil_style (plugin);
  refresh_pencil_controls (plugin);
}


static void
on_pencil_smooth_toggled (GtkToggleButton *button, EogCropPlugin *plugin)
{
  int level;

  if (plugin->updating_pencil || !gtk_toggle_button_get_active (button))
    return;
  level = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-smooth"));
  plugin->pencil_smoothing = level;
  apply_selected_pencil_style (plugin);
  refresh_pencil_controls (plugin);
}


static void
on_pencil_palette_color (gpointer user_data, guint32 color, gboolean enable G_GNUC_UNUSED)
{
  EogCropPlugin *plugin = user_data;
  choose_pencil_color (plugin, color, TRUE);
  eog_editor_color_palettes_refresh_all_recents ();
}

static void
on_pencil_palette_eyedropper (gpointer user_data)
{
  request_eyedropper (user_data, EOG_EDITOR_COLOR_TARGET_PENCIL);
}


static void
refresh_pencil_controls (EogCropPlugin *plugin)
{
  int index;

  if (plugin->pencil_width_spin != NULL) {
    plugin->updating_pencil = TRUE;
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->pencil_width_spin), plugin->pencil_stroke);
    plugin->updating_pencil = FALSE;
  }
  for (index = 0; index < 4; index++) {
    if (plugin->pencil_width_presets[index] != NULL)
      gtk_widget_queue_draw (plugin->pencil_width_presets[index]);
  }
  plugin->updating_pencil = TRUE;
  for (index = 0; index < 4; index++) {
    if (plugin->pencil_smooth_buttons[index] != NULL)
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->pencil_smooth_buttons[index]),
                                    plugin->pencil_smoothing == index);
  }
  plugin->updating_pencil = FALSE;
  if (plugin->pencil_colors.box != NULL)
    eog_editor_color_palette_refresh (&plugin->pencil_colors, plugin->pencil_color, TRUE, TRUE);
  if (plugin->pencil_popover != NULL)
    gtk_widget_queue_draw (plugin->pencil_popover);
  if (plugin->pencil_icon != NULL)
    gtk_widget_queue_draw (plugin->pencil_icon);
}

static void
on_pencil_popover_closed (GtkPopover *popover G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  commit_pencil_style (plugin);
  plugin->tools.popover_open = FALSE;
}

static void
build_pencil_popover (EogCropPlugin *plugin)
{
  GtkWidget *box;
  GtkWidget *widths;
  GtkWidget *smooth_row;
  GtkWidget *smooth_label;
  GtkWidget *smooth_box;
  const char *smooth_names[] = { "None", "Low", "Medium", "High" };
  int index;

  plugin->pencil_popover = gtk_popover_new (plugin->pencil_tool_button);
  gtk_popover_set_position (GTK_POPOVER (plugin->pencil_popover), GTK_POS_RIGHT);
  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  gtk_container_set_border_width (GTK_CONTAINER (box), 8);

  widths = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  for (index = 0; index < 4; index++) {
    GtkWidget *button = gtk_button_new ();
    GtkWidget *area = gtk_drawing_area_new ();
    gtk_widget_set_size_request (area, 36, 22);
    g_object_set_data (G_OBJECT (area), "editor-width", GINT_TO_POINTER (editor_widths[index]));
    g_object_set_data (G_OBJECT (button), "editor-width", GINT_TO_POINTER (editor_widths[index]));
    g_signal_connect (area, "draw", G_CALLBACK (on_pencil_preset_draw), plugin);
    gtk_container_add (GTK_CONTAINER (button), area);
    {
      char *tip = g_strdup_printf (_("%d px"), editor_widths[index]);
      gtk_widget_set_tooltip_text (button, tip);
      g_free (tip);
    }
    g_signal_connect (button, "clicked", G_CALLBACK (on_pencil_width_preset), plugin);
    plugin->pencil_width_presets[index] = button;
    gtk_box_pack_start (GTK_BOX (widths), button, FALSE, FALSE, 0);
  }
  plugin->pencil_width_spin = gtk_spin_button_new_with_range (1, 100, 1);
  gtk_entry_set_width_chars (GTK_ENTRY (plugin->pencil_width_spin), 3);
  gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->pencil_width_spin), plugin->pencil_stroke);
  g_signal_connect (plugin->pencil_width_spin, "value-changed", G_CALLBACK (on_pencil_width_spin), plugin);
  gtk_box_pack_start (GTK_BOX (widths), plugin->pencil_width_spin, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), widths, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), gtk_separator_new (GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 0);

  gtk_widget_set_size_request (box, 440, -1);
  eog_editor_color_palette_init (&plugin->pencil_colors, FALSE,
                                 on_pencil_palette_color, on_pencil_palette_eyedropper, plugin);
  for (index = 0; index < EOG_EDITOR_RECENT_LIMIT; index++)
    plugin->pencil_recent_buttons[index] = plugin->pencil_colors.recent[index];
  gtk_box_pack_start (GTK_BOX (box), plugin->pencil_colors.box, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), gtk_separator_new (GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 0);

  smooth_row = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
  smooth_label = gtk_label_new (_("Smoothing"));
  gtk_widget_set_halign (smooth_label, GTK_ALIGN_START);
  gtk_box_pack_start (GTK_BOX (smooth_row), smooth_label, FALSE, FALSE, 0);
  smooth_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
  gtk_style_context_add_class (gtk_widget_get_style_context (smooth_box), "linked");
  for (index = 0; index < 4; index++) {
    GtkWidget *button = gtk_toggle_button_new_with_label (_(smooth_names[index]));
    g_object_set_data (G_OBJECT (button), "editor-smooth", GINT_TO_POINTER (index));
    g_signal_connect (button, "toggled", G_CALLBACK (on_pencil_smooth_toggled), plugin);
    plugin->pencil_smooth_buttons[index] = button;
    gtk_box_pack_start (GTK_BOX (smooth_box), button, TRUE, TRUE, 0);
  }
  gtk_box_pack_start (GTK_BOX (smooth_row), smooth_box, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), smooth_row, FALSE, FALSE, 0);

  gtk_container_add (GTK_CONTAINER (plugin->pencil_popover), box);
  gtk_widget_show_all (box);
  refresh_pencil_controls (plugin);
  g_signal_connect (plugin->pencil_popover, "closed", G_CALLBACK (on_pencil_popover_closed), plugin);
}
