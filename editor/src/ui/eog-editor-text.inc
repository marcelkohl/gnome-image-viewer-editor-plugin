/*
 * Text tool: drag a box, edit inline with GtkTextView, typography via popover.
 */

enum {
  EOG_EDITOR_TEXT_ROLE_FG = 0,
  EOG_EDITOR_TEXT_ROLE_OUTLINE = 1,
  EOG_EDITOR_TEXT_ROLE_BACKGROUND = 2
};

static void refresh_text_controls (EogCropPlugin *plugin);
static void destroy_text_editor (EogCropPlugin *plugin);
static void confirm_text_editing (EogCropPlugin *plugin);
static void cancel_text_editing (EogCropPlugin *plugin);
static void begin_text_inline_edit (EogCropPlugin *plugin, const EogEditorText *text, gboolean is_new);
static void request_eyedropper (EogCropPlugin *plugin, EogEditorColorTarget target);
static void position_text_editor (EogCropPlugin *plugin);
static void apply_text_style_to_editor (EogCropPlugin *plugin);
static void sync_text_edit_content (EogCropPlugin *plugin);
static void text_prefs_from_plugin (EogCropPlugin *plugin, EogEditorTextPrefs *prefs);
static void plugin_from_text_prefs (EogCropPlugin *plugin, const EogEditorTextPrefs *prefs);
static void paint_text_edit_chrome (EogCropPlugin *plugin, cairo_t *cr, const EogCropRect *working);

static void
load_text_prefs (EogCropPlugin *plugin)
{
  EogEditorTextPrefs prefs;
  eog_editor_prefs_get_text (&prefs);
  plugin_from_text_prefs (plugin, &prefs);
}

static void
remember_text_style (EogCropPlugin *plugin)
{
  EogEditorTextPrefs prefs;
  text_prefs_from_plugin (plugin, &prefs);
  eog_editor_prefs_set_text (&prefs);
}

static void
text_prefs_from_plugin (EogCropPlugin *plugin, EogEditorTextPrefs *prefs)
{
  memset (prefs, 0, sizeof *prefs);
  g_strlcpy (prefs->font_family,
             plugin->text_font_family[0] != '\0' ? plugin->text_font_family : EOG_EDITOR_TEXT_FONT_DEFAULT,
             sizeof prefs->font_family);
  prefs->font_size = plugin->text_font_size;
  prefs->bold = plugin->text_bold;
  prefs->italic = plugin->text_italic;
  prefs->underline = plugin->text_underline;
  prefs->align = plugin->text_align;
  prefs->color = plugin->text_color;
  prefs->outline_enabled = plugin->text_outline_enabled;
  prefs->outline_width = plugin->text_outline_width;
  prefs->outline_color = plugin->text_outline_color;
  prefs->background_enabled = plugin->text_background_enabled;
  prefs->background_color = plugin->text_background_color;
}

static void
plugin_from_text_prefs (EogCropPlugin *plugin, const EogEditorTextPrefs *prefs)
{
  g_strlcpy (plugin->text_font_family,
             prefs->font_family[0] != '\0' ? prefs->font_family : EOG_EDITOR_TEXT_FONT_DEFAULT,
             sizeof plugin->text_font_family);
  plugin->text_font_size = prefs->font_size;
  plugin->text_bold = prefs->bold;
  plugin->text_italic = prefs->italic;
  plugin->text_underline = prefs->underline;
  plugin->text_align = prefs->align;
  plugin->text_color = prefs->color;
  plugin->text_outline_enabled = prefs->outline_enabled;
  plugin->text_outline_width = prefs->outline_width;
  plugin->text_outline_color = prefs->outline_color;
  plugin->text_background_enabled = prefs->background_enabled;
  plugin->text_background_color = prefs->background_color;
}

static void
fill_text_style (EogCropPlugin *plugin, EogEditorText *text)
{
  eog_editor_text_set_font_family (text, plugin->text_font_family);
  text->font_size = plugin->text_font_size;
  text->bold = plugin->text_bold;
  text->italic = plugin->text_italic;
  text->underline = plugin->text_underline;
  text->align = plugin->text_align;
  text->color = plugin->text_color;
  text->outline_enabled = plugin->text_outline_enabled;
  text->outline_width = plugin->text_outline_width;
  text->outline_color = plugin->text_outline_color;
  text->background_enabled = plugin->text_background_enabled;
  text->background_color = plugin->text_background_color;
  text->padding = 0;
  text->radius = 0;
}

static void
adopt_text_style (EogCropPlugin *plugin, const EogEditorText *text)
{
  g_strlcpy (plugin->text_font_family,
             text->font_family != NULL ? text->font_family : EOG_EDITOR_TEXT_FONT_DEFAULT,
             sizeof plugin->text_font_family);
  plugin->text_font_size = text->font_size;
  plugin->text_bold = text->bold;
  plugin->text_italic = text->italic;
  plugin->text_underline = text->underline;
  plugin->text_align = text->align;
  plugin->text_color = text->color;
  plugin->text_outline_enabled = text->outline_enabled;
  plugin->text_outline_width = text->outline_width;
  plugin->text_outline_color = text->outline_color;
  plugin->text_background_enabled = text->background_enabled;
  plugin->text_background_color = text->background_color;
  refresh_text_controls (plugin);
}

static gboolean
owned_text_from_selection (EogCropPlugin *plugin, EogEditorText *owned)
{
  EogEditorText view;

  memset (owned, 0, sizeof *owned);
  if (plugin->sheet == NULL || !plugin->have_text_selected)
    return FALSE;
  if (!eog_editor_sheet_find_text (plugin->sheet, plugin->selected_text, &view))
    return FALSE;
  eog_editor_text_copy (owned, &view);
  return TRUE;
}

static void
apply_selected_text_style (EogCropPlugin *plugin)
{
  EogEditorText text;

  editor_debug ("[Editor][TextFont]",
                "apply style editing=%d selected=%d pending=%d family=%s",
                plugin->text_editing ? 1 : 0,
                plugin->have_text_selected ? 1 : 0,
                plugin->text_style_pending ? 1 : 0,
                plugin->text_font_family);
  remember_text_style (plugin);

  /* While inline editing, only update the editor and owned snapshot. Never
   * mutate the sheet through a shallow find_text view — that frees strings
   * still referenced by text_style_before and crashes on the next commit. */
  if (plugin->text_editing) {
    fill_text_style (plugin, &plugin->text_edit_snapshot);
    apply_text_style_to_editor (plugin);
    if (plugin->text_icon != NULL)
      gtk_widget_queue_draw (plugin->text_icon);
    invalidate_all (plugin);
    editor_debug ("[Editor][TextFont]", "inline editor style updated");
    return;
  }

  if (!plugin->have_text_selected || plugin->sheet == NULL)
    return;

  if (!plugin->text_style_pending) {
    if (!owned_text_from_selection (plugin, &text))
      return;
    eog_editor_text_clear (&plugin->text_style_before);
    eog_editor_text_copy (&plugin->text_style_before, &text);
    eog_editor_text_clear (&text);
    plugin->text_style_pending = TRUE;
    editor_debug ("[Editor][TextFont]", "captured style snapshot for undo");
  }

  if (!owned_text_from_selection (plugin, &text))
    return;
  fill_text_style (plugin, &text);
  editor_debug ("[Editor][TextFont]", "assigning font family to annotation %u", text.id);
  eog_editor_sheet_set_text (plugin->sheet, NULL, &text, FALSE);
  eog_editor_text_clear (&text);
  if (plugin->text_icon != NULL)
    gtk_widget_queue_draw (plugin->text_icon);
  invalidate_all (plugin);
  editor_debug ("[Editor][TextFont]", "style apply completed");
}

static void
commit_text_style (EogCropPlugin *plugin)
{
  if (!plugin->text_style_pending || plugin->sheet == NULL)
    return;
  eog_editor_sheet_record_text (plugin->sheet, &plugin->edit, &plugin->text_style_before);
  eog_editor_text_clear (&plugin->text_style_before);
  plugin->text_style_pending = FALSE;
  remember_text_style (plugin);
}

static void
cancel_text_gesture (EogCropPlugin *plugin)
{
  if (!plugin->text_gesture)
    return;
  if (plugin->text_gesture_kind != EOG_EDITOR_TEXT_DRAW && plugin->sheet != NULL)
    eog_editor_sheet_set_text (plugin->sheet, NULL, &plugin->text_gesture_before, FALSE);
  plugin->text_gesture = FALSE;
  plugin->text_preview_active = FALSE;
  eog_editor_text_clear (&plugin->text_preview);
  release_pointer (plugin);
  invalidate_all (plugin);
}

static void
clear_text_selection (EogCropPlugin *plugin)
{
  if (plugin->text_editing)
    confirm_text_editing (plugin);
  cancel_text_gesture (plugin);
  commit_text_style (plugin);
  plugin->have_text_selected = FALSE;
}

static void
text_preview_from_pointer (EogCropPlugin *plugin, double x, double y)
{
  double box_x, box_y, box_w, box_h;
  gboolean was_active = plugin->text_preview_active;
  double previous_w = plugin->text_preview.width;
  double previous_h = plugin->text_preview.height;

  eog_editor_text_from_corners (plugin->text_press_x, plugin->text_press_y, x, y,
                                &box_x, &box_y, &box_w, &box_h);
  eog_editor_text_clear (&plugin->text_preview);
  eog_editor_text_init (&plugin->text_preview, box_x, box_y, box_w, box_h, "",
                        plugin->text_font_family, plugin->text_font_size,
                        plugin->text_bold, plugin->text_italic, plugin->text_underline,
                        plugin->text_align, plugin->text_color);
  fill_text_style (plugin, &plugin->text_preview);
  plugin->text_preview_active = eog_editor_rect_is_drawable (box_w, box_h);
  plugin->text_status_x = x;
  plugin->text_status_y = y;
  if (!was_active ||
      fabs (previous_w - box_w) >= 32.0 ||
      fabs (previous_h - box_h) >= 32.0) {
    editor_debug ("[Editor][TextPreview]",
                  "bounds x=%.1f y=%.1f w=%.1f h=%.1f active=%d",
                  box_x, box_y, box_w, box_h,
                  plugin->text_preview_active ? 1 : 0);
  }
}

static void
update_text_drag (EogCropPlugin *plugin, double widget_x, double widget_y, gboolean shift)
{
  double x = 0.0;
  double y = 0.0;
  EogEditorText text;

  (void) shift;
  if (!plugin->text_gesture || !pointer_to_image (plugin, widget_x, widget_y, &x, &y))
    return;
  clamp_local (plugin, &x, &y);
  if (plugin->text_gesture_kind == EOG_EDITOR_TEXT_DRAW) {
    text_preview_from_pointer (plugin, x, y);
    refresh_status (plugin);
    invalidate_overlay (plugin);
    return;
  }
  if (plugin->sheet == NULL ||
      !eog_editor_sheet_find_text (plugin->sheet, plugin->selected_text, NULL))
    return;
  memset (&text, 0, sizeof text);
  eog_editor_text_copy (&text, &plugin->text_gesture_before);
  if (plugin->text_gesture_kind == EOG_EDITOR_TEXT_MOVE) {
    eog_editor_text_translate (&text,
                               x - plugin->text_press_x,
                               y - plugin->text_press_y,
                               plugin->edit.original_width,
                               plugin->edit.original_height);
  } else {
    EogEditorText resized;
    memset (&resized, 0, sizeof resized);
    eog_editor_text_resize (&plugin->text_gesture_before,
                            (EogEditorRectHit) plugin->text_gesture_kind,
                            x - plugin->text_press_x,
                            y - plugin->text_press_y,
                            FALSE,
                            plugin->edit.original_width,
                            plugin->edit.original_height,
                            &resized);
    eog_editor_text_clear (&text);
    eog_editor_text_copy (&text, &resized);
    eog_editor_text_clear (&resized);
  }
  eog_editor_sheet_set_text (plugin->sheet, NULL, &text, FALSE);
  eog_editor_text_clear (&text);
  refresh_status (plugin);
  invalidate_overlay (plugin);
}

static void
finish_text_gesture (EogCropPlugin *plugin, GdkEvent *event G_GNUC_UNUSED)
{
  if (!plugin->text_gesture)
    return;
  if (plugin->text_gesture_kind == EOG_EDITOR_TEXT_DRAW) {
    double x = 0.0;
    double y = 0.0;
    if (pointer_to_image (plugin, plugin->last_x, plugin->last_y, &x, &y))
      text_preview_from_pointer (plugin, x, y);
    if (plugin->text_preview_active &&
        eog_editor_rect_is_drawable (plugin->text_preview.width, plugin->text_preview.height)) {
      EogEditorText draft;
      eog_editor_text_copy (&draft, &plugin->text_preview);
      plugin->text_gesture = FALSE;
      plugin->text_preview_active = FALSE;
      release_pointer (plugin);
      begin_text_inline_edit (plugin, &draft, TRUE);
      eog_editor_text_clear (&draft);
      eog_editor_text_clear (&plugin->text_preview);
      refresh_status (plugin);
      invalidate_all (plugin);
      return;
    }
    eog_editor_text_clear (&plugin->text_preview);
  } else if (plugin->sheet != NULL) {
    eog_editor_sheet_record_text (plugin->sheet, &plugin->edit, &plugin->text_gesture_before);
  }
  plugin->text_gesture = FALSE;
  plugin->text_preview_active = FALSE;
  release_pointer (plugin);
  refresh_text_controls (plugin);
  refresh_status (plugin);
  invalidate_all (plugin);
}

static gboolean
nudge_selected_text (EogCropPlugin *plugin, double dx, double dy)
{
  EogEditorText text;

  if (plugin->text_editing || !plugin->have_text_selected || plugin->sheet == NULL)
    return FALSE;
  if (!owned_text_from_selection (plugin, &text))
    return FALSE;
  eog_editor_text_translate (&text, dx, dy, plugin->edit.original_width, plugin->edit.original_height);
  eog_editor_sheet_set_text (plugin->sheet, &plugin->edit, &text, TRUE);
  eog_editor_text_clear (&text);
  refresh_status (plugin);
  invalidate_all (plugin);
  return TRUE;
}

static gboolean
pointer_hits_text (EogCropPlugin *plugin, const EogEditorText *text, double widget_x, double widget_y)
{
  double x = 0.0;
  double y = 0.0;
  if (!pointer_to_image (plugin, widget_x, widget_y, &x, &y))
    return FALSE;
  return eog_editor_text_contains (text, x, y, 0.5);
}

static gboolean
selected_text_handle (EogCropPlugin *plugin, double widget_x, double widget_y, EogEditorRectHit *hit)
{
  EogEditorText text;
  EogCropRect working;
  double lx, ly, lx2, ly2, wx, wy, wx2, wy2;

  if (!plugin->have_text_selected || plugin->text_editing || plugin->sheet == NULL)
    return FALSE;
  if (!eog_editor_sheet_find_text (plugin->sheet, plugin->selected_text, &text))
    return FALSE;
  working = eog_crop_edit_working (&plugin->edit);
  eog_editor_line_to_local (&working, text.x, text.y, &lx, &ly);
  eog_editor_line_to_local (&working, text.x + text.width, text.y + text.height, &lx2, &ly2);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height, lx, ly, &wx, &wy);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height, lx2, ly2, &wx2, &wy2);
  *hit = eog_editor_rect_hit_handle (widget_x, widget_y, wx, wy, wx2 - wx, wy2 - wy,
                                     plugin->geom.viewport_width, plugin->geom.viewport_height);
  return *hit != EOG_EDITOR_RECT_HIT_NONE;
}

static void
begin_text_draw (EogCropPlugin *plugin, GdkEventButton *event, double x, double y)
{
  if (plugin->text_editing)
    confirm_text_editing (plugin);
  clear_line_selection (plugin);
  clear_rect_selection (plugin);
  clear_ellipse_selection (plugin);
  clear_pencil_selection (plugin);
  commit_text_style (plugin);
  plugin->have_text_selected = FALSE;
  plugin->text_gesture = TRUE;
  plugin->text_gesture_kind = EOG_EDITOR_TEXT_DRAW;
  plugin->text_press_x = x;
  plugin->text_press_y = y;
  plugin->text_preview_active = FALSE;
  eog_editor_text_clear (&plugin->text_preview);
  grab_pointer (plugin, (GdkEvent *) event);
}

static void
begin_text_edit (EogCropPlugin *plugin, GdkEventButton *event, const EogEditorText *text, int kind, double x, double y)
{
  if (plugin->text_editing)
    confirm_text_editing (plugin);
  commit_text_style (plugin);
  clear_line_selection (plugin);
  clear_rect_selection (plugin);
  clear_ellipse_selection (plugin);
  clear_pencil_selection (plugin);
  plugin->have_text_selected = TRUE;
  plugin->selected_text = text->id;
  eog_editor_text_clear (&plugin->text_gesture_before);
  eog_editor_text_copy (&plugin->text_gesture_before, text);
  adopt_text_style (plugin, text);
  plugin->text_gesture = TRUE;
  plugin->text_gesture_kind = kind;
  plugin->text_press_x = x;
  plugin->text_press_y = y;
  grab_pointer (plugin, (GdkEvent *) event);
  refresh_text_controls (plugin);
}

static void
paint_text_creation_preview (EogCropPlugin *plugin,
                             cairo_t *cr,
                             const EogCropRect *working,
                             const EogEditorText *text)
{
  double lx, ly, lx2, ly2, wx, wy, wx2, wy2;

  eog_editor_line_to_local (working, text->x, text->y, &lx, &ly);
  eog_editor_line_to_local (working, text->x + text->width, text->y + text->height, &lx2, &ly2);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height, lx, ly, &wx, &wy);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height, lx2, ly2, &wx2, &wy2);

  /* Optional background preview in image space, then a zoom-independent guide. */
  if (text->background_enabled) {
    cairo_save (cr);
    cairo_translate (cr, wx, wy);
    cairo_scale (cr, plugin->geom.zoom > 0.0 ? plugin->geom.zoom : 1.0,
                 plugin->geom.zoom > 0.0 ? plugin->geom.zoom : 1.0);
    eog_editor_text_paint (cr, text, text->x, text->y);
    cairo_restore (cr);
  }

  eog_editor_text_paint_creation_guide (cr, wx, wy, wx2 - wx, wy2 - wy);
}

static void
paint_text_edit_chrome (EogCropPlugin *plugin, cairo_t *cr G_GNUC_UNUSED, const EogCropRect *working G_GNUC_UNUSED)
{
  /* Chrome for the active inline editor is painted on text_edit_underlay so it
   * remains visible above the image overlay and beneath the transparent text
   * widget — including the first empty session of a newly created box. */
  if (!plugin->text_editing)
    return;
  if (plugin->text_edit_underlay != NULL)
    gtk_widget_queue_draw (plugin->text_edit_underlay);
}

static void
paint_text_widget (EogCropPlugin *plugin, cairo_t *cr, const EogCropRect *working, const EogEditorText *text, gboolean handles)
{
  double lx, ly, lx2, ly2, wx, wy, wx2, wy2;
  EogCropHandles marks;
  EogCropHandleMark *points[8];
  int index;
  PangoContext *context;

  /* While editing, foreground glyphs come from GtkTextView; chrome is painted
   * separately so outline/background stay visible without doubled text. */
  if (plugin->text_editing &&
      ((plugin->have_text_selected && text->id == plugin->selected_text) ||
       (plugin->text_edit_is_new && text->id == 0)))
    return;

  eog_editor_line_to_local (working, text->x, text->y, &lx, &ly);
  eog_editor_line_to_local (working, text->x + text->width, text->y + text->height, &lx2, &ly2);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height, lx, ly, &wx, &wy);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height, lx2, ly2, &wx2, &wy2);

  cairo_save (cr);
  cairo_translate (cr, wx, wy);
  {
    double zoom = plugin->geom.zoom > 0.0 ? plugin->geom.zoom : 1.0;
    cairo_scale (cr, zoom, zoom);
    eog_editor_text_paint (cr, text, text->x, text->y);
    context = pango_cairo_create_context (cr);
    if (eog_editor_text_overflows (context, text))
      eog_editor_text_paint_overflow (cr, text, text->x, text->y);
    g_object_unref (context);
  }
  cairo_restore (cr);

  if (!handles || !eog_editor_tool_manipulates (plugin->tools.active) || plugin->text_editing)
    return;
  cairo_save (cr);
  cairo_set_source_rgba (cr, 0.2, 0.45, 0.85, 0.55);
  cairo_set_line_width (cr, 1.0);
  cairo_rectangle (cr, wx + 0.5, wy + 0.5, (wx2 - wx) - 1.0, (wy2 - wy) - 1.0);
  cairo_stroke (cr);
  cairo_restore (cr);
  eog_crop_handles (wx, wy, wx2 - wx, wy2 - wy,
                    plugin->geom.viewport_width, plugin->geom.viewport_height, &marks);
  points[0] = &marks.nw; points[1] = &marks.n; points[2] = &marks.ne; points[3] = &marks.e;
  points[4] = &marks.se; points[5] = &marks.s; points[6] = &marks.sw; points[7] = &marks.w;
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
on_text_icon_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  EogEditorIconColor ink;
  gtk_widget_get_allocation (widget, &allocation);
  resolve_icon_ink (widget, &ink);
  eog_editor_text_icon_paint (cr, allocation.width, allocation.height, &ink, plugin->text_color);
  return TRUE;
}

static void
destroy_text_editor (EogCropPlugin *plugin)
{
  if (plugin->text_editor != NULL || plugin->text_edit_underlay != NULL) {
    GtkWidget *parent = NULL;
    if (plugin->text_editor != NULL)
      parent = gtk_widget_get_parent (plugin->text_editor);
    else if (plugin->text_edit_underlay != NULL)
      parent = gtk_widget_get_parent (plugin->text_edit_underlay);
    if (parent != NULL && plugin->text_editor_position_id != 0)
      g_signal_handler_disconnect (parent, plugin->text_editor_position_id);
    plugin->text_editor_position_id = 0;
    if (plugin->text_edit_underlay != NULL)
      gtk_widget_destroy (plugin->text_edit_underlay);
    if (plugin->text_editor != NULL)
      gtk_widget_destroy (plugin->text_editor);
  }
  plugin->text_edit_underlay = NULL;
  plugin->text_editor = NULL;
  plugin->text_view = NULL;
  plugin->text_buffer = NULL;
}

static gboolean
on_text_edit_underlay_draw (GtkWidget *widget G_GNUC_UNUSED, cairo_t *cr, EogCropPlugin *plugin)
{
  const EogEditorText *text = &plugin->text_edit_snapshot;
  double zoom;
  PangoContext *context;

  if (!plugin->text_editing)
    return FALSE;
  zoom = plugin->geom.zoom > 0.0 ? plugin->geom.zoom : 1.0;
  cairo_save (cr);
  cairo_scale (cr, zoom, zoom);
  eog_editor_text_paint_chrome (cr, text, text->x, text->y);
  context = pango_cairo_create_context (cr);
  if (eog_editor_text_overflows (context, text))
    eog_editor_text_paint_overflow (cr, text, text->x, text->y);
  g_object_unref (context);
  cairo_restore (cr);
  return TRUE;
}

static gboolean
on_text_editor_position (GtkOverlay *overlay G_GNUC_UNUSED,
                         GtkWidget *widget,
                         GdkRectangle *allocation,
                         EogCropPlugin *plugin)
{
  EogCropRect working;
  double lx, ly, lx2, ly2, wx, wy, wx2, wy2;
  const EogEditorText *box = &plugin->text_edit_snapshot;

  if (!plugin->text_editing)
    return FALSE;
  if (widget != plugin->text_editor && widget != plugin->text_edit_underlay)
    return FALSE;
  working = eog_crop_edit_working (&plugin->edit);
  eog_editor_line_to_local (&working, box->x, box->y, &lx, &ly);
  eog_editor_line_to_local (&working, box->x + box->width, box->y + box->height, &lx2, &ly2);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height, lx, ly, &wx, &wy);
  eog_crop_image_to_widget (&plugin->frame, plugin->geom.image_width, plugin->geom.image_height, lx2, ly2, &wx2, &wy2);
  allocation->x = (int) floor (wx);
  allocation->y = (int) floor (wy);
  allocation->width = (int) ceil (wx2 - wx);
  allocation->height = (int) ceil (wy2 - wy);
  if (allocation->width < 24)
    allocation->width = 24;
  if (allocation->height < 24)
    allocation->height = 24;
  return TRUE;
}

static void
position_text_editor (EogCropPlugin *plugin)
{
  if (plugin->text_editor != NULL)
    gtk_widget_queue_resize (plugin->text_editor);
}

static void
apply_editor_host_css (GtkWidget *widget, const char *css, const char *key)
{
  GtkCssProvider *provider;
  GtkCssProvider *previous;
  GtkStyleContext *style;

  if (widget == NULL)
    return;
  provider = gtk_css_provider_new ();
  gtk_css_provider_load_from_data (provider, css, -1, NULL);
  style = gtk_widget_get_style_context (widget);
  previous = g_object_get_data (G_OBJECT (widget), key);
  if (previous != NULL)
    gtk_style_context_remove_provider (style, GTK_STYLE_PROVIDER (previous));
  gtk_style_context_add_provider (style, GTK_STYLE_PROVIDER (provider),
                                  GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_set_data_full (G_OBJECT (widget), key, provider, g_object_unref);
}

static void
force_transparent_background (GtkWidget *widget)
{
  GdkRGBA clear = { 0.0, 0.0, 0.0, 0.0 };
  if (widget == NULL)
    return;
G_GNUC_BEGIN_IGNORE_DEPRECATIONS
  gtk_widget_override_background_color (widget, GTK_STATE_FLAG_NORMAL, &clear);
  gtk_widget_override_background_color (widget, GTK_STATE_FLAG_ACTIVE, &clear);
  gtk_widget_override_background_color (widget, GTK_STATE_FLAG_PRELIGHT, &clear);
  gtk_widget_override_background_color (widget, GTK_STATE_FLAG_FOCUSED, &clear);
G_GNUC_END_IGNORE_DEPRECATIONS
}

static void
apply_text_style_to_editor (EogCropPlugin *plugin)
{
  PangoFontDescription *desc;
  double zoom;
  char *css;
  const char *family;
  const char *host_css =
    "scrolledwindow, scrolledwindow *, scrolledwindow undershoot,"
    " scrolledwindow overshoot, viewport, viewport *, textview, textview *,"
    " textview.view, textview text, textview border {"
    "  background-color: rgba(0,0,0,0);"
    "  background-image: none;"
    "  border: none;"
    "  box-shadow: none;"
    "}";

  if (plugin->text_view == NULL)
    return;
  editor_debug ("[Editor][TextFont]", "updating inline widget font");
  zoom = plugin->geom.zoom > 0.0 ? plugin->geom.zoom : 1.0;
  family = eog_editor_text_resolve_family (plugin->text_font_family);
  desc = pango_font_description_new ();
  pango_font_description_set_family (desc, family);
  pango_font_description_set_absolute_size (desc, plugin->text_font_size * zoom * PANGO_SCALE);
  pango_font_description_set_weight (desc, plugin->text_bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
  pango_font_description_set_style (desc, plugin->text_italic ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL);
  /* GTK 3 still uses override_font for absolute image-pixel sizes at the
   * current zoom. Deprecation alone is unrelated to the font-selector crash. */
G_GNUC_BEGIN_IGNORE_DEPRECATIONS
  gtk_widget_override_font (plugin->text_view, desc);
G_GNUC_END_IGNORE_DEPRECATIONS
  pango_font_description_free (desc);
  gtk_text_view_set_justification (GTK_TEXT_VIEW (plugin->text_view),
                                   plugin->text_align == EOG_EDITOR_TEXT_ALIGN_CENTER ? GTK_JUSTIFY_CENTER :
                                   plugin->text_align == EOG_EDITOR_TEXT_ALIGN_RIGHT ? GTK_JUSTIFY_RIGHT :
                                   GTK_JUSTIFY_LEFT);
  css = g_strdup_printf (
      "textview, textview.view, textview text, textview border {"
      "  background-color: rgba(0,0,0,0);"
      "  background-image: none;"
      "  color: #%06X;"
      "  caret-color: #%06X;"
      "}",
      plugin->text_color & 0xFFFFFFu, plugin->text_color & 0xFFFFFFu);
  apply_editor_host_css (plugin->text_view, css, "editor-text-css");
  g_free (css);
  if (plugin->text_editor != NULL)
    apply_editor_host_css (plugin->text_editor, host_css, "editor-text-host-css");
  {
    GtkWidget *child = plugin->text_editor != NULL
                       ? gtk_bin_get_child (GTK_BIN (plugin->text_editor))
                       : NULL;
    if (child != NULL)
      apply_editor_host_css (child, host_css, "editor-text-host-css");
    force_transparent_background (plugin->text_editor);
    force_transparent_background (child);
    force_transparent_background (plugin->text_view);
  }
  if (plugin->text_edit_underlay != NULL)
    gtk_widget_queue_draw (plugin->text_edit_underlay);
  editor_debug ("[Editor][TextFont]", "inline widget font update completed");
}

static gboolean
on_text_view_key (GtkWidget *widget G_GNUC_UNUSED, GdkEventKey *event, EogCropPlugin *plugin)
{
  GdkModifierType mods = event->state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_MOD1_MASK);
  if (event->keyval == GDK_KEY_Escape) {
    cancel_text_editing (plugin);
    return TRUE;
  }
  if ((event->keyval == GDK_KEY_Return || event->keyval == GDK_KEY_KP_Enter) &&
      (mods & GDK_CONTROL_MASK) != 0) {
    confirm_text_editing (plugin);
    return TRUE;
  }
  return FALSE;
}

static void
sync_text_edit_content (EogCropPlugin *plugin)
{
  GtkTextIter start;
  GtkTextIter end;
  char *content;

  if (!plugin->text_editing || plugin->text_buffer == NULL)
    return;
  gtk_text_buffer_get_bounds (plugin->text_buffer, &start, &end);
  content = gtk_text_buffer_get_text (plugin->text_buffer, &start, &end, FALSE);
  eog_editor_text_set_content (&plugin->text_edit_snapshot, content);
  g_free (content);
  invalidate_overlay (plugin);
}

static void
on_text_buffer_changed (GtkTextBuffer *buffer G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  sync_text_edit_content (plugin);
}

static void
confirm_text_editing (EogCropPlugin *plugin)
{
  GtkTextIter start;
  GtkTextIter end;
  char *content;
  EogEditorText text;
  unsigned id = 0;

  if (!plugin->text_editing)
    return;
  gtk_text_buffer_get_bounds (plugin->text_buffer, &start, &end);
  content = gtk_text_buffer_get_text (plugin->text_buffer, &start, &end, FALSE);
  eog_editor_text_copy (&text, &plugin->text_edit_snapshot);
  eog_editor_text_set_content (&text, content);
  fill_text_style (plugin, &text);
  /* Keep the user-defined box geometry; never auto-resize on confirm. */

  if (plugin->text_edit_is_new) {
    if (eog_editor_text_content_meaningful (content)) {
      if (eog_editor_sheet_add_text (plugin->sheet, &plugin->edit, &text, &id)) {
        plugin->have_text_selected = TRUE;
        plugin->selected_text = id;
        remember_text_style (plugin);
      }
    }
  } else if (plugin->sheet != NULL) {
    if (!eog_editor_text_content_meaningful (content)) {
      eog_editor_sheet_delete_text (plugin->sheet, &plugin->edit, text.id);
      plugin->have_text_selected = FALSE;
    } else if (!eog_editor_text_equal (&text, &plugin->text_edit_before)) {
      eog_editor_sheet_set_text (plugin->sheet, &plugin->edit, &text, TRUE);
      plugin->have_text_selected = TRUE;
      plugin->selected_text = text.id;
      remember_text_style (plugin);
    }
  }

  g_free (content);
  eog_editor_text_clear (&text);
  destroy_text_editor (plugin);
  plugin->text_editing = FALSE;
  plugin->text_edit_is_new = FALSE;
  eog_editor_text_clear (&plugin->text_edit_snapshot);
  eog_editor_text_clear (&plugin->text_edit_before);
  if (plugin->overlay != NULL)
    gtk_widget_grab_focus (plugin->overlay);
  refresh_status (plugin);
  invalidate_all (plugin);
  update_actions (plugin);
}

static void
cancel_text_editing (EogCropPlugin *plugin)
{
  if (!plugin->text_editing)
    return;
  if (!plugin->text_edit_is_new && plugin->sheet != NULL)
    eog_editor_sheet_set_text (plugin->sheet, NULL, &plugin->text_edit_before, FALSE);
  destroy_text_editor (plugin);
  plugin->text_editing = FALSE;
  if (plugin->text_edit_is_new)
    plugin->have_text_selected = FALSE;
  plugin->text_edit_is_new = FALSE;
  eog_editor_text_clear (&plugin->text_edit_snapshot);
  eog_editor_text_clear (&plugin->text_edit_before);
  if (plugin->overlay != NULL)
    gtk_widget_grab_focus (plugin->overlay);
  refresh_status (plugin);
  invalidate_all (plugin);
}

static void
begin_text_inline_edit (EogCropPlugin *plugin, const EogEditorText *text, gboolean is_new)
{
  GtkWidget *host;
  GtkTextBuffer *buffer;

  if (plugin->overlay == NULL || text == NULL)
    return;
  if (plugin->text_editing)
    confirm_text_editing (plugin);

  host = gtk_widget_get_parent (plugin->overlay);
  if (host == NULL || !GTK_IS_OVERLAY (host))
    return;

  eog_editor_text_clear (&plugin->text_edit_snapshot);
  eog_editor_text_clear (&plugin->text_edit_before);
  eog_editor_text_copy (&plugin->text_edit_snapshot, text);
  eog_editor_text_copy (&plugin->text_edit_before, text);
  plugin->text_edit_is_new = is_new;
  plugin->text_editing = TRUE;
  plugin->have_text_selected = !is_new;
  if (!is_new)
    plugin->selected_text = text->id;
  adopt_text_style (plugin, text);

  plugin->text_view = gtk_text_view_new ();
  plugin->text_buffer = gtk_text_view_get_buffer (GTK_TEXT_VIEW (plugin->text_view));
  buffer = plugin->text_buffer;
  gtk_text_view_set_wrap_mode (GTK_TEXT_VIEW (plugin->text_view), GTK_WRAP_WORD_CHAR);
  gtk_text_view_set_accepts_tab (GTK_TEXT_VIEW (plugin->text_view), FALSE);
  gtk_text_view_set_border_window_size (GTK_TEXT_VIEW (plugin->text_view), GTK_TEXT_WINDOW_LEFT, 0);
  gtk_text_view_set_border_window_size (GTK_TEXT_VIEW (plugin->text_view), GTK_TEXT_WINDOW_RIGHT, 0);
  gtk_text_view_set_border_window_size (GTK_TEXT_VIEW (plugin->text_view), GTK_TEXT_WINDOW_TOP, 0);
  gtk_text_view_set_border_window_size (GTK_TEXT_VIEW (plugin->text_view), GTK_TEXT_WINDOW_BOTTOM, 0);
  gtk_text_view_set_left_margin (GTK_TEXT_VIEW (plugin->text_view), 0);
  gtk_text_view_set_right_margin (GTK_TEXT_VIEW (plugin->text_view), 0);
  gtk_text_view_set_top_margin (GTK_TEXT_VIEW (plugin->text_view), 0);
  gtk_text_view_set_bottom_margin (GTK_TEXT_VIEW (plugin->text_view), 0);
  gtk_text_buffer_set_text (buffer, text->content != NULL ? text->content : "", -1);
  g_signal_connect (plugin->text_view, "key-press-event", G_CALLBACK (on_text_view_key), plugin);
  g_signal_connect (buffer, "changed", G_CALLBACK (on_text_buffer_changed), plugin);

  plugin->text_editor = gtk_scrolled_window_new (NULL, NULL);
  gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (plugin->text_editor),
                                  GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (plugin->text_editor), GTK_SHADOW_NONE);
  gtk_container_add (GTK_CONTAINER (plugin->text_editor), plugin->text_view);
  gtk_widget_set_size_request (plugin->text_editor, 24, 24);

  plugin->text_edit_underlay = gtk_drawing_area_new ();
  gtk_widget_set_size_request (plugin->text_edit_underlay, 24, 24);
  gtk_widget_set_sensitive (plugin->text_edit_underlay, FALSE);
  g_signal_connect (plugin->text_edit_underlay, "draw",
                    G_CALLBACK (on_text_edit_underlay_draw), plugin);

  apply_text_style_to_editor (plugin);

  plugin->text_editor_position_id =
    g_signal_connect (host, "get-child-position", G_CALLBACK (on_text_editor_position), plugin);
  /* Underlay first so the transparent text widget stacks above the chrome. */
  gtk_overlay_add_overlay (GTK_OVERLAY (host), plugin->text_edit_underlay);
  gtk_overlay_set_overlay_pass_through (GTK_OVERLAY (host), plugin->text_edit_underlay, TRUE);
  gtk_overlay_add_overlay (GTK_OVERLAY (host), plugin->text_editor);
  gtk_overlay_set_overlay_pass_through (GTK_OVERLAY (host), plugin->text_editor, FALSE);
  gtk_widget_show (plugin->text_edit_underlay);
  gtk_widget_show_all (plugin->text_editor);
  apply_text_style_to_editor (plugin);
  editor_debug ("[Editor][TextEdit]",
                "begin inline is_new=%d bg_enabled=%d bg=#%06X underlay=%d editor=%d empty=%d",
                is_new ? 1 : 0,
                plugin->text_edit_snapshot.background_enabled ? 1 : 0,
                plugin->text_edit_snapshot.background_color & 0xFFFFFFu,
                plugin->text_edit_underlay != NULL ? 1 : 0,
                plugin->text_editor != NULL ? 1 : 0,
                plugin->text_edit_snapshot.content == NULL ||
                plugin->text_edit_snapshot.content[0] == '\0' ? 1 : 0);
  gtk_widget_grab_focus (plugin->text_view);
  position_text_editor (plugin);
  if (plugin->text_edit_underlay != NULL)
    gtk_widget_queue_resize (plugin->text_edit_underlay);
  refresh_status (plugin);
  invalidate_all (plugin);
}

static void
apply_text_role_color (EogCropPlugin *plugin, int role, guint32 color, gboolean enable)
{
  if (role == EOG_EDITOR_TEXT_ROLE_OUTLINE) {
    plugin->text_outline_color = color & 0xFFFFFFu;
    plugin->text_outline_enabled = enable;
  } else if (role == EOG_EDITOR_TEXT_ROLE_BACKGROUND) {
    plugin->text_background_color = color & 0xFFFFFFu;
    plugin->text_background_enabled = enable;
  } else {
    plugin->text_color = color & 0xFFFFFFu;
  }
  if (enable)
    eog_editor_prefs_push_recent (color & 0xFFFFFFu);
  apply_selected_text_style (plugin);
  refresh_text_controls (plugin);
  eog_editor_color_palettes_refresh_all_recents ();
}

static void
on_text_toggle_style (GtkToggleButton *button, EogCropPlugin *plugin)
{
  if (plugin->updating_text)
    return;
  if (button == GTK_TOGGLE_BUTTON (plugin->text_bold_button))
    plugin->text_bold = gtk_toggle_button_get_active (button);
  else if (button == GTK_TOGGLE_BUTTON (plugin->text_italic_button))
    plugin->text_italic = gtk_toggle_button_get_active (button);
  else if (button == GTK_TOGGLE_BUTTON (plugin->text_underline_button))
    plugin->text_underline = gtk_toggle_button_get_active (button);
  apply_selected_text_style (plugin);
}

static void
on_text_align_toggled (GtkToggleButton *button, EogCropPlugin *plugin)
{
  int index;
  if (plugin->updating_text || !gtk_toggle_button_get_active (button))
    return;
  for (index = 0; index < 3; index++) {
    if (button == GTK_TOGGLE_BUTTON (plugin->text_align_buttons[index])) {
      plugin->text_align = index;
      break;
    }
  }
  apply_selected_text_style (plugin);
  refresh_text_controls (plugin);
}

static void
on_text_spin_changed (GtkSpinButton *spin, EogCropPlugin *plugin)
{
  int value;
  if (plugin->updating_text)
    return;
  value = gtk_spin_button_get_value_as_int (spin);
  if (spin == GTK_SPIN_BUTTON (plugin->text_size_spin))
    plugin->text_font_size = value;
  else if (spin == GTK_SPIN_BUTTON (plugin->text_outline_width_spin))
    plugin->text_outline_width = value;
  apply_selected_text_style (plugin);
  refresh_text_controls (plugin);
}

static void
on_text_outline_width_preset (GtkButton *button, EogCropPlugin *plugin)
{
  int width = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-width"));
  if (plugin->text_outline_width_spin != NULL)
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->text_outline_width_spin), width);
}

static gboolean
on_text_outline_width_preset_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  int width = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-width"));
  gboolean selected = plugin->text_outline_enabled && width == plugin->text_outline_width;
  guint32 color = plugin->text_outline_color;
  double y;

  gtk_widget_get_allocation (widget, &allocation);
  y = allocation.height * 0.5;
  if (selected) {
    cairo_rectangle (cr, 0.5, 0.5, allocation.width - 1.0, allocation.height - 1.0);
    cairo_set_source_rgba (cr, 0.2, 0.45, 0.85, 0.25);
    cairo_fill (cr);
  }
  cairo_set_source_rgba (cr,
                         ((color >> 16) & 255) / 255.0,
                         ((color >> 8) & 255) / 255.0,
                         (color & 255) / 255.0,
                         plugin->text_outline_enabled ? 1.0 : 0.35);
  cairo_set_line_width (cr, MAX (1.0, width * 0.75));
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  cairo_move_to (cr, 5.0, y);
  cairo_line_to (cr, allocation.width - 5.0, y);
  cairo_stroke (cr);
  return TRUE;
}

static void
on_text_font_changed (GtkComboBox *combo, EogCropPlugin *plugin)
{
  gchar *family;
  int active;

  if (plugin->updating_text)
    return;
  active = gtk_combo_box_get_active (combo);
  editor_debug ("[Editor][TextFont]",
                "combo changed active=%d editing=%d selected=%d",
                active,
                plugin->text_editing ? 1 : 0,
                plugin->have_text_selected ? 1 : 0);
  if (active < 0)
    return;
  family = gtk_combo_box_text_get_active_text (GTK_COMBO_BOX_TEXT (combo));
  if (family == NULL || family[0] == '\0') {
    g_free (family);
    return;
  }
  if (g_ascii_strcasecmp (plugin->text_font_family, family) == 0) {
    g_free (family);
    return;
  }
  g_strlcpy (plugin->text_font_family, family, sizeof plugin->text_font_family);
  g_free (family);
  apply_selected_text_style (plugin);
}

static gboolean
on_text_align_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  GtkAllocation allocation;
  int align = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-align"));
  EogEditorIconColor ink;
  resolve_icon_ink (widget, &ink);
  gtk_widget_get_allocation (widget, &allocation);
  eog_editor_align_icon_paint (cr, allocation.width, allocation.height, align, &ink,
                               plugin->text_align == align);
  return TRUE;
}


static void
refresh_text_controls (EogCropPlugin *plugin)
{
  int index;

  if (plugin->text_popover == NULL)
    return;
  plugin->updating_text = TRUE;
  if (plugin->text_size_spin != NULL)
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->text_size_spin), plugin->text_font_size);
  if (plugin->text_outline_width_spin != NULL) {
    gtk_spin_button_set_value (GTK_SPIN_BUTTON (plugin->text_outline_width_spin),
                               plugin->text_outline_width);
    gtk_widget_set_sensitive (plugin->text_outline_width_spin, plugin->text_outline_enabled);
  }
  for (index = 0; index < 4; index++) {
    if (plugin->text_outline_width_presets[index] != NULL) {
      gtk_widget_set_sensitive (plugin->text_outline_width_presets[index],
                                plugin->text_outline_enabled);
      gtk_widget_queue_draw (plugin->text_outline_width_presets[index]);
    }
  }
  if (plugin->text_bold_button != NULL)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->text_bold_button), plugin->text_bold);
  if (plugin->text_italic_button != NULL)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->text_italic_button), plugin->text_italic);
  if (plugin->text_underline_button != NULL)
    gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->text_underline_button), plugin->text_underline);
  for (index = 0; index < 3; index++) {
    if (plugin->text_align_buttons[index] != NULL) {
      gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->text_align_buttons[index]),
                                    plugin->text_align == index);
      gtk_widget_queue_draw (plugin->text_align_buttons[index]);
    }
  }
  if (plugin->text_font_combo != NULL) {
    GtkTreeModel *model = gtk_combo_box_get_model (GTK_COMBO_BOX (plugin->text_font_combo));
    GtkTreeIter iter;
    gboolean valid = model != NULL && gtk_tree_model_get_iter_first (model, &iter);
    int active = 0;
    int row = 0;
    int current = gtk_combo_box_get_active (GTK_COMBO_BOX (plugin->text_font_combo));
    while (valid) {
      gchar *name = NULL;
      gtk_tree_model_get (model, &iter, 0, &name, -1);
      if (name != NULL && g_ascii_strcasecmp (name, plugin->text_font_family) == 0)
        active = row;
      g_free (name);
      row++;
      valid = gtk_tree_model_iter_next (model, &iter);
    }
    if (current != active)
      gtk_combo_box_set_active (GTK_COMBO_BOX (plugin->text_font_combo), active);
  }
  if (plugin->text_fg_colors.box != NULL)
    eog_editor_color_palette_refresh (&plugin->text_fg_colors, plugin->text_color, TRUE, TRUE);
  if (plugin->text_outline_colors.box != NULL)
    eog_editor_color_palette_refresh (&plugin->text_outline_colors, plugin->text_outline_color,
                                      plugin->text_outline_enabled, TRUE);
  if (plugin->text_background_colors.box != NULL)
    eog_editor_color_palette_refresh (&plugin->text_background_colors, plugin->text_background_color,
                                      plugin->text_background_enabled, TRUE);
  if (plugin->text_icon != NULL)
    gtk_widget_queue_draw (plugin->text_icon);
  plugin->updating_text = FALSE;
}



static void
populate_font_combo (GtkComboBoxText *combo)
{
  PangoFontMap *map = pango_cairo_font_map_get_default ();
  PangoFontFamily **families = NULL;
  int count = 0;
  int index;
  char **names;
  pango_font_map_list_families (map, &families, &count);
  names = g_new0 (char *, count + 1);
  for (index = 0; index < count; index++)
    names[index] = g_strdup (pango_font_family_get_name (families[index]));
  g_free (families);
  for (index = 0; index < count; index++) {
    int best = index;
    int scan;
    for (scan = index + 1; scan < count; scan++) {
      if (g_ascii_strcasecmp (names[scan], names[best]) < 0)
        best = scan;
    }
    if (best != index) {
      char *swap = names[index];
      names[index] = names[best];
      names[best] = swap;
    }
  }
  for (index = 0; index < count; index++)
    gtk_combo_box_text_append_text (combo, names[index]);
  g_strfreev (names);
}

static GtkWidget *
make_text_style_button (EogCropPlugin *plugin, const char *markup, const char *tooltip)
{
  GtkWidget *button = gtk_toggle_button_new ();
  GtkWidget *label = gtk_label_new (NULL);
  gtk_label_set_markup (GTK_LABEL (label), markup);
  gtk_container_add (GTK_CONTAINER (button), label);
  gtk_widget_set_size_request (button, 30, 30);
  gtk_widget_set_tooltip_text (button, tooltip);
  atk_object_set_name (gtk_widget_get_accessible (button), tooltip);
  g_signal_connect (button, "toggled", G_CALLBACK (on_text_toggle_style), plugin);
  return button;
}

typedef struct {
  EogCropPlugin *plugin;
  EogEditorColorTarget target;
  int role;
} TextPaletteCtx;

static void
on_text_palette_color (gpointer user_data, guint32 color, gboolean enable)
{
  TextPaletteCtx *ctx = user_data;
  apply_text_role_color (ctx->plugin, ctx->role, color, enable);
}

static void
on_text_palette_eyedropper (gpointer user_data)
{
  TextPaletteCtx *ctx = user_data;
  request_eyedropper (ctx->plugin, ctx->target);
}

static void
build_text_popover (EogCropPlugin *plugin)
{
  GtkWidget *box;
  GtkWidget *font_row;
  GtkWidget *controls;
  GtkWidget *styles;
  GtkWidget *aligns;
  GtkWidget *outline_inner;
  GtkWidget *background_inner;
  GtkWidget *widths;
  int index;
  static const int outline_widths[] = { 1, 2, 4, 8 };
  static const char *align_tips[] = { "Align left", "Align center", "Align right" };

  plugin->text_popover = gtk_popover_new (plugin->text_tool_button);
  gtk_popover_set_position (GTK_POPOVER (plugin->text_popover), GTK_POS_RIGHT);
  box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
  gtk_widget_set_size_request (box, 440, -1);
  gtk_widget_set_margin_start (box, 10);
  gtk_widget_set_margin_end (box, 10);
  gtk_widget_set_margin_top (box, 10);
  gtk_widget_set_margin_bottom (box, 10);
  gtk_container_add (GTK_CONTAINER (plugin->text_popover), box);

  font_row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  plugin->text_font_combo = gtk_combo_box_text_new ();
  populate_font_combo (GTK_COMBO_BOX_TEXT (plugin->text_font_combo));
  gtk_widget_set_tooltip_text (plugin->text_font_combo, _("Font family"));
  atk_object_set_name (gtk_widget_get_accessible (plugin->text_font_combo), _("Font family"));
  gtk_widget_set_hexpand (plugin->text_font_combo, TRUE);
  gtk_widget_set_halign (plugin->text_font_combo, GTK_ALIGN_FILL);
  {
    GtkWidget *entry = gtk_bin_get_child (GTK_BIN (plugin->text_font_combo));
    if (GTK_IS_ENTRY (entry)) {
      gtk_entry_set_width_chars (GTK_ENTRY (entry), 18);
      gtk_entry_set_max_width_chars (GTK_ENTRY (entry), 24);
    }
  }
  g_signal_connect (plugin->text_font_combo, "changed", G_CALLBACK (on_text_font_changed), plugin);
  gtk_box_pack_start (GTK_BOX (font_row), plugin->text_font_combo, TRUE, TRUE, 0);
  gtk_box_pack_start (GTK_BOX (box), font_row, FALSE, FALSE, 0);

  controls = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  plugin->text_size_spin = gtk_spin_button_new_with_range (1, 512, 1);
  gtk_entry_set_width_chars (GTK_ENTRY (plugin->text_size_spin), 4);
  gtk_widget_set_hexpand (plugin->text_size_spin, TRUE);
  gtk_widget_set_tooltip_text (plugin->text_size_spin, _("Font size (px)"));
  atk_object_set_name (gtk_widget_get_accessible (plugin->text_size_spin), _("Font size"));
  g_signal_connect (plugin->text_size_spin, "value-changed", G_CALLBACK (on_text_spin_changed), plugin);
  gtk_box_pack_start (GTK_BOX (controls), plugin->text_size_spin, TRUE, TRUE, 0);

  styles = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
  plugin->text_bold_button = make_text_style_button (plugin, "<b>B</b>", _("Bold"));
  plugin->text_italic_button = make_text_style_button (plugin, "<i>I</i>", _("Italic"));
  plugin->text_underline_button = make_text_style_button (plugin, "<u>U</u>", _("Underline"));
  gtk_box_pack_start (GTK_BOX (styles), plugin->text_bold_button, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (styles), plugin->text_italic_button, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (styles), plugin->text_underline_button, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (controls), styles, FALSE, FALSE, 0);

  aligns = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 2);
  for (index = 0; index < 3; index++) {
    GtkWidget *area = gtk_drawing_area_new ();
    GtkWidget *button;
    if (index == 0)
      button = gtk_radio_button_new (NULL);
    else
      button = gtk_radio_button_new_from_widget (GTK_RADIO_BUTTON (plugin->text_align_buttons[0]));
    gtk_toggle_button_set_mode (GTK_TOGGLE_BUTTON (button), FALSE);
    gtk_widget_set_size_request (button, 30, 30);
    gtk_widget_set_size_request (area, 22, 22);
    g_object_set_data (G_OBJECT (area), "editor-align", GINT_TO_POINTER (index));
    g_object_set_data (G_OBJECT (button), "editor-align", GINT_TO_POINTER (index));
    g_signal_connect (area, "draw", G_CALLBACK (on_text_align_draw), plugin);
    g_signal_connect (button, "toggled", G_CALLBACK (on_text_align_toggled), plugin);
    gtk_widget_set_tooltip_text (button, _(align_tips[index]));
    atk_object_set_name (gtk_widget_get_accessible (button), _(align_tips[index]));
    gtk_container_add (GTK_CONTAINER (button), area);
    plugin->text_align_buttons[index] = button;
    gtk_box_pack_start (GTK_BOX (aligns), button, FALSE, FALSE, 0);
  }
  gtk_box_pack_start (GTK_BOX (controls), aligns, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), controls, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (box), gtk_separator_new (GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 0);

  {
    TextPaletteCtx *fg_ctx = g_new0 (TextPaletteCtx, 1);
    fg_ctx->plugin = plugin;
    fg_ctx->target = EOG_EDITOR_COLOR_TARGET_TEXT_FG;
    fg_ctx->role = EOG_EDITOR_TEXT_ROLE_FG;
    eog_editor_color_palette_init (&plugin->text_fg_colors, FALSE,
                                   on_text_palette_color, on_text_palette_eyedropper, fg_ctx);
    g_object_set_data_full (G_OBJECT (plugin->text_fg_colors.box), "editor-text-ctx", fg_ctx, g_free);
    plugin->text_fg_add = plugin->text_fg_colors.add;
    gtk_box_pack_start (GTK_BOX (box), plugin->text_fg_colors.box, FALSE, FALSE, 0);
  }

  plugin->text_outline_expander = gtk_expander_new (_("Outline"));
  outline_inner = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
  {
    TextPaletteCtx *outline_ctx = g_new0 (TextPaletteCtx, 1);
    outline_ctx->plugin = plugin;
    outline_ctx->target = EOG_EDITOR_COLOR_TARGET_TEXT_OUTLINE;
    outline_ctx->role = EOG_EDITOR_TEXT_ROLE_OUTLINE;
    eog_editor_color_palette_init (&plugin->text_outline_colors, TRUE,
                                   on_text_palette_color, on_text_palette_eyedropper, outline_ctx);
    g_object_set_data_full (G_OBJECT (plugin->text_outline_colors.box), "editor-text-outline-ctx",
                            outline_ctx, g_free);
    plugin->text_outline_none = plugin->text_outline_colors.none;
    plugin->text_outline_add = plugin->text_outline_colors.add;
    gtk_box_pack_start (GTK_BOX (outline_inner), plugin->text_outline_colors.box, FALSE, FALSE, 0);
  }
  widths = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  for (index = 0; index < 4; index++) {
    GtkWidget *button = gtk_button_new ();
    GtkWidget *area = gtk_drawing_area_new ();
    char *tip;
    gtk_widget_set_size_request (area, 36, 22);
    g_object_set_data (G_OBJECT (area), "editor-width", GINT_TO_POINTER (outline_widths[index]));
    g_object_set_data (G_OBJECT (button), "editor-width", GINT_TO_POINTER (outline_widths[index]));
    g_signal_connect (area, "draw", G_CALLBACK (on_text_outline_width_preset_draw), plugin);
    g_signal_connect (button, "clicked", G_CALLBACK (on_text_outline_width_preset), plugin);
    tip = g_strdup_printf (_("%d px"), outline_widths[index]);
    gtk_widget_set_tooltip_text (button, tip);
    g_free (tip);
    gtk_container_add (GTK_CONTAINER (button), area);
    plugin->text_outline_width_presets[index] = button;
    gtk_box_pack_start (GTK_BOX (widths), button, FALSE, FALSE, 0);
  }
  plugin->text_outline_width_spin = gtk_spin_button_new_with_range (1, 32, 1);
  gtk_entry_set_width_chars (GTK_ENTRY (plugin->text_outline_width_spin), 3);
  gtk_widget_set_tooltip_text (plugin->text_outline_width_spin, _("Outline width (px)"));
  g_signal_connect (plugin->text_outline_width_spin, "value-changed",
                    G_CALLBACK (on_text_spin_changed), plugin);
  gtk_box_pack_start (GTK_BOX (widths), plugin->text_outline_width_spin, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (outline_inner), widths, FALSE, FALSE, 0);
  gtk_container_add (GTK_CONTAINER (plugin->text_outline_expander), outline_inner);
  gtk_box_pack_start (GTK_BOX (box), plugin->text_outline_expander, FALSE, FALSE, 0);

  plugin->text_background_expander = gtk_expander_new (_("Background"));
  {
    TextPaletteCtx *bg_ctx = g_new0 (TextPaletteCtx, 1);
    bg_ctx->plugin = plugin;
    bg_ctx->target = EOG_EDITOR_COLOR_TARGET_TEXT_BACKGROUND;
    bg_ctx->role = EOG_EDITOR_TEXT_ROLE_BACKGROUND;
    eog_editor_color_palette_init (&plugin->text_background_colors, TRUE,
                                   on_text_palette_color, on_text_palette_eyedropper, bg_ctx);
    g_object_set_data_full (G_OBJECT (plugin->text_background_colors.box), "editor-text-bg-ctx",
                            bg_ctx, g_free);
    plugin->text_background_none = plugin->text_background_colors.none;
    plugin->text_background_add = plugin->text_background_colors.add;
    background_inner = plugin->text_background_colors.box;
  }
  gtk_container_add (GTK_CONTAINER (plugin->text_background_expander), background_inner);
  gtk_box_pack_start (GTK_BOX (box), plugin->text_background_expander, FALSE, FALSE, 0);

  gtk_widget_show_all (box);
  refresh_text_controls (plugin);
  g_signal_connect (plugin->text_popover, "closed", G_CALLBACK (on_popover_closed), plugin);
}
