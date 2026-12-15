/*
 * Transient Eyedropper sampling interaction. Not a toolbar tool.
 */

static void cancel_eyedropper (EogCropPlugin *plugin, gboolean commit_restore);
static void finish_eyedropper_sample (EogCropPlugin *plugin, guint32 color);
static void update_eyedropper_preview (EogCropPlugin *plugin, double widget_x, double widget_y);
static void destroy_eyedropper_preview (EogCropPlugin *plugin);
static void apply_color_target (EogCropPlugin *plugin,
                               EogEditorColorTarget target,
                               guint32 color,
                               gboolean enable,
                               gboolean push_recent);

static void
eyedropper_read_target (EogCropPlugin *plugin,
                        EogEditorColorTarget target,
                        guint32 *color,
                        gboolean *enabled)
{
  *color = 0;
  *enabled = TRUE;
  switch (target) {
  case EOG_EDITOR_COLOR_TARGET_LINE:
    *color = plugin->line_color;
    break;
  case EOG_EDITOR_COLOR_TARGET_PENCIL:
    *color = plugin->pencil_color;
    break;
  case EOG_EDITOR_COLOR_TARGET_RECT_BORDER:
    *color = plugin->rect_border;
    *enabled = plugin->rect_mode != EOG_EDITOR_RECT_FILL;
    break;
  case EOG_EDITOR_COLOR_TARGET_RECT_FILL:
    *color = plugin->rect_fill;
    *enabled = plugin->rect_mode != EOG_EDITOR_RECT_OUTLINE;
    break;
  case EOG_EDITOR_COLOR_TARGET_ELLIPSE_BORDER:
    *color = plugin->ellipse_border;
    *enabled = plugin->ellipse_mode != EOG_EDITOR_RECT_FILL;
    break;
  case EOG_EDITOR_COLOR_TARGET_ELLIPSE_FILL:
    *color = plugin->ellipse_fill;
    *enabled = plugin->ellipse_mode != EOG_EDITOR_RECT_OUTLINE;
    break;
  case EOG_EDITOR_COLOR_TARGET_TEXT_FG:
    *color = plugin->text_color;
    break;
  case EOG_EDITOR_COLOR_TARGET_TEXT_OUTLINE:
    *color = plugin->text_outline_color;
    *enabled = plugin->text_outline_enabled;
    break;
  case EOG_EDITOR_COLOR_TARGET_TEXT_BACKGROUND:
    *color = plugin->text_background_color;
    *enabled = plugin->text_background_enabled;
    break;
  default:
    break;
  }
}

static int
shape_mode_from_enabled (gboolean border_enabled, gboolean fill_enabled)
{
  if (border_enabled && fill_enabled)
    return EOG_EDITOR_RECT_BOTH;
  if (fill_enabled)
    return EOG_EDITOR_RECT_FILL;
  return EOG_EDITOR_RECT_OUTLINE;
}

static void
apply_color_target (EogCropPlugin *plugin,
                   EogEditorColorTarget target,
                   guint32 color,
                   gboolean enable,
                   gboolean push_recent)
{
  color &= 0xFFFFFFu;
  switch (target) {
  case EOG_EDITOR_COLOR_TARGET_LINE:
    choose_line_color (plugin, color, push_recent && enable);
    break;
  case EOG_EDITOR_COLOR_TARGET_PENCIL:
    choose_pencil_color (plugin, color, push_recent && enable);
    break;
  case EOG_EDITOR_COLOR_TARGET_RECT_BORDER:
    if (enable) {
      plugin->rect_border = color;
      plugin->rect_mode = shape_mode_from_enabled (TRUE,
                                                   plugin->rect_mode != EOG_EDITOR_RECT_OUTLINE);
    } else if (plugin->rect_mode != EOG_EDITOR_RECT_OUTLINE) {
      plugin->rect_mode = EOG_EDITOR_RECT_FILL;
    }
    apply_rectangle_style (plugin);
    if (push_recent && enable)
      eog_editor_prefs_push_recent (color);
    refresh_property_swatches (plugin);
    refresh_status (plugin);
    break;
  case EOG_EDITOR_COLOR_TARGET_RECT_FILL:
    if (enable) {
      plugin->rect_fill = color;
      plugin->rect_mode = shape_mode_from_enabled (plugin->rect_mode != EOG_EDITOR_RECT_FILL,
                                                   TRUE);
    } else if (plugin->rect_mode != EOG_EDITOR_RECT_FILL) {
      plugin->rect_mode = EOG_EDITOR_RECT_OUTLINE;
    }
    apply_rectangle_style (plugin);
    if (push_recent && enable)
      eog_editor_prefs_push_recent (color);
    refresh_property_swatches (plugin);
    refresh_status (plugin);
    break;
  case EOG_EDITOR_COLOR_TARGET_ELLIPSE_BORDER:
    if (enable) {
      plugin->ellipse_border = color;
      plugin->ellipse_mode = shape_mode_from_enabled (TRUE,
                                                      plugin->ellipse_mode != EOG_EDITOR_RECT_OUTLINE);
    } else if (plugin->ellipse_mode != EOG_EDITOR_RECT_OUTLINE) {
      plugin->ellipse_mode = EOG_EDITOR_RECT_FILL;
    }
    apply_ellipse_style (plugin);
    if (push_recent && enable)
      eog_editor_prefs_push_recent (color);
    refresh_property_swatches (plugin);
    refresh_status (plugin);
    break;
  case EOG_EDITOR_COLOR_TARGET_ELLIPSE_FILL:
    if (enable) {
      plugin->ellipse_fill = color;
      plugin->ellipse_mode = shape_mode_from_enabled (plugin->ellipse_mode != EOG_EDITOR_RECT_FILL,
                                                      TRUE);
    } else if (plugin->ellipse_mode != EOG_EDITOR_RECT_FILL) {
      plugin->ellipse_mode = EOG_EDITOR_RECT_OUTLINE;
    }
    apply_ellipse_style (plugin);
    if (push_recent && enable)
      eog_editor_prefs_push_recent (color);
    refresh_property_swatches (plugin);
    refresh_status (plugin);
    break;
  case EOG_EDITOR_COLOR_TARGET_TEXT_FG:
    apply_text_role_color (plugin, EOG_EDITOR_TEXT_ROLE_FG, color, TRUE);
    break;
  case EOG_EDITOR_COLOR_TARGET_TEXT_OUTLINE:
    apply_text_role_color (plugin, EOG_EDITOR_TEXT_ROLE_OUTLINE, color, enable);
    break;
  case EOG_EDITOR_COLOR_TARGET_TEXT_BACKGROUND:
    apply_text_role_color (plugin, EOG_EDITOR_TEXT_ROLE_BACKGROUND, color, enable);
    break;
  default:
    break;
  }
}

static void
destroy_eyedropper_preview (EogCropPlugin *plugin)
{
  if (plugin->eyedropper_preview != NULL) {
    GtkWidget *host = gtk_widget_get_parent (plugin->eyedropper_preview);
    if (host != NULL && plugin->eyedropper_preview_position_id != 0)
      g_signal_handler_disconnect (host, plugin->eyedropper_preview_position_id);
    plugin->eyedropper_preview_position_id = 0;
    gtk_widget_destroy (plugin->eyedropper_preview);
    plugin->eyedropper_preview = NULL;
  }
  g_clear_object (&plugin->eyedropper_tile);
}

static gboolean
on_eyedropper_preview_draw (GtkWidget *widget G_GNUC_UNUSED, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  char hex[16];
  int tile_size = 11;
  double mag = 90.0;
  double cell;
  int x;
  int y;
  GdkPixbuf *tile = plugin->eyedropper_tile;

  gtk_widget_get_allocation (widget, &allocation);
  cairo_set_source_rgba (cr, 0.12, 0.12, 0.12, 0.92);
  cairo_rectangle (cr, 0, 0, allocation.width, allocation.height);
  cairo_fill (cr);

  if (tile != NULL) {
    tile_size = gdk_pixbuf_get_width (tile);
    cell = mag / (double) tile_size;
    for (y = 0; y < tile_size; y++) {
      for (x = 0; x < tile_size; x++) {
        const guint8 *pixel = gdk_pixbuf_read_pixels (tile) +
                              (gsize) y * (gsize) gdk_pixbuf_get_rowstride (tile) +
                              (gsize) x * 4;
        double px = 8.0 + x * cell;
        double py = 8.0 + y * cell;
        if (pixel[3] == 0) {
          /* Distinguish unavailable / transparent neighbors. */
          cairo_set_source_rgba (cr, 0.35, 0.35, 0.35, 1.0);
          cairo_rectangle (cr, px, py, cell, cell);
          cairo_fill (cr);
          cairo_set_source_rgba (cr, 0.55, 0.55, 0.55, 1.0);
          cairo_move_to (cr, px, py);
          cairo_line_to (cr, px + cell, py + cell);
          cairo_stroke (cr);
        } else {
          cairo_set_source_rgba (cr, pixel[0] / 255.0, pixel[1] / 255.0, pixel[2] / 255.0, 1.0);
          cairo_rectangle (cr, px, py, cell + 0.5, cell + 0.5);
          cairo_fill (cr);
        }
      }
    }
    {
      double cx = 8.0 + (tile_size / 2) * cell;
      double cy = 8.0 + (tile_size / 2) * cell;
      cairo_set_source_rgba (cr, 1, 1, 1, 0.95);
      cairo_set_line_width (cr, 1.5);
      cairo_rectangle (cr, cx, cy, cell, cell);
      cairo_stroke (cr);
      cairo_set_source_rgba (cr, 0, 0, 0, 0.95);
      cairo_set_line_width (cr, 1.0);
      cairo_rectangle (cr, cx + 1.0, cy + 1.0, cell - 2.0, cell - 2.0);
      cairo_stroke (cr);
    }
  }

  cairo_set_source_rgba (cr,
                         ((plugin->eyedropper_preview_rgb >> 16) & 255) / 255.0,
                         ((plugin->eyedropper_preview_rgb >> 8) & 255) / 255.0,
                         (plugin->eyedropper_preview_rgb & 255) / 255.0,
                         plugin->eyedropper_preview_valid ? 1.0 : 0.35);
  cairo_rectangle (cr, 8.0, mag + 16.0, 28.0, 18.0);
  cairo_fill_preserve (cr);
  cairo_set_source_rgba (cr, 1, 1, 1, 0.8);
  cairo_stroke (cr);

  if (plugin->eyedropper_preview_valid)
    g_snprintf (hex, sizeof hex, "#%06X", plugin->eyedropper_preview_rgb & 0xFFFFFFu);
  else if (plugin->eyedropper_preview_transparent)
    g_snprintf (hex, sizeof hex, "Transparent");
  else
    g_snprintf (hex, sizeof hex, "—");
  cairo_set_source_rgba (cr, 1, 1, 1, 1);
  cairo_select_font_face (cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
  cairo_set_font_size (cr, 12.0);
  cairo_move_to (cr, 42.0, mag + 30.0);
  cairo_show_text (cr, hex);
  return TRUE;
}

static gboolean
on_eyedropper_preview_position (GtkOverlay *overlay G_GNUC_UNUSED,
                               GtkWidget *widget,
                               GdkRectangle *allocation,
                               EogCropPlugin *plugin)
{
  int width = 120;
  int height = 140;
  int margin = 18;
  int view_w;
  int view_h;

  if (widget != plugin->eyedropper_preview)
    return FALSE;
  view_w = plugin->geom.viewport_width > 0 ? plugin->geom.viewport_width : 400;
  view_h = plugin->geom.viewport_height > 0 ? plugin->geom.viewport_height : 300;
  allocation->width = width;
  allocation->height = height;
  allocation->x = (int) plugin->eyedropper_widget_x + margin;
  allocation->y = (int) plugin->eyedropper_widget_y + margin;
  if (allocation->x + width > view_w - 4)
    allocation->x = (int) plugin->eyedropper_widget_x - width - margin;
  if (allocation->y + height > view_h - 4)
    allocation->y = (int) plugin->eyedropper_widget_y - height - margin;
  if (allocation->x < 4)
    allocation->x = 4;
  if (allocation->y < 4)
    allocation->y = 4;
  return TRUE;
}

static void
ensure_eyedropper_preview (EogCropPlugin *plugin)
{
  GtkWidget *host;

  if (plugin->eyedropper_preview != NULL || plugin->overlay == NULL)
    return;
  host = gtk_widget_get_parent (plugin->overlay);
  if (host == NULL || !GTK_IS_OVERLAY (host))
    return;
  plugin->eyedropper_preview = gtk_drawing_area_new ();
  gtk_widget_set_size_request (plugin->eyedropper_preview, 120, 140);
  gtk_widget_set_sensitive (plugin->eyedropper_preview, FALSE);
  g_signal_connect (plugin->eyedropper_preview, "draw",
                    G_CALLBACK (on_eyedropper_preview_draw), plugin);
  plugin->eyedropper_preview_position_id =
    g_signal_connect (host, "get-child-position",
                      G_CALLBACK (on_eyedropper_preview_position), plugin);
  gtk_overlay_add_overlay (GTK_OVERLAY (host), plugin->eyedropper_preview);
  gtk_overlay_set_overlay_pass_through (GTK_OVERLAY (host), plugin->eyedropper_preview, TRUE);
  gtk_widget_show (plugin->eyedropper_preview);
}

static void
update_eyedropper_preview (EogCropPlugin *plugin, double widget_x, double widget_y)
{
  EogCropRect working;
  double local_x;
  double local_y;
  double image_x;
  double image_y;
  EogEditorSample sample;
  const EogEditorItem *items = NULL;
  int count = 0;
  GdkPixbuf *tile;

  plugin->eyedropper_widget_x = widget_x;
  plugin->eyedropper_widget_y = widget_y;
  plugin->eyedropper_preview_valid = FALSE;
  plugin->eyedropper_preview_transparent = FALSE;

  if (!pointer_to_image (plugin, widget_x, widget_y, &local_x, &local_y)) {
    destroy_eyedropper_preview (plugin);
    return;
  }
  working = eog_crop_edit_working (&plugin->edit);
  eog_editor_line_to_original (&working, local_x, local_y, &image_x, &image_y);
  if (plugin->sheet != NULL)
    items = eog_editor_sheet_items (plugin->sheet, &count);

  ensure_eyedropper_preview (plugin);
  if (!eog_editor_sample_pixel (plugin->original_pixbuf, &working, items, count,
                               image_x, image_y, &sample) ||
      sample.outside_image) {
    plugin->eyedropper_preview_valid = FALSE;
    g_clear_object (&plugin->eyedropper_tile);
    if (plugin->eyedropper_preview != NULL)
      gtk_widget_queue_draw (plugin->eyedropper_preview);
    gtk_widget_queue_resize (plugin->eyedropper_preview);
    return;
  }

  if (sample.fully_transparent) {
    plugin->eyedropper_preview_transparent = TRUE;
    plugin->eyedropper_preview_valid = FALSE;
  } else {
    plugin->eyedropper_preview_rgb = sample.rgb;
    plugin->eyedropper_preview_valid = TRUE;
  }

  tile = eog_editor_sample_neighborhood (plugin->original_pixbuf, &working, items, count,
                                        image_x, image_y, 11);
  g_clear_object (&plugin->eyedropper_tile);
  plugin->eyedropper_tile = tile;
  if (plugin->eyedropper_preview != NULL) {
    gtk_widget_queue_draw (plugin->eyedropper_preview);
    gtk_widget_queue_resize (plugin->eyedropper_preview);
  }
}

static void
begin_eyedropper (EogCropPlugin *plugin, EogEditorColorTarget target)
{
  guint32 color = 0;
  gboolean enabled = TRUE;

  if (plugin->eyedropper_active)
    cancel_eyedropper (plugin, TRUE);

  eyedropper_read_target (plugin, target, &color, &enabled);
  plugin->eyedropper_active = TRUE;
  plugin->eyedropper_target = target;
  plugin->eyedropper_saved_tool = plugin->tools.active;
  plugin->eyedropper_saved_popover = plugin->tools.popover_open;
  plugin->eyedropper_saved_color = color;
  plugin->eyedropper_saved_enabled = enabled;
  plugin->eyedropper_preserve_text_edit = plugin->text_editing;
  plugin->tools.popover_open = FALSE;
  if (plugin->line_popover != NULL)
    gtk_popover_popdown (GTK_POPOVER (plugin->line_popover));
  if (plugin->rect_popover != NULL)
    gtk_popover_popdown (GTK_POPOVER (plugin->rect_popover));
  if (plugin->ellipse_popover != NULL)
    gtk_popover_popdown (GTK_POPOVER (plugin->ellipse_popover));
  if (plugin->pencil_popover != NULL)
    gtk_popover_popdown (GTK_POPOVER (plugin->pencil_popover));
  if (plugin->text_popover != NULL)
    gtk_popover_popdown (GTK_POPOVER (plugin->text_popover));

  apply_cursor (plugin, EOG_CROP_CURSOR_CROSSHAIR);
  if (plugin->overlay != NULL)
    gtk_widget_grab_focus (plugin->overlay);
  invalidate_all (plugin);
}

static void
cancel_eyedropper (EogCropPlugin *plugin, gboolean commit_restore G_GNUC_UNUSED)
{
  gboolean reopen;
  EogEditorToolId tool;

  if (!plugin->eyedropper_active)
    return;

  /* Preview never mutates the document; cancellation restores UI only. */
  tool = plugin->eyedropper_saved_tool;
  reopen = plugin->eyedropper_saved_popover;

  destroy_eyedropper_preview (plugin);
  plugin->eyedropper_active = FALSE;
  plugin->eyedropper_target = EOG_EDITOR_COLOR_TARGET_NONE;
  plugin->tools.active = tool;
  plugin->tools.popover_open = reopen;
  sync_tool_buttons (plugin);
  if (plugin->eyedropper_preserve_text_edit && plugin->text_editing && plugin->text_view != NULL)
    gtk_widget_grab_focus (plugin->text_view);
  else if (plugin->overlay != NULL)
    gtk_widget_grab_focus (plugin->overlay);
  update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
  invalidate_all (plugin);
}

static void
finish_eyedropper_sample (EogCropPlugin *plugin, guint32 color)
{
  EogEditorColorTarget target = (EogEditorColorTarget) plugin->eyedropper_target;
  gboolean reopen = plugin->eyedropper_saved_popover;
  EogEditorToolId tool = plugin->eyedropper_saved_tool;
  gboolean keep_text = plugin->eyedropper_preserve_text_edit;

  apply_color_target (plugin, target, color, TRUE, TRUE);
  destroy_eyedropper_preview (plugin);
  plugin->eyedropper_active = FALSE;
  plugin->eyedropper_target = EOG_EDITOR_COLOR_TARGET_NONE;
  plugin->tools.active = tool;
  plugin->tools.popover_open = reopen;
  sync_tool_buttons (plugin);
  if (keep_text && plugin->text_editing && plugin->text_view != NULL)
    gtk_widget_grab_focus (plugin->text_view);
  else if (plugin->overlay != NULL)
    gtk_widget_grab_focus (plugin->overlay);
  update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
  invalidate_all (plugin);
}

static gboolean
eyedropper_button_press (EogCropPlugin *plugin, GdkEventButton *event)
{
  EogCropRect working;
  double local_x;
  double local_y;
  double image_x;
  double image_y;
  EogEditorSample sample;
  const EogEditorItem *items = NULL;
  int count = 0;

  if (!plugin->eyedropper_active)
    return FALSE;

  if (event->button == GDK_BUTTON_SECONDARY || event->button == GDK_BUTTON_MIDDLE) {
    cancel_eyedropper (plugin, TRUE);
    return TRUE;
  }
  if (event->button != GDK_BUTTON_PRIMARY)
    return TRUE;

  if (!pointer_to_image (plugin, event->x, event->y, &local_x, &local_y))
    return TRUE;
  working = eog_crop_edit_working (&plugin->edit);
  eog_editor_line_to_original (&working, local_x, local_y, &image_x, &image_y);
  if (plugin->sheet != NULL)
    items = eog_editor_sheet_items (plugin->sheet, &count);
  if (!eog_editor_sample_pixel (plugin->original_pixbuf, &working, items, count,
                               image_x, image_y, &sample) ||
      sample.outside_image || sample.fully_transparent)
    return TRUE;

  finish_eyedropper_sample (plugin, sample.rgb);
  return TRUE;
}

static gboolean
eyedropper_motion (EogCropPlugin *plugin, double widget_x, double widget_y)
{
  if (!plugin->eyedropper_active)
    return FALSE;
  update_eyedropper_preview (plugin, widget_x, widget_y);
  apply_cursor (plugin, EOG_CROP_CURSOR_CROSSHAIR);
  return TRUE;
}

static gboolean
eyedropper_key (EogCropPlugin *plugin, GdkEventKey *event)
{
  if (!plugin->eyedropper_active)
    return FALSE;
  if (event->keyval == GDK_KEY_Escape) {
    cancel_eyedropper (plugin, TRUE);
    return TRUE;
  }
  return TRUE;
}

static void
request_eyedropper (EogCropPlugin *plugin, EogEditorColorTarget target)
{
  begin_eyedropper (plugin, target);
}
