#include "eog-editor-color-ui.h"

#include "eog-editor-icons.h"
#include "eog-editor-prefs.h"

#include <atk/atk.h>
#include <string.h>

typedef struct {
  EogEditorColorPicked on_color;
  EogEditorEyedropperRequested on_eyedropper;
  gpointer user_data;
  EogEditorColorPalette *palette;
  gboolean is_none;
  guint32 color;
  gboolean color_from_widget;
  gboolean empty_slot;
} ColorUiData;

/* Weak registry of live palettes so a confirmed color refreshes every row. */
static GPtrArray *live_palettes;

static void
color_ui_data_free (gpointer data, GClosure *closure G_GNUC_UNUSED)
{
  g_free (data);
}

static ColorUiData *
color_ui_data_new (EogEditorColorPalette *palette,
                   EogEditorColorPicked on_color,
                   EogEditorEyedropperRequested on_eyedropper,
                   gpointer user_data,
                   gboolean is_none,
                   guint32 color,
                   gboolean color_from_widget,
                   gboolean empty_slot)
{
  ColorUiData *data = g_new0 (ColorUiData, 1);
  data->palette = palette;
  data->on_color = on_color;
  data->on_eyedropper = on_eyedropper;
  data->user_data = user_data;
  data->is_none = is_none;
  data->color = color;
  data->color_from_widget = color_from_widget;
  data->empty_slot = empty_slot;
  return data;
}

static guint32
widget_color (GtkWidget *widget, ColorUiData *data)
{
  if (data->color_from_widget && widget != NULL)
    return (guint32) GPOINTER_TO_UINT (g_object_get_data (G_OBJECT (widget), "editor-color"));
  return data->color;
}

static void
register_palette (EogEditorColorPalette *palette)
{
  guint index;
  if (live_palettes == NULL)
    live_palettes = g_ptr_array_new ();
  for (index = 0; index < live_palettes->len; index++) {
    if (live_palettes->pdata[index] == palette)
      return;
  }
  g_ptr_array_add (live_palettes, palette);
}

static void
unregister_palette (gpointer data, GObject *object G_GNUC_UNUSED)
{
  EogEditorColorPalette *palette = data;
  if (live_palettes == NULL)
    return;
  g_ptr_array_remove (live_palettes, palette);
}

void
eog_editor_color_palettes_refresh_all_recents (void)
{
  guint index;
  if (live_palettes == NULL)
    return;
  if (g_getenv ("EOG_EDITOR_DEBUG") != NULL &&
      g_strcmp0 (g_getenv ("EOG_EDITOR_DEBUG"), "0") != 0) {
    g_printerr ("[Editor][Palette] refresh_all_recents instances=%u\n",
                live_palettes->len);
  }
  for (index = 0; index < live_palettes->len; index++)
    eog_editor_color_palette_refresh_recents (live_palettes->pdata[index]);
}

gboolean
eog_editor_color_swatch_draw (GtkWidget *widget,
                             cairo_t *cr,
                             guint32 color,
                             gboolean selected,
                             gboolean is_none)
{
  GtkAllocation allocation;
  gboolean empty = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-empty")) != 0;

  gtk_widget_get_allocation (widget, &allocation);
  if (is_none) {
    eog_editor_none_swatch_paint (cr, allocation.width, allocation.height, selected);
    return TRUE;
  }
  if (empty) {
    cairo_set_source_rgba (cr, 0.5, 0.5, 0.5, 0.18);
    cairo_arc (cr,
               allocation.width * 0.5,
               allocation.height * 0.5,
               MIN (allocation.width, allocation.height) * 0.5 - 1.5,
               0,
               G_PI * 2);
    cairo_set_line_width (cr, 1.0);
    cairo_stroke (cr);
    return TRUE;
  }
  {
    double luminance;
    cairo_set_source_rgba (cr,
                           ((color >> 16) & 255) / 255.0,
                           ((color >> 8) & 255) / 255.0,
                           (color & 255) / 255.0,
                           1.0);
    cairo_arc (cr,
               allocation.width * 0.5,
               allocation.height * 0.5,
               MIN (allocation.width, allocation.height) * 0.5 - 1.0,
               0,
               G_PI * 2);
    cairo_fill_preserve (cr);
    luminance = 0.2126 * ((color >> 16) & 255) / 255.0 +
                0.7152 * ((color >> 8) & 255) / 255.0 +
                0.0722 * (color & 255) / 255.0;
    cairo_set_source_rgba (cr,
                           luminance > 0.7 ? 0 : 1,
                           luminance > 0.7 ? 0 : 1,
                           luminance > 0.7 ? 0 : 1,
                           selected ? 0.95 : 0.35);
    cairo_set_line_width (cr, selected ? 2.0 : 1.0);
    cairo_stroke (cr);
  }
  return TRUE;
}

static gboolean
on_swatch_draw (GtkWidget *widget, cairo_t *cr, gpointer user_data)
{
  ColorUiData *data = user_data;
  guint32 color = widget_color (widget, data);
  gboolean selected;
  gboolean empty = GPOINTER_TO_INT (g_object_get_data (G_OBJECT (widget), "editor-empty")) != 0;

  if (data->is_none)
    selected = data->palette != NULL && !data->palette->enabled;
  else if (empty)
    selected = FALSE;
  else
    selected = data->palette != NULL && data->palette->enabled &&
               color == (data->palette->current_color & 0xFFFFFFu);
  return eog_editor_color_swatch_draw (widget, cr, color, selected, data->is_none);
}

static void
on_swatch_clicked (GtkButton *button, gpointer user_data)
{
  ColorUiData *data = user_data;
  guint32 color;

  if (data->on_color == NULL)
    return;
  if (GPOINTER_TO_INT (g_object_get_data (G_OBJECT (button), "editor-empty")) != 0)
    return;
  if (data->is_none) {
    data->on_color (data->user_data,
                    data->palette != NULL ? data->palette->current_color : 0,
                    FALSE);
    return;
  }
  color = widget_color (GTK_WIDGET (button), data);
  data->on_color (data->user_data, color, TRUE);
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
resolve_eyedropper_ink (GtkWidget *widget, EogEditorIconColor *ink)
{
  EogEditorIconColor background;

  ink->red = 0.15;
  ink->green = 0.15;
  ink->blue = 0.15;
  ink->alpha = 1.0;
  style_rgba (widget, "color", ink);
  if (style_rgba (widget, "background-color", &background))
    eog_editor_icon_foreground (ink, &background);
  else
    eog_editor_icon_foreground (ink, NULL);
}

static gboolean
on_eyedropper_draw (GtkWidget *widget, cairo_t *cr, gpointer user_data G_GNUC_UNUSED)
{
  GtkAllocation allocation;
  EogEditorIconColor ink;

  gtk_widget_get_allocation (widget, &allocation);
  resolve_eyedropper_ink (widget, &ink);
  if (g_getenv ("EOG_EDITOR_DEBUG") != NULL &&
      g_strcmp0 (g_getenv ("EOG_EDITOR_DEBUG"), "0") != 0) {
    static gboolean logged;
    if (!logged) {
      g_printerr ("[Editor][EyedropperIcon] draw %dx%d visible=%d mapped=%d ink=%.2f,%.2f,%.2f,%.2f\n",
                  allocation.width, allocation.height,
                  gtk_widget_get_visible (widget) ? 1 : 0,
                  gtk_widget_get_mapped (widget) ? 1 : 0,
                  ink.red, ink.green, ink.blue, ink.alpha);
      logged = TRUE;
    }
  }
  eog_editor_eyedropper_icon_paint_colored (cr, allocation.width, allocation.height, &ink, FALSE);
  return TRUE;
}

static void
on_eyedropper_clicked (GtkButton *button G_GNUC_UNUSED, gpointer user_data)
{
  ColorUiData *data = user_data;
  if (data->on_eyedropper != NULL)
    data->on_eyedropper (data->user_data);
}

static void
on_custom_clicked (GtkButton *button, gpointer user_data)
{
  ColorUiData *data = user_data;
  GtkWidget *dialog;
  GdkRGBA rgba;
  guint32 current;
  gint response;

  if (data->on_color == NULL)
    return;
  current = data->palette != NULL ? data->palette->current_color : data->color;
  dialog = gtk_color_chooser_dialog_new ("Custom color",
                                         GTK_WINDOW (gtk_widget_get_toplevel (GTK_WIDGET (button))));
  gtk_color_chooser_set_use_alpha (GTK_COLOR_CHOOSER (dialog), FALSE);
  rgba.red = ((current >> 16) & 255) / 255.0;
  rgba.green = ((current >> 8) & 255) / 255.0;
  rgba.blue = (current & 255) / 255.0;
  rgba.alpha = 1.0;
  gtk_color_chooser_set_rgba (GTK_COLOR_CHOOSER (dialog), &rgba);
  response = gtk_dialog_run (GTK_DIALOG (dialog));
  if (response == GTK_RESPONSE_OK) {
    guint32 color;
    gtk_color_chooser_get_rgba (GTK_COLOR_CHOOSER (dialog), &rgba);
    color = ((guint32) (CLAMP (rgba.red, 0.0, 1.0) * 255.0 + 0.5) << 16) |
            ((guint32) (CLAMP (rgba.green, 0.0, 1.0) * 255.0 + 0.5) << 8) |
            ((guint32) (CLAMP (rgba.blue, 0.0, 1.0) * 255.0 + 0.5));
    data->on_color (data->user_data, color, TRUE);
  }
  gtk_widget_destroy (dialog);
}

static GtkWidget *
make_swatch_button (EogEditorColorPalette *palette,
                    EogEditorColorPicked on_color,
                    EogEditorEyedropperRequested on_eyedropper,
                    gpointer user_data,
                    gboolean is_none,
                    guint32 color,
                    gboolean color_from_widget,
                    gboolean empty_slot,
                    const char *tooltip)
{
  GtkWidget *button = gtk_button_new ();
  GtkWidget *area = gtk_drawing_area_new ();
  ColorUiData *draw_data;
  ColorUiData *click_data;

  gtk_widget_set_size_request (button, 28, 28);
  gtk_widget_set_size_request (area, 22, 22);
  gtk_button_set_relief (GTK_BUTTON (button), GTK_RELIEF_NONE);
  if (tooltip != NULL)
    gtk_widget_set_tooltip_text (button, tooltip);
  if (is_none)
    atk_object_set_name (gtk_widget_get_accessible (button), "None");
  draw_data = color_ui_data_new (palette, on_color, on_eyedropper, user_data,
                                 is_none, color, color_from_widget, empty_slot);
  click_data = color_ui_data_new (palette, on_color, on_eyedropper, user_data,
                                  is_none, color, color_from_widget, empty_slot);
  g_signal_connect_data (area, "draw", G_CALLBACK (on_swatch_draw), draw_data,
                         color_ui_data_free, 0);
  g_signal_connect_data (button, "clicked", G_CALLBACK (on_swatch_clicked), click_data,
                         color_ui_data_free, 0);
  g_object_set_data (G_OBJECT (button), "editor-color", GUINT_TO_POINTER (color));
  g_object_set_data (G_OBJECT (area), "editor-color", GUINT_TO_POINTER (color));
  g_object_set_data (G_OBJECT (button), "editor-none", GINT_TO_POINTER (is_none ? 1 : 0));
  g_object_set_data (G_OBJECT (area), "editor-none", GINT_TO_POINTER (is_none ? 1 : 0));
  g_object_set_data (G_OBJECT (button), "editor-empty", GINT_TO_POINTER (empty_slot ? 1 : 0));
  g_object_set_data (G_OBJECT (area), "editor-empty", GINT_TO_POINTER (empty_slot ? 1 : 0));
  gtk_widget_set_sensitive (button, !empty_slot || is_none);
  gtk_container_add (GTK_CONTAINER (button), area);
  gtk_widget_show_all (button);
  return button;
}

void
eog_editor_color_palette_init (EogEditorColorPalette *palette,
                              gboolean allow_none,
                              EogEditorColorPicked on_color,
                              EogEditorEyedropperRequested on_eyedropper,
                              gpointer user_data)
{
  GtkWidget *colors;
  GtkWidget *recent_row;
  const EogEditorSwatch *swatches;
  int count = 0;
  int index;

  memset (palette, 0, sizeof *palette);
  palette->allow_none = allow_none;
  palette->none_sensitive = TRUE;
  palette->enabled = TRUE;
  palette->box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);

  /* Row 1: optional None + eight predefined swatches. */
  colors = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  if (allow_none) {
    palette->none = make_swatch_button (palette, on_color, on_eyedropper, user_data,
                                        TRUE, 0, FALSE, FALSE, "None");
    gtk_box_pack_start (GTK_BOX (colors), palette->none, FALSE, FALSE, 0);
  }
  swatches = eog_editor_palette (&count);
  for (index = 0; index < count && index < 8; index++) {
    palette->palette[index] = make_swatch_button (palette, on_color, on_eyedropper, user_data,
                                                  FALSE, swatches[index].rgb, FALSE, FALSE,
                                                  swatches[index].name);
    gtk_box_pack_start (GTK_BOX (colors), palette->palette[index], FALSE, FALSE, 0);
  }
  gtk_box_pack_start (GTK_BOX (palette->box), colors, FALSE, FALSE, 0);

  /* Row 2: five fixed recent slots, "+", expander, eyedropper on the right. */
  recent_row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
  for (index = 0; index < 5; index++) {
    palette->recent[index] = make_swatch_button (palette, on_color, on_eyedropper, user_data,
                                                 FALSE, 0, TRUE, TRUE, "Recent color");
    gtk_box_pack_start (GTK_BOX (recent_row), palette->recent[index], FALSE, FALSE, 0);
  }
  {
    ColorUiData *data = color_ui_data_new (palette, on_color, on_eyedropper, user_data,
                                           FALSE, 0, FALSE, FALSE);
    palette->add = gtk_button_new_with_label ("+");
    gtk_widget_set_size_request (palette->add, 28, 28);
    gtk_widget_set_tooltip_text (palette->add, "Custom color");
    atk_object_set_name (gtk_widget_get_accessible (palette->add), "Custom color");
    g_signal_connect_data (palette->add, "clicked", G_CALLBACK (on_custom_clicked),
                           data, color_ui_data_free, 0);
    gtk_box_pack_start (GTK_BOX (recent_row), palette->add, FALSE, FALSE, 0);
  }
  gtk_box_pack_start (GTK_BOX (recent_row), gtk_label_new (NULL), TRUE, TRUE, 0);
  {
    GtkWidget *area = gtk_drawing_area_new ();
    ColorUiData *data = color_ui_data_new (palette, on_color, on_eyedropper, user_data,
                                           FALSE, 0, FALSE, FALSE);
    palette->eyedropper = gtk_button_new ();
    gtk_widget_set_size_request (palette->eyedropper, 28, 28);
    gtk_widget_set_size_request (area, 18, 18);
    gtk_widget_set_halign (area, GTK_ALIGN_CENTER);
    gtk_widget_set_valign (area, GTK_ALIGN_CENTER);
    gtk_widget_set_tooltip_text (palette->eyedropper, "Pick color from image");
    atk_object_set_name (gtk_widget_get_accessible (palette->eyedropper),
                         "Pick color from image");
    g_signal_connect (area, "draw", G_CALLBACK (on_eyedropper_draw), NULL);
    g_signal_connect_swapped (palette->eyedropper, "state-flags-changed",
                              G_CALLBACK (gtk_widget_queue_draw), area);
    g_signal_connect_swapped (palette->eyedropper, "style-updated",
                              G_CALLBACK (gtk_widget_queue_draw), area);
    g_signal_connect_data (palette->eyedropper, "clicked", G_CALLBACK (on_eyedropper_clicked),
                           data, color_ui_data_free, 0);
    gtk_container_add (GTK_CONTAINER (palette->eyedropper), area);
    gtk_box_pack_end (GTK_BOX (recent_row), palette->eyedropper, FALSE, FALSE, 0);
  }
  gtk_box_pack_start (GTK_BOX (palette->box), recent_row, FALSE, FALSE, 0);

  register_palette (palette);
  g_object_weak_ref (G_OBJECT (palette->box), unregister_palette, palette);
  eog_editor_color_palette_refresh_recents (palette);
}

void
eog_editor_color_palette_refresh_recents (EogEditorColorPalette *palette)
{
  guint32 stored[EOG_EDITOR_RECENT_LIMIT];
  int count;
  int index;

  if (palette == NULL)
    return;
  count = eog_editor_prefs_recent (stored, EOG_EDITOR_RECENT_LIMIT);
  for (index = 0; index < 5; index++) {
    GtkWidget *button = palette->recent[index];
    GtkWidget *area;
    gboolean empty = index >= count;
    if (button == NULL)
      continue;
    area = gtk_bin_get_child (GTK_BIN (button));
    if (empty) {
      g_object_set_data (G_OBJECT (button), "editor-color", GUINT_TO_POINTER (0));
      g_object_set_data (G_OBJECT (button), "editor-empty", GINT_TO_POINTER (1));
      if (area != NULL) {
        g_object_set_data (G_OBJECT (area), "editor-color", GUINT_TO_POINTER (0));
        g_object_set_data (G_OBJECT (area), "editor-empty", GINT_TO_POINTER (1));
      }
      gtk_widget_set_sensitive (button, FALSE);
      gtk_widget_set_tooltip_text (button, "Recent color");
    } else {
      g_object_set_data (G_OBJECT (button), "editor-color", GUINT_TO_POINTER (stored[index]));
      g_object_set_data (G_OBJECT (button), "editor-empty", GINT_TO_POINTER (0));
      if (area != NULL) {
        g_object_set_data (G_OBJECT (area), "editor-color", GUINT_TO_POINTER (stored[index]));
        g_object_set_data (G_OBJECT (area), "editor-empty", GINT_TO_POINTER (0));
      }
      gtk_widget_set_sensitive (button, TRUE);
      {
        char *tip = eog_editor_color_format (stored[index]);
        gtk_widget_set_tooltip_text (button, tip);
        g_free (tip);
      }
    }
    gtk_widget_show (button);
    gtk_widget_queue_draw (button);
  }
}

void
eog_editor_color_palette_refresh (EogEditorColorPalette *palette,
                                 guint32 current_color,
                                 gboolean enabled,
                                 gboolean none_sensitive)
{
  int index;

  if (palette == NULL)
    return;
  palette->current_color = current_color & 0xFFFFFFu;
  palette->enabled = enabled;
  palette->none_sensitive = none_sensitive;
  if (palette->none != NULL) {
    gtk_widget_set_sensitive (palette->none, none_sensitive || !enabled);
    if (!none_sensitive && enabled)
      gtk_widget_set_tooltip_text (palette->none, "A shape must have a border or fill");
    else
      gtk_widget_set_tooltip_text (palette->none, "None");
    gtk_widget_queue_draw (palette->none);
  }
  for (index = 0; index < 8; index++) {
    if (palette->palette[index] != NULL)
      gtk_widget_queue_draw (palette->palette[index]);
  }
  eog_editor_color_palette_refresh_recents (palette);
}
