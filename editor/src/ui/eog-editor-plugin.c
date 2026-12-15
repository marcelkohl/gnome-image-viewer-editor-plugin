/*
 * Editor — Eye of GNOME window plugin for lightweight image editing.
 *
 * Before a crop is applied, Eye of GNOME keeps painting the original image
 * and this plugin draws the selection and annotations on top. After a crop
 * is applied, the plugin paints only the working rectangle from an immutable
 * pixbuf. The original file and the EogImage are never replaced in place.
 * Save As writes a PNG or JPEG copy of the composed result.
 */

#include "eog-editor-api.h"
#include "eog-crop-coords.h"
#include "eog-crop-edit.h"
#include "eog-crop-render.h"
#include "eog-crop-memory.h"
#include "eog-crop-save.h"
#include "eog-editor-compose.h"
#include "eog-editor-color-ui.h"
#include "eog-editor-icons.h"
#include "eog-editor-line.h"
#include "eog-editor-pencil.h"
#include "eog-editor-sample.h"
#include "eog-editor-text.h"
#include "eog-editor-prefs.h"
#include "eog-editor-sheet.h"
#include "eog-editor-tools.h"

#define EOG_CROP_GETTEXT_PACKAGE "eog-crop"
/* English source strings. A catalog can bind this domain later without
 * changing the host application's text domain. */
#define _(message) g_dgettext (EOG_CROP_GETTEXT_PACKAGE, (message))

#define EOG_CROP_CLICK_SLOP 3.0
#define EOG_CROP_RESPONSE_DISCARD 1
#define EOG_CROP_RESPONSE_SAVE 2
#define EOG_CROP_RESPONSE_SAVE_AS 3
#define EOG_CROP_RESPONSE_REPLACE 4
#define EOG_CROP_RESPONSE_PNG 5
#define EOG_CROP_RESPONSE_JPEG 6

enum {
  EOG_CROP_HOOK_SAVE = 0,
  EOG_CROP_HOOK_SAVE_AS,
  EOG_CROP_HOOK_PREVIOUS,
  EOG_CROP_HOOK_NEXT,
  EOG_CROP_HOOK_FIRST,
  EOG_CROP_HOOK_LAST,
  EOG_CROP_HOOK_RANDOM,
  EOG_CROP_HOOK_ROTATE_90,
  EOG_CROP_HOOK_ROTATE_270,
  EOG_CROP_HOOK_CLOSE,
  EOG_CROP_HOOK_COUNT
};

#define EOG_TYPE_CROP_PLUGIN (eog_crop_plugin_get_type ())
#define EOG_CROP_PLUGIN(obj) \
  (G_TYPE_CHECK_INSTANCE_CAST ((obj), EOG_TYPE_CROP_PLUGIN, EogCropPlugin))

typedef struct _EogCropPlugin EogCropPlugin;
typedef struct _EogCropPluginClass EogCropPluginClass;

enum {
  EOG_CROP_CURSOR_DEFAULT = 0,
  EOG_CROP_CURSOR_CROSSHAIR,
  EOG_CROP_CURSOR_MOVE,
  EOG_CROP_CURSOR_NS,
  EOG_CROP_CURSOR_EW,
  EOG_CROP_CURSOR_NWSE,
  EOG_CROP_CURSOR_NESW,
  EOG_CROP_CURSOR_ARROW,
  EOG_CROP_CURSOR_COUNT
};

typedef struct EogEditorFloatingGuard {
  GtkWidget *widget;
  gboolean was_visible;
  struct EogEditorFloatingGuard *next;
} EogEditorFloatingGuard;

struct _EogCropPlugin {
  GObject parent_instance;

  EogWindow *window;
  EogImage *image;
  GtkWidget *button;
  GtkWidget *overlay;
  GtkWidget *previous_focus;
  GtkWidget *ruler_host;
  GtkWidget *statusbar;

  GtkAdjustment *hadjustment;
  GtkAdjustment *vadjustment;

  gulong toggled_id;
  gulong window_key_id;
  gulong view_image_id;
  gulong image_changed_id;
  gulong overlay_draw_id;
  gulong overlay_realize_id;
  gulong overlay_button_id;
  gulong overlay_release_id;
  gulong overlay_motion_id;
  gulong overlay_leave_id;
  gulong overlay_grab_id;
  gulong overlay_focus_id;
  gulong overlay_scroll_id;
  gulong overlay_size_id;
  gulong zoom_id;
  gulong rotation_id;
  gulong hadjustment_id;
  gulong vadjustment_id;
  gulong ruler_draw_id;
  gulong status_visible_id;

  guint status_context_id;
  guint status_message_id;

  gboolean activated;
  gboolean crop_active;
  gboolean updating_button;
  gboolean margins_active;
  gboolean pointer_grabbed;
  gboolean pointer_on_image;
  gboolean floating_label;
  gboolean forwarding_scroll;
  gboolean warned_adjustments;
  gboolean ruler_area_valid;

  int saved_margin_bottom;
  int saved_margin_end;
  int cursor_kind;
  int ruler_x;
  int ruler_y;
  int ruler_w;
  int ruler_h;

  double press_x;
  double press_y;
  double last_x;
  double last_y;
  double pointer_image_x;
  double pointer_image_y;

  char status_text[384];
  char label_text[48];

  PangoLayout *label_layout;
  PangoLayout *notice_layout;
  PangoLayout *ruler_layout;
  GdkCursor *cursors[EOG_CROP_CURSOR_COUNT];

  GtkWidget *action_box;
  GtkWidget *save_box;
  GtkWidget *apply_button;
  GtkWidget *undo_button;
  GtkWidget *redo_button;
  GtkWidget *save_as_button;
  gulong apply_clicked_id;
  gulong undo_clicked_id;
  gulong redo_clicked_id;
  gulong save_as_clicked_id;
  gulong delete_event_id;
  GAction *replaced_action[EOG_CROP_HOOK_COUNT];
  GSimpleAction *crop_action[EOG_CROP_HOOK_COUNT];
  EogCropDocument document;
  gboolean leaving;
  gboolean save_in_progress;
  gboolean selection_was_restored;
  gboolean revealing_selection;

  GdkPixbuf *original_pixbuf;
  GdkPixbuf *working_pixbuf;
  guint feedback_id;
  gboolean showing_feedback;

  gboolean host_saved;
  gboolean restore_host_view;
  gboolean applying_host_zoom;
  gboolean panning;
  gboolean key_filter_installed;
  gboolean in_key_filter;
  guint filter_idle_id;
  int saved_zoom_mode;
  double saved_zoom;
  double saved_h_scroll;
  double saved_v_scroll;
  double host_lock_zoom;
  double pan_x;
  double pan_y;

  EogCropSession session;
  EogCropViewGeom geom;
  EogCropFrame frame;
  EogCropEdit edit;

  EogEditorTools tools;
  EogEditorSheet *sheet;
  GtkWidget *tool_row;
  GtkWidget *toolbar;
  GtkWidget *select_tool_button;
  GtkWidget *crop_tool_button;
  GtkWidget *line_tool_button;
  GtkWidget *line_icon;
  GtkWidget *line_popover;
  GtkWidget *width_spin;
  GtkWidget *width_presets[4];
  GtkWidget *recent_buttons[5];
  gboolean updating_width;
  gboolean updating_tools;
  guint32 line_color;
  int line_stroke;
  gboolean line_gesture;
  int line_gesture_kind;
  gboolean have_line_selected;
  unsigned selected_line;
  EogEditorLine gesture_before;
  double gesture_image_x;
  double gesture_image_y;
  double preview_x1;
  double preview_y1;
  double preview_x2;
  double preview_y2;
  gboolean preview_active;
  gboolean style_pending;
  EogEditorLine style_before;
  int toolbar_position;
  gboolean toolbar_expand;
  gboolean toolbar_fill;
  int saved_margin_start;
  gboolean toolbar_margin_active;
  guint toolbar_log_id;
  gulong toolbar_position_id;
  guint status_reassert_id;
  gulong status_pushed_id;
  gulong status_popped_id;

  EogEditorPendingExit pending_exit;
  char *export_notice_text;
  GtkWidget *export_notice_bar;
  GtkWidget *export_notice_label;
  guint export_notice_id;
  guint export_notice_reassert_id;
  guint export_notice_context_id;
  guint export_notice_message_id;
  gulong export_notice_pushed_id;
  gboolean export_notice_active;
  int line_icon_log_width;
  int line_icon_log_height;
  unsigned line_icon_log_flags;
  gboolean line_icon_log_seen;
  gboolean line_icon_warned;
  int select_icon_log_width;
  int select_icon_log_height;
  gboolean select_icon_log_seen;

  GtkWidget *rect_tool_button;
  GtkWidget *rect_icon;
  GtkWidget *rect_popover;
  GtkWidget *rect_width_box;
  GtkWidget *rect_width_spin;
  GtkWidget *rect_width_presets[4];
  GtkWidget *rect_mode_buttons[3];
  GtkWidget *rect_border_target;
  GtkWidget *rect_fill_target;
  GtkWidget *rect_recent_buttons[5];
  GtkWidget *rect_radius_spin;
  EogEditorColorPalette rect_border_palette;
  EogEditorColorPalette rect_fill_palette;
  EogEditorColorPalette line_colors;
  EogEditorColorPalette pencil_colors;
  gboolean updating_rect;
  guint32 rect_border;
  guint32 rect_fill;
  int rect_stroke;
  int rect_mode;
  int rect_radius;
  int rect_color_target;
  gboolean rect_gesture;
  int rect_gesture_kind;
  gboolean have_rect_selected;
  unsigned selected_rect;
  EogEditorRect rect_gesture_before;
  EogEditorRect rect_preview;
  gboolean rect_preview_active;
  gboolean rect_style_pending;
  EogEditorRect rect_style_before;
  double rect_press_x;
  double rect_press_y;

  GtkWidget *ellipse_tool_button;
  GtkWidget *ellipse_icon;
  GtkWidget *ellipse_popover;
  GtkWidget *ellipse_width_box;
  GtkWidget *ellipse_width_spin;
  GtkWidget *ellipse_width_presets[4];
  GtkWidget *ellipse_mode_buttons[3];
  GtkWidget *ellipse_border_target;
  GtkWidget *ellipse_fill_target;
  GtkWidget *ellipse_recent_buttons[5];
  EogEditorColorPalette ellipse_border_palette;
  EogEditorColorPalette ellipse_fill_palette;
  gboolean updating_ellipse;
  guint32 ellipse_border;
  guint32 ellipse_fill;
  int ellipse_stroke;
  int ellipse_mode;
  int ellipse_color_target;
  gboolean ellipse_gesture;
  int ellipse_gesture_kind;
  gboolean have_ellipse_selected;
  unsigned selected_ellipse;
  EogEditorEllipse ellipse_gesture_before;
  EogEditorEllipse ellipse_preview;
  gboolean ellipse_preview_active;
  gboolean ellipse_style_pending;
  EogEditorEllipse ellipse_style_before;
  double ellipse_press_x;
  double ellipse_press_y;

  GtkWidget *pencil_tool_button;
  GtkWidget *pencil_icon;
  GtkWidget *pencil_popover;
  GtkWidget *pencil_width_spin;
  GtkWidget *pencil_width_presets[4];
  GtkWidget *pencil_recent_buttons[5];
  GtkWidget *pencil_smooth_buttons[4];
  gboolean updating_pencil;
  guint32 pencil_color;
  int pencil_stroke;
  int pencil_smoothing;
  gboolean pencil_gesture;
  int pencil_gesture_kind;
  gboolean have_pencil_selected;
  unsigned selected_pencil;
  EogEditorPencil pencil_gesture_before;
  EogEditorPencil pencil_preview;
  gboolean pencil_preview_active;
  gboolean pencil_style_pending;
  EogEditorPencil pencil_style_before;
  EogEditorPencilPoints *pencil_live_points;
  gboolean pencil_pen_down;
  double pencil_press_x;
  double pencil_press_y;
  double pencil_status_x;
  double pencil_status_y;

  GtkWidget *text_tool_button;
  GtkWidget *text_icon;
  GtkWidget *text_popover;
  GtkWidget *text_font_combo;
  GtkWidget *text_size_spin;
  GtkWidget *text_bold_button;
  GtkWidget *text_italic_button;
  GtkWidget *text_underline_button;
  GtkWidget *text_align_buttons[3];
  GtkWidget *text_fg_palette[8];
  GtkWidget *text_fg_recent[5];
  GtkWidget *text_fg_add;
  GtkWidget *text_outline_expander;
  GtkWidget *text_outline_none;
  GtkWidget *text_outline_palette[8];
  GtkWidget *text_outline_recent[5];
  GtkWidget *text_outline_add;
  GtkWidget *text_outline_width_presets[4];
  GtkWidget *text_outline_width_spin;
  GtkWidget *text_background_expander;
  GtkWidget *text_background_none;
  GtkWidget *text_background_palette[8];
  GtkWidget *text_background_recent[5];
  GtkWidget *text_background_add;
  gboolean updating_text;
  char text_font_family[128];
  int text_font_size;
  gboolean text_bold;
  gboolean text_italic;
  gboolean text_underline;
  int text_align;
  guint32 text_color;
  gboolean text_outline_enabled;
  int text_outline_width;
  guint32 text_outline_color;
  gboolean text_background_enabled;
  guint32 text_background_color;
  gboolean text_gesture;
  int text_gesture_kind;
  gboolean have_text_selected;
  unsigned selected_text;
  EogEditorText text_gesture_before;
  EogEditorText text_preview;
  gboolean text_preview_active;
  gboolean text_style_pending;
  EogEditorText text_style_before;
  double text_press_x;
  double text_press_y;
  double text_status_x;
  double text_status_y;
  gboolean text_editing;
  gboolean text_edit_is_new;
  EogEditorText text_edit_snapshot;
  EogEditorText text_edit_before;
  GtkWidget *text_editor;
  GtkWidget *text_edit_underlay;
  GtkWidget *text_view;
  GtkTextBuffer *text_buffer;
  gulong text_editor_position_id;
  EogEditorColorPalette text_fg_colors;
  EogEditorColorPalette text_outline_colors;
  EogEditorColorPalette text_background_colors;

  gboolean eyedropper_active;
  int eyedropper_target;
  EogEditorToolId eyedropper_saved_tool;
  gboolean eyedropper_saved_popover;
  guint32 eyedropper_saved_color;
  gboolean eyedropper_saved_enabled;
  gboolean eyedropper_preserve_text_edit;
  GtkWidget *eyedropper_preview;
  gulong eyedropper_preview_position_id;
  GdkPixbuf *eyedropper_tile;
  double eyedropper_widget_x;
  double eyedropper_widget_y;
  guint32 eyedropper_preview_rgb;
  gboolean eyedropper_preview_valid;
  gboolean eyedropper_preview_transparent;

  EogEditorFloatingGuard *floating_guards;
  gboolean floating_suppressed;

  GFile *exported_file;
  gboolean export_replaced;
  gboolean export_nav_started;
  guint export_nav_id;
  EogEditorNavWatch export_nav;
  gulong window_key_release_id;
};

struct _EogCropPluginClass {
  GObjectClass parent_class;
};

static void eog_crop_plugin_activatable_init (EogWindowActivatableInterface *iface);

GType eog_crop_plugin_get_type (void);
G_MODULE_EXPORT void peas_register_types (PeasObjectModule *module);

G_DEFINE_DYNAMIC_TYPE_EXTENDED (EogCropPlugin,
                                eog_crop_plugin,
                                G_TYPE_OBJECT,
                                0,
                                G_IMPLEMENT_INTERFACE_DYNAMIC (eog_window_activatable_get_type (),
                                                               eog_crop_plugin_activatable_init))

enum {
  PROP_0,
  PROP_WINDOW
};

static void eog_crop_plugin_enter (EogCropPlugin *plugin);
static void eog_crop_plugin_leave (EogCropPlugin *plugin);
static void bind_open_document (EogCropPlugin *plugin);
static void restore_remembered_selection (EogCropPlugin *plugin);
static void reveal_restored_selection (EogCropPlugin *plugin);
static void eog_crop_plugin_update_sensitivity (EogCropPlugin *plugin);
static void on_image_changed (EogImage *image, EogCropPlugin *plugin);
static void refresh_status (EogCropPlugin *plugin);
static void update_image_size (EogCropPlugin *plugin);
static void update_transform (GtkAdjustment *adjustment, EogCropPlugin *plugin);
static void update_actions (EogCropPlugin *plugin);
static void cancel_feedback (EogCropPlugin *plugin);
static void apply_crop (EogCropPlugin *plugin);
static void undo_crop (EogCropPlugin *plugin);
static void redo_crop (EogCropPlugin *plugin);
static void present_edit (EogCropPlugin *plugin);
static gboolean confirm_leave (EogCropPlugin *plugin, EogEditorExportCause cause);
static gboolean run_export (EogCropPlugin *plugin, EogEditorExportCause cause);
static void confirm_text_editing (EogCropPlugin *plugin);
static void destroy_text_editor (EogCropPlugin *plugin);
static void hook_window_actions (EogCropPlugin *plugin);
static void unhook_window_actions (EogCropPlugin *plugin);
static void popup_crop_menu (EogCropPlugin *plugin, GdkEvent *event);
static gboolean editing_surface_active (EogCropPlugin *plugin);
static int line_cursor (EogCropPlugin *plugin, double x, double y);
static GtkWidget *crop_button_image (GtkWidget *reference);
static void install_toolbar (EogCropPlugin *plugin, GtkWidget *view);
static void remove_toolbar (EogCropPlugin *plugin);
static void sync_tool_buttons (EogCropPlugin *plugin);
static void commit_line_style (EogCropPlugin *plugin);
static void cancel_line_gesture (EogCropPlugin *plugin);
static const char *export_marker (const EogCropPlugin *plugin);

static gboolean
tool_is_select (const EogCropPlugin *plugin)
{
  return plugin->tools.active == EOG_EDITOR_TOOL_SELECT;
}

static gboolean
tool_is_crop (const EogCropPlugin *plugin)
{
  return plugin->tools.active == EOG_EDITOR_TOOL_CROP;
}

static gboolean
tool_is_line (const EogCropPlugin *plugin)
{
  return plugin->tools.active == EOG_EDITOR_TOOL_LINE;
}

static gboolean
tool_is_rectangle (const EogCropPlugin *plugin)
{
  return plugin->tools.active == EOG_EDITOR_TOOL_RECTANGLE;
}

static gboolean
tool_is_ellipse (const EogCropPlugin *plugin)
{
  return plugin->tools.active == EOG_EDITOR_TOOL_ELLIPSE;
}

static gboolean
tool_is_pencil (const EogCropPlugin *plugin)
{
  return plugin->tools.active == EOG_EDITOR_TOOL_PENCIL;
}

static gboolean
tool_is_text (const EogCropPlugin *plugin)
{
  return plugin->tools.active == EOG_EDITOR_TOOL_TEXT;
}

static gboolean
crop_selection_active (const EogCropPlugin *plugin)
{
  return tool_is_crop (plugin) && plugin->session.has_selection;
}

static void
track_widget (GtkWidget **slot, GtkWidget *widget)
{
  *slot = widget;
  g_object_add_weak_pointer (G_OBJECT (widget), (gpointer *) slot);
}

static void
release_widget (GtkWidget **slot)
{
  GtkWidget *widget;

  widget = *slot;
  if (widget == NULL)
    return;

  g_object_remove_weak_pointer (G_OBJECT (widget), (gpointer *) slot);
  *slot = NULL;
  gtk_widget_destroy (widget);
}

static void
set_button_active (EogCropPlugin *plugin, gboolean active)
{
  if (plugin->button == NULL)
    return;

  plugin->updating_button = TRUE;
  gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (plugin->button), active);
  plugin->updating_button = FALSE;
}

static void
remember_focus (EogCropPlugin *plugin)
{
  GtkWidget *focus;

  if (plugin->previous_focus != NULL) {
    g_object_remove_weak_pointer (G_OBJECT (plugin->previous_focus),
                                  (gpointer *) &plugin->previous_focus);
    plugin->previous_focus = NULL;
  }

  focus = gtk_window_get_focus (GTK_WINDOW (plugin->window));
  if (focus == NULL || focus == plugin->overlay)
    return;

  plugin->previous_focus = focus;
  g_object_add_weak_pointer (G_OBJECT (focus), (gpointer *) &plugin->previous_focus);
}

static void
restore_focus (EogCropPlugin *plugin)
{
  GtkWidget *focus;

  focus = plugin->previous_focus;
  if (focus == NULL)
    return;

  g_object_remove_weak_pointer (G_OBJECT (focus), (gpointer *) &plugin->previous_focus);
  plugin->previous_focus = NULL;

  if (gtk_widget_get_mapped (focus))
    gtk_widget_grab_focus (focus);
}

static void
disconnect_handler (gpointer instance, gulong *handler_id)
{
  if (instance != NULL && *handler_id != 0)
    g_signal_handler_disconnect (instance, *handler_id);
  *handler_id = 0;
}

static void
clear_image_watch (EogCropPlugin *plugin)
{
  if (plugin->image != NULL && plugin->image_changed_id != 0)
    g_signal_handler_disconnect (plugin->image, plugin->image_changed_id);
  plugin->image_changed_id = 0;

  if (plugin->image == NULL)
    return;

  g_object_remove_weak_pointer (G_OBJECT (plugin->image), (gpointer *) &plugin->image);
  plugin->image = NULL;
}

static void
watch_image (EogCropPlugin *plugin)
{
  EogImage *image;

  clear_image_watch (plugin);

  if (plugin->window == NULL)
    return;

  image = eog_window_get_image (plugin->window);
  if (image == NULL)
    return;

  plugin->image = image;
  g_object_add_weak_pointer (G_OBJECT (image), (gpointer *) &plugin->image);
  plugin->image_changed_id = g_signal_connect (image,
                                               "changed",
                                               G_CALLBACK (on_image_changed),
                                               plugin);
}

static char *
current_image_path (EogCropPlugin *plugin)
{
  GFile *file;
  char *path;

  if (plugin->image == NULL)
    return NULL;

  file = eog_image_get_file (plugin->image);
  if (file == NULL)
    return NULL;

  path = g_file_get_path (file);
  g_object_unref (file);
  return path;
}

static void
on_image_changed (EogImage *image G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  if (plugin->leaving)
    return;

  if (plugin->crop_active) {
    plugin->restore_host_view = FALSE;
    eog_crop_plugin_leave (plugin);
  }

  eog_crop_plugin_update_sensitivity (plugin);
}

static gboolean
image_is_valid (EogCropPlugin *plugin)
{
  EogImage *image;
  GdkPixbuf *pixbuf;

  if (plugin->window == NULL || eog_window_is_empty (plugin->window))
    return FALSE;

  image = eog_window_get_image (plugin->window);
  if (image == NULL || eog_image_get_status (image) != EOG_IMAGE_STATUS_LOADED)
    return FALSE;

  /* eog_image_get_pixbuf() returns a new reference. */
  pixbuf = eog_image_get_pixbuf (image);
  if (pixbuf == NULL)
    return FALSE;

  g_object_unref (pixbuf);
  return TRUE;
}

static void
eog_crop_plugin_update_sensitivity (EogCropPlugin *plugin)
{
  gboolean valid;

  if (!plugin->activated)
    return;

  valid = image_is_valid (plugin);
  if (plugin->crop_active && !valid)
    eog_crop_plugin_leave (plugin);

  if (plugin->button != NULL)
    gtk_widget_set_sensitive (plugin->button, valid || plugin->crop_active);
}

static void
on_view_image_notify (GObject *object G_GNUC_UNUSED,
                      GParamSpec *pspec G_GNUC_UNUSED,
                      EogCropPlugin *plugin)
{
  if (plugin->crop_active) {
    plugin->restore_host_view = FALSE;
    eog_crop_plugin_leave (plugin);
  }

  watch_image (plugin);
  eog_crop_plugin_update_sensitivity (plugin);
}

static void
invalidate_overlay (EogCropPlugin *plugin)
{
  if (plugin->overlay != NULL)
    gtk_widget_queue_draw (plugin->overlay);
}

static void
invalidate_rulers (EogCropPlugin *plugin)
{
  if (plugin->ruler_host == NULL)
    return;

  if (!plugin->ruler_area_valid) {
    gtk_widget_queue_draw (plugin->ruler_host);
    return;
  }

  gtk_widget_queue_draw_area (plugin->ruler_host,
                              plugin->ruler_x,
                              plugin->ruler_y + plugin->ruler_h,
                              plugin->ruler_w + EOG_CROP_RULER_THICKNESS,
                              EOG_CROP_RULER_THICKNESS);
  gtk_widget_queue_draw_area (plugin->ruler_host,
                              plugin->ruler_x + plugin->ruler_w,
                              plugin->ruler_y,
                              EOG_CROP_RULER_THICKNESS,
                              plugin->ruler_h + EOG_CROP_RULER_THICKNESS);
}

static void
invalidate_all (EogCropPlugin *plugin)
{
  invalidate_overlay (plugin);
  invalidate_rulers (plugin);
}

static void
cache_ruler_area (EogCropPlugin *plugin)
{
  GtkWidget *view;
  int x = 0;
  int y = 0;

  plugin->ruler_area_valid = FALSE;
  if (plugin->ruler_host == NULL || plugin->window == NULL)
    return;

  view = eog_window_get_view (plugin->window);
  if (view == NULL)
    return;
  if (!gtk_widget_translate_coordinates (view, plugin->ruler_host, 0, 0, &x, &y))
    return;

  plugin->ruler_x = x;
  plugin->ruler_y = y;
  plugin->ruler_w = gtk_widget_get_allocated_width (view);
  plugin->ruler_h = gtk_widget_get_allocated_height (view);
  plugin->ruler_area_valid = plugin->ruler_w > 0 && plugin->ruler_h > 0;
}

static void
watch_adjustment (EogCropPlugin *plugin,
                  GtkAdjustment **slot,
                  gulong *handler_id,
                  GtkAdjustment *next)
{
  if (*slot == next)
    return;

  disconnect_handler (*slot, handler_id);
  *slot = next;
  if (next != NULL) {
    *handler_id = g_signal_connect (next,
                                    "value-changed",
                                    G_CALLBACK (update_transform),
                                    plugin);
  }
}

static gboolean
editing_surface_active (EogCropPlugin *plugin)
{
  return plugin->crop_active && eog_crop_edit_is_modified (&plugin->edit);
}

static GtkWidget *
host_view (EogCropPlugin *plugin)
{
  if (plugin->window == NULL)
    return NULL;
  return eog_window_get_view (plugin->window);
}

static void
cancel_feedback (EogCropPlugin *plugin)
{
  if (plugin->feedback_id == 0)
    return;

  g_source_remove (plugin->feedback_id);
  plugin->feedback_id = 0;
}

static void
update_actions (EogCropPlugin *plugin)
{
  gboolean entire = FALSE;

  if (plugin->session.has_selection)
    entire = eog_crop_edit_selection_is_entire (&plugin->edit, &plugin->session.selection);

  if (plugin->apply_button != NULL) {
    gtk_widget_set_sensitive (plugin->apply_button,
                              plugin->crop_active && crop_selection_active (plugin) && !entire);
  }
  if (plugin->undo_button != NULL) {
    gtk_widget_set_sensitive (plugin->undo_button,
                              plugin->crop_active && eog_editor_sheet_can_undo (plugin->sheet));
  }
  if (plugin->redo_button != NULL) {
    gtk_widget_set_sensitive (plugin->redo_button,
                              plugin->crop_active && eog_editor_sheet_can_redo (plugin->sheet));
  }
  if (plugin->save_as_button != NULL) {
    gtk_widget_set_sensitive (plugin->save_as_button,
                              plugin->crop_active && plugin->original_pixbuf != NULL);
  }
}

static void
capture_original (EogCropPlugin *plugin)
{
  GdkPixbuf *pixbuf = NULL;
  int width = 0;
  int height = 0;

  g_clear_object (&plugin->working_pixbuf);
  g_clear_object (&plugin->original_pixbuf);

  if (plugin->image != NULL &&
      eog_image_get_status (plugin->image) == EOG_IMAGE_STATUS_LOADED)
    pixbuf = eog_image_get_pixbuf (plugin->image);

  if (pixbuf != NULL) {
    width = gdk_pixbuf_get_width (pixbuf);
    height = gdk_pixbuf_get_height (pixbuf);
    plugin->original_pixbuf = pixbuf;
  }

  eog_crop_edit_init (&plugin->edit, width, height);
}

static void
refresh_working_pixbuf (EogCropPlugin *plugin)
{
  EogCropRect rect;
  int width;
  int height;

  g_clear_object (&plugin->working_pixbuf);
  if (plugin->original_pixbuf == NULL || !eog_crop_edit_is_modified (&plugin->edit))
    return;

  width = gdk_pixbuf_get_width (plugin->original_pixbuf);
  height = gdk_pixbuf_get_height (plugin->original_pixbuf);
  rect = eog_crop_edit_working (&plugin->edit);
  if (!eog_crop_rect_is_valid (&rect, width, height))
    return;

  plugin->working_pixbuf = gdk_pixbuf_new_subpixbuf (plugin->original_pixbuf,
                                                     rect.x,
                                                     rect.y,
                                                     rect.width,
                                                     rect.height);
}

static void
read_host_scroll (EogCropPlugin *plugin, double *horizontal, double *vertical)
{
  GtkWidget *view = host_view (plugin);
  GtkAdjustment *hadjustment = NULL;
  GtkAdjustment *vadjustment = NULL;

  *horizontal = 0.0;
  *vertical = 0.0;
  if (view == NULL || !GTK_IS_SCROLLABLE (view))
    return;

  hadjustment = gtk_scrollable_get_hadjustment (GTK_SCROLLABLE (view));
  vadjustment = gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (view));
  if (hadjustment != NULL)
    *horizontal = gtk_adjustment_get_value (hadjustment);
  if (vadjustment != NULL)
    *vertical = gtk_adjustment_get_value (vadjustment);
}

static void
save_host_view (EogCropPlugin *plugin)
{
  GtkWidget *view = host_view (plugin);

  if (view == NULL)
    return;

  plugin->saved_zoom = eog_scroll_view_get_zoom ((EogScrollView *) view);
  plugin->saved_zoom_mode = (int) eog_scroll_view_get_zoom_mode ((EogScrollView *) view);
  read_host_scroll (plugin, &plugin->saved_h_scroll, &plugin->saved_v_scroll);
  plugin->host_saved = TRUE;
  plugin->restore_host_view = TRUE;
  plugin->host_lock_zoom = 0.0;
}

static void
restore_host_view_state (EogCropPlugin *plugin)
{
  GtkWidget *view;
  GtkAdjustment *hadjustment = NULL;
  GtkAdjustment *vadjustment = NULL;

  if (!plugin->host_saved || !plugin->restore_host_view) {
    plugin->host_saved = FALSE;
    return;
  }

  view = host_view (plugin);
  plugin->host_saved = FALSE;
  if (view == NULL)
    return;

  plugin->applying_host_zoom = TRUE;
  /* set_zoom forces free zoom, so the saved mode is applied afterwards. */
  eog_scroll_view_set_zoom ((EogScrollView *) view, plugin->saved_zoom);
  eog_scroll_view_set_zoom_mode ((EogScrollView *) view, (EogZoomMode) plugin->saved_zoom_mode);
  if (GTK_IS_SCROLLABLE (view)) {
    hadjustment = gtk_scrollable_get_hadjustment (GTK_SCROLLABLE (view));
    vadjustment = gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (view));
  }
  if (hadjustment != NULL)
    gtk_adjustment_set_value (hadjustment, plugin->saved_h_scroll);
  if (vadjustment != NULL)
    gtk_adjustment_set_value (vadjustment, plugin->saved_v_scroll);
  plugin->applying_host_zoom = FALSE;
}

static void
lock_host_view (EogCropPlugin *plugin)
{
  GtkWidget *view = host_view (plugin);
  double zoom;

  if (view == NULL || plugin->geom.viewport_width < 1 || plugin->geom.viewport_height < 1)
    return;

  zoom = eog_crop_fit_zoom (plugin->edit.original_width,
                            plugin->edit.original_height,
                            plugin->geom.viewport_width,
                            plugin->geom.viewport_height);
  /* Keep the hidden original inside the viewport so its scrollbars stay away. */
  if (zoom > 1.0)
    zoom = 1.0;

  plugin->host_lock_zoom = zoom;
  if (eog_scroll_view_get_zoom ((EogScrollView *) view) <= zoom + 0.001)
    return;

  plugin->applying_host_zoom = TRUE;
  eog_scroll_view_set_zoom ((EogScrollView *) view, zoom);
  plugin->applying_host_zoom = FALSE;
}

static void
fit_host_original (EogCropPlugin *plugin)
{
  GtkWidget *view = host_view (plugin);
  EogCropRect working = eog_crop_edit_working (&plugin->edit);
  double zoom;

  if (view == NULL || working.width < 1 || working.height < 1)
    return;
  if (plugin->geom.viewport_width < 1 || plugin->geom.viewport_height < 1)
    return;

  zoom = eog_crop_fit_zoom (working.width,
                            working.height,
                            plugin->geom.viewport_width,
                            plugin->geom.viewport_height);
  plugin->applying_host_zoom = TRUE;
  eog_scroll_view_set_zoom ((EogScrollView *) view, zoom);
  plugin->applying_host_zoom = FALSE;
}

static void
update_image_size (EogCropPlugin *plugin)
{
  GdkPixbuf *pixbuf = NULL;
  int width = 0;
  int height = 0;
  EogCropRect working = eog_crop_edit_working (&plugin->edit);

  if (working.width > 0 && working.height > 0) {
    plugin->geom.image_width = working.width;
    plugin->geom.image_height = working.height;
    return;
  }

  /* The pixbuf EOG hands out is the oriented image it paints. */
  if (plugin->image != NULL &&
      eog_image_get_status (plugin->image) == EOG_IMAGE_STATUS_LOADED)
    pixbuf = eog_image_get_pixbuf (plugin->image);

  if (pixbuf != NULL) {
    width = gdk_pixbuf_get_width (pixbuf);
    height = gdk_pixbuf_get_height (pixbuf);
    g_object_unref (pixbuf);
  } else if (plugin->image != NULL) {
    eog_image_get_size (plugin->image, &width, &height);
  }

  plugin->geom.image_width = width;
  plugin->geom.image_height = height;
}

static void
update_transform (GtkAdjustment *adjustment G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  GtkWidget *view = NULL;
  GtkAllocation allocation;
  GtkAdjustment *hadj = NULL;
  GtkAdjustment *vadj = NULL;

  if (plugin->window != NULL)
    view = eog_window_get_view (plugin->window);

  if (plugin->overlay != NULL) {
    gtk_widget_get_allocation (plugin->overlay, &allocation);
    if (allocation.width > 0 && allocation.height > 0) {
      plugin->geom.viewport_width = allocation.width;
      plugin->geom.viewport_height = allocation.height;
    }
  }

  if (editing_surface_active (plugin)) {
    EogCropViewGeom working;

    eog_crop_edit_view (&plugin->edit,
                        plugin->geom.viewport_width,
                        plugin->geom.viewport_height,
                        &working);
    plugin->geom.image_width = working.image_width;
    plugin->geom.image_height = working.image_height;
    plugin->geom.zoom = working.zoom;
    plugin->geom.h_scroll = working.h_scroll;
    plugin->geom.v_scroll = working.v_scroll;
    eog_crop_frame_from_view (&plugin->geom, &plugin->frame);
    cache_ruler_area (plugin);
    if (plugin->crop_active)
      invalidate_all (plugin);
    return;
  }

  if (view != NULL)
    plugin->geom.zoom = eog_scroll_view_get_zoom ((EogScrollView *) view);

  if (view != NULL && GTK_IS_SCROLLABLE (view)) {
    hadj = gtk_scrollable_get_hadjustment (GTK_SCROLLABLE (view));
    vadj = gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (view));
  }

  watch_adjustment (plugin, &plugin->hadjustment, &plugin->hadjustment_id, hadj);
  watch_adjustment (plugin, &plugin->vadjustment, &plugin->vadjustment_id, vadj);
  plugin->geom.h_scroll = hadj != NULL ? gtk_adjustment_get_value (hadj) : 0.0;
  plugin->geom.v_scroll = vadj != NULL ? gtk_adjustment_get_value (vadj) : 0.0;

  if (!plugin->warned_adjustments && view != NULL &&
      plugin->geom.image_width > 0 && hadj == NULL) {
    g_warning ("Editor: the image view has no scroll adjustment; scrolled crops may be misaligned");
    plugin->warned_adjustments = TRUE;
  }

  eog_crop_frame_from_view (&plugin->geom, &plugin->frame);
  cache_ruler_area (plugin);
  if (plugin->crop_active)
    invalidate_all (plugin);
}

static void
on_zoom_changed (EogScrollView *view G_GNUC_UNUSED,
                 gdouble zoom,
                 EogCropPlugin *plugin)
{
  double ratio;

  if (!plugin->crop_active)
    return;

  if (plugin->applying_host_zoom) {
    update_transform (NULL, plugin);
    return;
  }

  if (editing_surface_active (plugin)) {
    ratio = plugin->host_lock_zoom > 0.0001 ? zoom / plugin->host_lock_zoom : 1.0;
    if (ratio > 1.001 || ratio < 0.999) {
      eog_crop_edit_zoom_by (&plugin->edit,
                             ratio,
                             plugin->geom.viewport_width * 0.5,
                             plugin->geom.viewport_height * 0.5,
                             plugin->geom.viewport_width,
                             plugin->geom.viewport_height);
    }
    lock_host_view (plugin);
    update_transform (NULL, plugin);
    return;
  }

  plugin->edit.fit_mode = FALSE;
  update_transform (NULL, plugin);
}

static void
on_rotation_changed (EogScrollView *view G_GNUC_UNUSED,
                     gdouble angle G_GNUC_UNUSED,
                     EogCropPlugin *plugin)
{
  gboolean was_cropped;

  if (!plugin->crop_active)
    return;

  if (plugin->pointer_grabbed) {
    GdkSeat *seat = gdk_display_get_default_seat (gtk_widget_get_display (GTK_WIDGET (plugin->window)));
    plugin->pointer_grabbed = FALSE;
    gdk_seat_ungrab (seat);
  }

  /* Rotation replaces the pixel grid. Applied rectangles would no longer
   * refer to the same pixels, so the in-memory history is dropped. */
  was_cropped = eog_crop_edit_is_modified (&plugin->edit);
  plugin->panning = FALSE;
  cancel_line_gesture (plugin);
  plugin->have_line_selected = FALSE;
  if (plugin->sheet != NULL) {
    eog_editor_sheet_reset (plugin->sheet);
    eog_editor_sheet_mark_saved (plugin->sheet);
  }
  eog_crop_session_enter (&plugin->session);
  capture_original (plugin);
  eog_crop_document_note_pixels_replaced (&plugin->document);
  update_image_size (plugin);
  if (was_cropped) {
    plugin->edit.fit_mode = TRUE;
    fit_host_original (plugin);
  }
  update_transform (NULL, plugin);
  refresh_status (plugin);
}

static void
refresh_status (EogCropPlugin *plugin)
{
  char next[384];
  char next_label[48];
  GtkWidget *bar;
  gboolean floating;
  gboolean was_floating;
  gboolean text_changed;
  gboolean label_changed;
  EogCropRect working;

  if (!plugin->crop_active) {
    update_actions (plugin);
    return;
  }

  cancel_feedback (plugin);
  plugin->showing_feedback = FALSE;

  if (plugin->text_editing) {
    if (eog_editor_text_overflows (NULL, &plugin->text_edit_snapshot))
      g_snprintf (next, sizeof next, _("Ctrl+Enter to confirm • Esc to cancel • Text overflows box"));
    else
      g_snprintf (next, sizeof next, _("Ctrl+Enter to confirm • Esc to cancel"));
    next_label[0] = '\0';
  } else if (tool_is_text (plugin) || plugin->text_preview_active || plugin->have_text_selected) {
    EogEditorText shown;
    gboolean have_shown = FALSE;
    EogCropRect shown_working = eog_crop_edit_working (&plugin->edit);

    if (plugin->text_preview_active) {
      shown = plugin->text_preview;
      have_shown = TRUE;
    } else if (plugin->have_text_selected &&
               plugin->sheet != NULL &&
               eog_editor_sheet_find_text (plugin->sheet, plugin->selected_text, &shown)) {
      have_shown = TRUE;
    }
    if (have_shown && plugin->text_preview_active) {
      g_snprintf (next, sizeof next,
                  _("X: %.0f px   Y: %.0f px   |   W: %.0f px   H: %.0f px"),
                  shown.x - shown_working.x, shown.y - shown_working.y, shown.width, shown.height);
      g_snprintf (next_label, sizeof next_label, "%.0f × %.0f", shown.width, shown.height);
    } else if (have_shown) {
      if (eog_editor_text_overflows (NULL, &shown))
        g_snprintf (next, sizeof next,
                    _("%s %d px   |   W: %.0f px   H: %.0f px   |   Overflow"),
                    shown.font_family != NULL ? shown.font_family : "Sans",
                    shown.font_size, shown.width, shown.height);
      else
        g_snprintf (next, sizeof next,
                    _("%s %d px   |   W: %.0f px   H: %.0f px"),
                    shown.font_family != NULL ? shown.font_family : "Sans",
                    shown.font_size, shown.width, shown.height);
      g_snprintf (next_label, sizeof next_label, "%.0f × %.0f", shown.width, shown.height);
    } else {
      g_snprintf (next, sizeof next, _("Text — Drag to create a text box"));
      next_label[0] = '\0';
    }
  } else if (tool_is_pencil (plugin) || plugin->pencil_preview_active || plugin->have_pencil_selected) {
    EogEditorPencil shown;
    gboolean have_shown = FALSE;

    if (plugin->pencil_preview_active) {
      shown = plugin->pencil_preview;
      have_shown = TRUE;
    } else if (plugin->have_pencil_selected &&
               plugin->sheet != NULL &&
               eog_editor_sheet_find_pencil (plugin->sheet, plugin->selected_pencil, &shown)) {
      have_shown = TRUE;
    }
    if (have_shown) {
      EogCropRect shown_working = eog_crop_edit_working (&plugin->edit);
      double x;
      double y;
      double width;
      double height;

      eog_editor_pencil_bounds (&shown, &x, &y, &width, &height);
      if (plugin->pencil_preview_active) {
        g_snprintf (next, sizeof next,
                    _("X: %.0f px   Y: %.0f px   Width: %d px"),
                    plugin->pencil_status_x, plugin->pencil_status_y, shown.stroke);
      } else {
        g_snprintf (next, sizeof next,
                    _("X: %.0f px   Y: %.0f px   |   W: %.0f px   H: %.0f px   |   Width: %d px"),
                    x - shown_working.x, y - shown_working.y, width, height, shown.stroke);
      }
      g_snprintf (next_label, sizeof next_label, "%.0f × %.0f", width, height);
    } else {
      g_snprintf (next, sizeof next, _("Pencil — Drag to draw"));
      next_label[0] = '\0';
    }
  } else if (tool_is_ellipse (plugin) || plugin->ellipse_preview_active || plugin->have_ellipse_selected) {
    EogEditorEllipse shown;
    gboolean have_shown = FALSE;

    if (plugin->ellipse_preview_active) {
      shown = plugin->ellipse_preview;
      have_shown = TRUE;
    } else if (plugin->have_ellipse_selected &&
               plugin->sheet != NULL &&
               eog_editor_sheet_find_ellipse (plugin->sheet, plugin->selected_ellipse, &shown)) {
      have_shown = TRUE;
    }
    if (have_shown) {
      EogCropRect shown_working = eog_crop_edit_working (&plugin->edit);
      double difference = shown.width - shown.height;
      gboolean circle;

      if (difference < 0.0)
        difference = -difference;
      circle = difference < 0.5;

      if (circle) {
        g_snprintf (next, sizeof next,
                    _("X: %.0f px   Y: %.0f px   |   Diameter: %.0f px"),
                    shown.x - shown_working.x, shown.y - shown_working.y, shown.width);
      } else if (shown.mode == EOG_EDITOR_RECT_FILL) {
        g_snprintf (next, sizeof next,
                    _("X: %.0f px   Y: %.0f px   |   W: %.0f px   H: %.0f px"),
                    shown.x - shown_working.x, shown.y - shown_working.y,
                    shown.width, shown.height);
      } else {
        g_snprintf (next, sizeof next,
                    _("X: %.0f px   Y: %.0f px   |   W: %.0f px   H: %.0f px   |   Border: %d px"),
                    shown.x - shown_working.x, shown.y - shown_working.y,
                    shown.width, shown.height, shown.stroke);
      }
      g_snprintf (next_label, sizeof next_label, "%.0f × %.0f", shown.width, shown.height);
    } else {
      g_snprintf (next, sizeof next, _("Ellipse — Drag to draw • Shift for circle"));
      next_label[0] = '\0';
    }
  } else if (tool_is_rectangle (plugin) || plugin->rect_preview_active || plugin->have_rect_selected) {
    EogEditorRect shown;
    gboolean have_shown = FALSE;

    if (plugin->rect_preview_active) {
      shown = plugin->rect_preview;
      have_shown = TRUE;
    } else if (plugin->have_rect_selected &&
               plugin->sheet != NULL &&
               eog_editor_sheet_find_rect (plugin->sheet, plugin->selected_rect, &shown)) {
      have_shown = TRUE;
    }
    if (have_shown) {
      EogCropRect shown_working = eog_crop_edit_working (&plugin->edit);
      if (shown.mode == EOG_EDITOR_RECT_FILL) {
        g_snprintf (next, sizeof next,
                    _("X: %.0f px   Y: %.0f px   |   W: %.0f px   H: %.0f px"),
                    shown.x - shown_working.x, shown.y - shown_working.y,
                    shown.width, shown.height);
      } else {
        g_snprintf (next, sizeof next,
                    _("X: %.0f px   Y: %.0f px   |   W: %.0f px   H: %.0f px   |   Border: %d px"),
                    shown.x - shown_working.x, shown.y - shown_working.y,
                    shown.width, shown.height, shown.stroke);
      }
      g_snprintf (next_label, sizeof next_label, "%.0f × %.0f", shown.width, shown.height);
    } else {
      g_snprintf (next, sizeof next, _("Rectangle — Drag to draw • Shift for square"));
      next_label[0] = '\0';
    }
  } else if (tool_is_select (plugin) || tool_is_line (plugin)) {
    if (plugin->preview_active || plugin->have_line_selected) {
      double x1 = plugin->preview_x1;
      double y1 = plugin->preview_y1;
      double x2 = plugin->preview_x2;
      double y2 = plugin->preview_y2;
      int stroke = plugin->line_stroke;
      EogEditorLine selected;

      if (!plugin->preview_active &&
          plugin->sheet != NULL &&
          eog_editor_sheet_find (plugin->sheet, plugin->selected_line, &selected)) {
        EogCropRect line_working = eog_crop_edit_working (&plugin->edit);
        eog_editor_line_to_local (&line_working, selected.x1, selected.y1, &x1, &y1);
        eog_editor_line_to_local (&line_working, selected.x2, selected.y2, &x2, &y2);
        stroke = selected.stroke;
      }
      g_snprintf (next, sizeof next, _("Length: %.0f px   Angle: %.0f°   Width: %d px"),
                  eog_editor_line_length (x1, y1, x2, y2),
                  eog_editor_line_angle_degrees (x1, y1, x2, y2),
                  stroke);
      g_snprintf (next_label, sizeof next_label, "%.0f px", eog_editor_line_length (x1, y1, x2, y2));
    } else if (tool_is_line (plugin)) {
      g_snprintf (next, sizeof next, _("Line — Drag to draw • Shift to constrain angles"));
      next_label[0] = '\0';
    } else {
      g_snprintf (next, sizeof next, _("Select — Click an object to edit it"));
      next_label[0] = '\0';
    }
  } else if (tool_is_crop (plugin) && plugin->session.has_selection) {
    g_snprintf (next,
                sizeof next,
                _("X: %d px   Y: %d px   |   W: %d px   H: %d px"),
                plugin->session.selection.x,
                plugin->session.selection.y,
                plugin->session.selection.width,
                plugin->session.selection.height);
    g_snprintf (next_label,
                sizeof next_label,
                "%d × %d",
                plugin->session.selection.width,
                plugin->session.selection.height);
  } else if (tool_is_crop (plugin) && eog_crop_edit_is_modified (&plugin->edit)) {
    working = eog_crop_edit_working (&plugin->edit);
    g_snprintf (next,
                sizeof next,
                _("%d × %d px — Drag to select an area"),
                working.width,
                working.height);
    g_snprintf (next_label, sizeof next_label, "%d × %d", working.width, working.height);
  } else {
    g_snprintf (next, sizeof next, _("Crop mode — Drag to select an area • Esc to cancel"));
    next_label[0] = '\0';
  }

  text_changed = g_strcmp0 (plugin->status_text, next) != 0;
  label_changed = g_strcmp0 (plugin->label_text, next_label) != 0;
  if (text_changed)
    g_strlcpy (plugin->status_text, next, sizeof plugin->status_text);
  if (label_changed)
    g_strlcpy (plugin->label_text, next_label, sizeof plugin->label_text);

  bar = plugin->window != NULL ? eog_window_get_statusbar (plugin->window) : NULL;
  if (bar != NULL && text_changed) {
    if (plugin->status_context_id == 0) {
      plugin->status_context_id =
        gtk_statusbar_get_context_id (GTK_STATUSBAR (bar), "eog-crop-plugin");
    }
    if (plugin->status_message_id != 0) {
      gtk_statusbar_remove (GTK_STATUSBAR (bar),
                            plugin->status_context_id,
                            plugin->status_message_id);
    }
    plugin->status_message_id =
      gtk_statusbar_push (GTK_STATUSBAR (bar), plugin->status_context_id, plugin->status_text);
  }

  if (label_changed && plugin->label_layout != NULL)
    pango_layout_set_text (plugin->label_layout, plugin->label_text, -1);

  was_floating = plugin->floating_label;
  floating = (plugin->session.has_selection || eog_crop_edit_is_modified (&plugin->edit)) &&
             (bar == NULL ||
              !gtk_widget_get_visible (bar) ||
              gtk_widget_get_allocated_height (bar) < 2);
  plugin->floating_label = floating;
  if ((was_floating != floating || (floating && label_changed)) && plugin->overlay != NULL)
    gtk_widget_queue_draw (plugin->overlay);

  update_actions (plugin);
}

static void
clear_status (EogCropPlugin *plugin)
{
  GtkWidget *bar;

  plugin->session.has_selection = FALSE;
  plugin->floating_label = FALSE;
  plugin->label_text[0] = '\0';
  plugin->status_text[0] = '\0';
  if (plugin->status_reassert_id != 0) {
    g_source_remove (plugin->status_reassert_id);
    plugin->status_reassert_id = 0;
  }

  if (plugin->window == NULL || plugin->status_message_id == 0)
    return;

  bar = eog_window_get_statusbar (plugin->window);
  if (bar != NULL) {
    gtk_statusbar_remove (GTK_STATUSBAR (bar),
                          plugin->status_context_id,
                          plugin->status_message_id);
  }
  plugin->status_message_id = 0;
}

static void
release_pointer (EogCropPlugin *plugin)
{
  GdkSeat *seat;

  if (!plugin->pointer_grabbed || plugin->window == NULL)
    return;

  plugin->pointer_grabbed = FALSE;
  seat = gdk_display_get_default_seat (gtk_widget_get_display (GTK_WIDGET (plugin->window)));
  gdk_seat_ungrab (seat);
}

static void
grab_pointer (EogCropPlugin *plugin, GdkEvent *event)
{
  GdkSeat *seat;
  GdkGrabStatus status;
  GdkWindow *window;

  if (plugin->overlay == NULL)
    return;

  window = gtk_widget_get_window (plugin->overlay);
  if (window == NULL)
    return;

  seat = gdk_display_get_default_seat (gtk_widget_get_display (plugin->overlay));
  status = gdk_seat_grab (seat,
                          window,
                          GDK_SEAT_CAPABILITY_ALL_POINTING,
                          FALSE,
                          NULL,
                          event,
                          NULL,
                          NULL);
  plugin->pointer_grabbed = status == GDK_GRAB_SUCCESS;
}

static int
cursor_for_hit (EogCropHit hit)
{
  switch (hit) {
    case EOG_CROP_HIT_NW:
    case EOG_CROP_HIT_SE:
      return EOG_CROP_CURSOR_NWSE;
    case EOG_CROP_HIT_NE:
    case EOG_CROP_HIT_SW:
      return EOG_CROP_CURSOR_NESW;
    case EOG_CROP_HIT_N:
    case EOG_CROP_HIT_S:
      return EOG_CROP_CURSOR_NS;
    case EOG_CROP_HIT_E:
    case EOG_CROP_HIT_W:
      return EOG_CROP_CURSOR_EW;
    case EOG_CROP_HIT_INTERIOR:
      return EOG_CROP_CURSOR_MOVE;
    case EOG_CROP_HIT_IMAGE:
      return EOG_CROP_CURSOR_CROSSHAIR;
    default:
      return EOG_CROP_CURSOR_DEFAULT;
  }
}

static int
cursor_for_drag (const EogCropSession *session)
{
  switch (session->phase) {
    case EOG_CROP_PHASE_SELECTING:
      return EOG_CROP_CURSOR_CROSSHAIR;
    case EOG_CROP_PHASE_MOVING:
      return EOG_CROP_CURSOR_MOVE;
    case EOG_CROP_PHASE_RESIZING:
      return cursor_for_hit (session->handle);
    default:
      return EOG_CROP_CURSOR_CROSSHAIR;
  }
}

static void
apply_cursor (EogCropPlugin *plugin, int kind)
{
  GdkWindow *window;

  if (plugin->cursor_kind == kind)
    return;

  plugin->cursor_kind = kind;
  if (plugin->overlay == NULL)
    return;

  window = gtk_widget_get_window (plugin->overlay);
  if (window == NULL)
    return;

  gdk_window_set_cursor (window, plugin->cursors[kind]);
}

static EogCropHit
hit_at (EogCropPlugin *plugin, double x, double y)
{
  EogCropBox box;
  gboolean on_image;
  gboolean have_box;

  on_image = eog_crop_widget_on_image (&plugin->frame, x, y);
  have_box = plugin->session.has_selection &&
             eog_crop_selection_box (&plugin->frame,
                                     plugin->geom.image_width,
                                     plugin->geom.image_height,
                                     &plugin->session.selection,
                                     &box);
  if (!have_box)
    return on_image ? EOG_CROP_HIT_IMAGE : EOG_CROP_HIT_NONE;

  return eog_crop_hit_test (x,
                            y,
                            plugin->geom.viewport_width,
                            plugin->geom.viewport_height,
                            on_image,
                            TRUE,
                            box.x,
                            box.y,
                            box.width,
                            box.height);
}

static void
update_idle_cursor (EogCropPlugin *plugin, double x, double y)
{
  if (eog_editor_tool_manipulates (plugin->tools.active))
    apply_cursor (plugin, line_cursor (plugin, x, y));
  else if (eog_crop_phase_is_dragging (plugin->session.phase))
    apply_cursor (plugin, cursor_for_drag (&plugin->session));
  else
    apply_cursor (plugin, cursor_for_hit (hit_at (plugin, x, y)));
}

static gboolean
pointer_to_image (EogCropPlugin *plugin, double x, double y, double *image_x, double *image_y)
{
  return eog_crop_widget_to_image (&plugin->frame,
                                   plugin->geom.image_width,
                                   plugin->geom.image_height,
                                   x,
                                   y,
                                   image_x,
                                   image_y);
}

static void
update_pointer_marker (EogCropPlugin *plugin, double x, double y)
{
  double image_x = 0.0;
  double image_y = 0.0;
  gboolean was_on = plugin->pointer_on_image;
  double old_x = plugin->pointer_image_x;
  double old_y = plugin->pointer_image_y;
  gboolean on_image;

  on_image = pointer_to_image (plugin, x, y, &image_x, &image_y) &&
             eog_crop_widget_on_image (&plugin->frame, x, y);
  plugin->pointer_on_image = on_image;
  if (on_image) {
    plugin->pointer_image_x = image_x;
    plugin->pointer_image_y = image_y;
  }

  if (was_on != on_image ||
      (on_image && (old_x != image_x || old_y != image_y)))
    invalidate_rulers (plugin);
}

static void
pointer_moved (EogCropPlugin *plugin, double x, double y)
{
  double image_x = 0.0;
  double image_y = 0.0;
  EogCropRect before;
  gboolean had_selection;

  plugin->last_x = x;
  plugin->last_y = y;
  update_pointer_marker (plugin, x, y);

  if (!eog_crop_phase_is_dragging (plugin->session.phase)) {
    update_idle_cursor (plugin, x, y);
    return;
  }

  if (!pointer_to_image (plugin, x, y, &image_x, &image_y))
    return;

  before = plugin->session.selection;
  had_selection = plugin->session.has_selection;
  eog_crop_session_update (&plugin->session,
                           image_x,
                           image_y,
                           (x - plugin->press_x) * (x - plugin->press_x) +
                             (y - plugin->press_y) * (y - plugin->press_y) >=
                             EOG_CROP_CLICK_SLOP * EOG_CROP_CLICK_SLOP,
                           plugin->geom.image_width,
                           plugin->geom.image_height);

  if (had_selection != plugin->session.has_selection ||
      before.x != plugin->session.selection.x ||
      before.y != plugin->session.selection.y ||
      before.width != plugin->session.selection.width ||
      before.height != plugin->session.selection.height) {
    invalidate_overlay (plugin);
    invalidate_rulers (plugin);
    refresh_status (plugin);
  }
}

static void
end_drag (EogCropPlugin *plugin)
{
  if (plugin->panning) {
    plugin->panning = FALSE;
    release_pointer (plugin);
    return;
  }

  if (!eog_crop_phase_is_dragging (plugin->session.phase))
    return;

  {
    EogCropPhase phase = plugin->session.phase;
    eog_crop_session_finish (&plugin->session);
    if (plugin->session.has_selection) {
      EogCropRememberReason reason = EOG_CROP_REMEMBER_DRAG;
      if (phase == EOG_CROP_PHASE_MOVING)
        reason = EOG_CROP_REMEMBER_MOVE;
      else if (phase == EOG_CROP_PHASE_RESIZING)
        reason = EOG_CROP_REMEMBER_RESIZE;
      if (eog_crop_memory_should_store (reason,
                                       &plugin->session.selection,
                                       plugin->geom.image_width,
                                       plugin->geom.image_height))
        eog_crop_memory_remember (&plugin->session.selection);
    }
  }
  plugin->selection_was_restored = FALSE;
  release_pointer (plugin);
  refresh_status (plugin);
  invalidate_all (plugin);
  update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
}

static gboolean
read_rgba_property (GObject *object, const char *name, GdkRGBA *color)
{
  GParamSpec *spec;
  GdkRGBA *boxed = NULL;

  spec = g_object_class_find_property (G_OBJECT_GET_CLASS (object), name);
  if (spec == NULL || !G_IS_PARAM_SPEC_BOXED (spec))
    return FALSE;

  g_object_get (object, name, &boxed, NULL);
  if (boxed == NULL)
    return FALSE;

  *color = *boxed;
  gdk_rgba_free (boxed);
  return TRUE;
}

static void
working_backdrop (EogCropPlugin *plugin,
                  GdkRGBA *backdrop,
                  GdkRGBA *matte,
                  gboolean *checkerboard)
{
  GtkWidget *view = host_view (plugin);
  gboolean use_background = FALSE;
  gboolean have_alpha;
  int style = 1;

  backdrop->red = 0.15;
  backdrop->green = 0.15;
  backdrop->blue = 0.15;
  backdrop->alpha = 1.0;
  if (view != NULL) {
    gtk_style_context_lookup_color (gtk_widget_get_style_context (view),
                                    "theme_bg_color",
                                    backdrop);
  }
  *matte = *backdrop;
  *checkerboard = FALSE;

  have_alpha = plugin->working_pixbuf != NULL && gdk_pixbuf_get_has_alpha (plugin->working_pixbuf);
  if (view == NULL || !have_alpha)
    return;

  if (g_object_class_find_property (G_OBJECT_GET_CLASS (view), "use-background-color") != NULL)
    g_object_get (view, "use-background-color", &use_background, NULL);
  if (use_background)
    read_rgba_property (G_OBJECT (view), "background-color", backdrop);

  if (g_object_class_find_property (G_OBJECT_GET_CLASS (view), "transparency-style") != NULL)
    g_object_get (view, "transparency-style", &style, NULL);

  if (style == 2 && read_rgba_property (G_OBJECT (view), "transparency-color", matte))
    return;
  if (style == 0) {
    *matte = *backdrop;
    return;
  }

  *checkerboard = TRUE;
  *matte = *backdrop;
}

static gboolean
editor_debug_enabled (void)
{
  static int enabled = -1;
  const char *value;

  if (enabled >= 0)
    return enabled;

  value = g_getenv ("EOG_EDITOR_DEBUG");
  enabled = value != NULL && g_strcmp0 (value, "1") == 0;
  return enabled;
}

static void
editor_debug (const char *tag, const char *format, ...)
{
  va_list args;
  char *message;

  if (!editor_debug_enabled ())
    return;

  va_start (args, format);
  message = g_strdup_vprintf (format, args);
  va_end (args);
  g_message ("%s %s", tag, message);
  g_free (message);
}

static const char *
editor_widget_type (GtkWidget *widget)
{
  if (widget == NULL)
    return "(none)";
  return G_OBJECT_TYPE_NAME (widget);
}

static const char *
editor_orientation (GtkWidget *widget)
{
  GtkOrientation orientation;

  if (!GTK_IS_ORIENTABLE (widget))
    return "";

  orientation = gtk_orientable_get_orientation (GTK_ORIENTABLE (widget));
  return orientation == GTK_ORIENTATION_HORIZONTAL ? " horizontal" : " vertical";
}

static void
editor_debug_ancestors (const char *tag, GtkWidget *widget)
{
  GtkWidget *cursor;

  for (cursor = widget; cursor != NULL; cursor = gtk_widget_get_parent (cursor)) {
    editor_debug (tag, "ancestor %s%s",
                  editor_widget_type (cursor),
                  editor_orientation (cursor));
  }
}

#include "eog-editor-interaction.inc"

static gboolean
on_overlay_draw (GtkWidget *widget G_GNUC_UNUSED, cairo_t *cr, EogCropPlugin *plugin)
{
  EogCropBox box;
  EogCropHandles handles;
  GdkRGBA backdrop;
  GdkRGBA matte;
  gboolean checkerboard = FALSE;

  if (!plugin->crop_active)
    return TRUE;

  if (editing_surface_active (plugin)) {
    working_backdrop (plugin, &backdrop, &matte, &checkerboard);
    eog_crop_render_working_image (cr,
                                   plugin->working_pixbuf,
                                   &plugin->frame,
                                   plugin->geom.viewport_width,
                                   plugin->geom.viewport_height,
                                   &backdrop,
                                   checkerboard,
                                   &matte);
  }

  draw_editor_lines (plugin, cr);
  paint_pencil_brush_cursor (plugin, cr);

  if (plugin->showing_feedback && plugin->notice_layout != NULL) {
    eog_crop_render_notice (cr,
                            plugin->notice_layout,
                            plugin->geom.viewport_width,
                            plugin->geom.viewport_height);
  } else if (plugin->floating_label && !plugin->session.has_selection && plugin->label_layout != NULL) {
    eog_crop_render_notice (cr,
                            plugin->label_layout,
                            plugin->geom.viewport_width,
                            plugin->geom.viewport_height);
  }

  if (!tool_is_crop (plugin) || !plugin->session.has_selection)
    return TRUE;

  if (!eog_crop_selection_box (&plugin->frame,
                               plugin->geom.image_width,
                               plugin->geom.image_height,
                               &plugin->session.selection,
                               &box))
    return TRUE;

  eog_crop_handles (box.x,
                    box.y,
                    box.width,
                    box.height,
                    plugin->geom.viewport_width,
                    plugin->geom.viewport_height,
                    &handles);
  eog_crop_render_selection (cr,
                             &plugin->frame,
                             &box,
                             &handles,
                             plugin->floating_label ? plugin->label_layout : NULL,
                             plugin->geom.viewport_width,
                             plugin->geom.viewport_height);
  return TRUE;
}

static gboolean
on_overlay_button_press (GtkWidget *widget G_GNUC_UNUSED,
                         GdkEventButton *event,
                         EogCropPlugin *plugin)
{
  double image_x = 0.0;
  double image_y = 0.0;
  EogCropHit hit;

  if (!plugin->crop_active)
    return FALSE;

  if (plugin->eyedropper_active)
    return eyedropper_button_press (plugin, event);

  if (event->button == GDK_BUTTON_MIDDLE && editing_surface_active (plugin)) {
    plugin->panning = TRUE;
    plugin->pan_x = event->x;
    plugin->pan_y = event->y;
    grab_pointer (plugin, (GdkEvent *) event);
    gtk_widget_grab_focus (plugin->overlay);
    return TRUE;
  }

  if (event->button == GDK_BUTTON_SECONDARY) {
    if (eog_crop_phase_is_dragging (plugin->session.phase) || plugin->panning)
      return TRUE;
    popup_crop_menu (plugin, (GdkEvent *) event);
    return TRUE;
  }

  if (event->button != GDK_BUTTON_PRIMARY)
    return FALSE;
  if (eog_editor_tool_manipulates (plugin->tools.active))
    return annotation_press (plugin, event);
  if (eog_crop_phase_is_dragging (plugin->session.phase))
    return TRUE;

  plugin->press_x = event->x;
  plugin->press_y = event->y;
  plugin->last_x = event->x;
  plugin->last_y = event->y;
  update_transform (NULL, plugin);

  if (!pointer_to_image (plugin, event->x, event->y, &image_x, &image_y))
    return TRUE;

  hit = hit_at (plugin, event->x, event->y);
  if (hit == EOG_CROP_HIT_INTERIOR)
    eog_crop_session_begin_move (&plugin->session, image_x, image_y);
  else if (hit == EOG_CROP_HIT_N || hit == EOG_CROP_HIT_S ||
           hit == EOG_CROP_HIT_E || hit == EOG_CROP_HIT_W ||
           hit == EOG_CROP_HIT_NW || hit == EOG_CROP_HIT_NE ||
           hit == EOG_CROP_HIT_SE || hit == EOG_CROP_HIT_SW)
    eog_crop_session_begin_resize (&plugin->session, hit, image_x, image_y);
  else if (hit == EOG_CROP_HIT_IMAGE)
    eog_crop_session_begin_create (&plugin->session, image_x, image_y);
  else
    return TRUE;

  grab_pointer (plugin, (GdkEvent *) event);
  apply_cursor (plugin, cursor_for_drag (&plugin->session));
  gtk_widget_grab_focus (plugin->overlay);
  return TRUE;
}

static gboolean
on_overlay_button_release (GtkWidget *widget G_GNUC_UNUSED,
                           GdkEventButton *event,
                           EogCropPlugin *plugin)
{
  if (event->button == GDK_BUTTON_MIDDLE) {
    plugin->panning = FALSE;
    plugin->last_x = event->x;
    plugin->last_y = event->y;
    release_pointer (plugin);
    return TRUE;
  }

  if (event->button == GDK_BUTTON_SECONDARY)
    return TRUE;

  if (event->button != GDK_BUTTON_PRIMARY)
    return FALSE;

  plugin->last_x = event->x;
  plugin->last_y = event->y;
  if (plugin->line_gesture)
    finish_line_gesture (plugin, (GdkEvent *) event);
  else if (plugin->rect_gesture)
    finish_rect_gesture (plugin, (GdkEvent *) event);
  else if (plugin->ellipse_gesture)
    finish_ellipse_gesture (plugin, (GdkEvent *) event);
  else if (plugin->pencil_gesture)
    finish_pencil_gesture (plugin, (GdkEvent *) event);
  else if (plugin->text_gesture)
    finish_text_gesture (plugin, (GdkEvent *) event);
  else
    end_drag (plugin);
  return TRUE;
}

static gboolean
on_overlay_motion (GtkWidget *widget G_GNUC_UNUSED, GdkEventMotion *event, EogCropPlugin *plugin)
{
  if (!plugin->crop_active)
    return FALSE;

  if (plugin->panning) {
    eog_crop_edit_pan (&plugin->edit,
                       plugin->pan_x - event->x,
                       plugin->pan_y - event->y,
                       plugin->geom.viewport_width,
                       plugin->geom.viewport_height);
    plugin->pan_x = event->x;
    plugin->pan_y = event->y;
    plugin->last_x = event->x;
    plugin->last_y = event->y;
    update_transform (NULL, plugin);
    return TRUE;
  }

  if (plugin->eyedropper_active) {
    plugin->last_x = event->x;
    plugin->last_y = event->y;
    return eyedropper_motion (plugin, event->x, event->y);
  }

  if (plugin->line_gesture)
    update_line_drag (plugin, event->x, event->y, (event->state & GDK_SHIFT_MASK) != 0);
  else if (plugin->rect_gesture)
    update_rect_drag (plugin, event->x, event->y, (event->state & GDK_SHIFT_MASK) != 0);
  else if (plugin->ellipse_gesture)
    update_ellipse_drag (plugin, event->x, event->y, (event->state & GDK_SHIFT_MASK) != 0);
  else if (plugin->pencil_gesture)
    update_pencil_drag (plugin, event->x, event->y, (event->state & GDK_SHIFT_MASK) != 0);
  else if (plugin->text_gesture)
    update_text_drag (plugin, event->x, event->y, (event->state & GDK_SHIFT_MASK) != 0);
  else if (tool_is_crop (plugin))
    pointer_moved (plugin, event->x, event->y);
  else {
    plugin->last_x = event->x;
    plugin->last_y = event->y;
    update_pointer_marker (plugin, event->x, event->y);
    update_idle_cursor (plugin, event->x, event->y);
    if (tool_is_text (plugin))
      apply_cursor (plugin, EOG_CROP_CURSOR_CROSSHAIR);
    if (tool_is_pencil (plugin))
      invalidate_overlay (plugin);
  }
  return TRUE;
}

static gboolean
on_overlay_leave (GtkWidget *widget G_GNUC_UNUSED,
                  GdkEventCrossing *event,
                  EogCropPlugin *plugin)
{
  if (!plugin->crop_active || event->mode == GDK_CROSSING_GRAB)
    return FALSE;

  if (!eog_crop_phase_is_dragging (plugin->session.phase))
    apply_cursor (plugin, EOG_CROP_CURSOR_DEFAULT);

  if (plugin->pointer_on_image) {
    plugin->pointer_on_image = FALSE;
    invalidate_rulers (plugin);
  }
  return FALSE;
}

static gboolean
on_grab_broken (GtkWidget *widget G_GNUC_UNUSED,
                GdkEventGrabBroken *event G_GNUC_UNUSED,
                EogCropPlugin *plugin)
{
  plugin->pointer_grabbed = FALSE;
  if (plugin->pencil_gesture)
    cancel_pencil_gesture (plugin);
  else if (plugin->line_gesture)
    cancel_line_gesture (plugin);
  else if (plugin->rect_gesture)
    cancel_rect_gesture (plugin);
  else if (plugin->ellipse_gesture)
    cancel_ellipse_gesture (plugin);
  else
    end_drag (plugin);
  return FALSE;
}

static gboolean
on_focus_out (GtkWidget *widget G_GNUC_UNUSED,
              GdkEventFocus *event G_GNUC_UNUSED,
              EogCropPlugin *plugin)
{
  if (plugin->pencil_gesture)
    cancel_pencil_gesture (plugin);
  else if (plugin->line_gesture)
    cancel_line_gesture (plugin);
  else if (plugin->rect_gesture)
    cancel_rect_gesture (plugin);
  else if (plugin->ellipse_gesture)
    cancel_ellipse_gesture (plugin);
  else
    end_drag (plugin);
  return FALSE;
}

static gboolean
on_overlay_scroll (GtkWidget *widget G_GNUC_UNUSED, GdkEventScroll *event, EogCropPlugin *plugin)
{
  GtkWidget *view;
  gboolean handled;
  guint mods;
  gdouble dx = 0.0;
  gdouble dy = 0.0;
  gboolean have_delta;
  double factor;

  if (!plugin->crop_active || plugin->forwarding_scroll || plugin->window == NULL)
    return FALSE;

  if (editing_surface_active (plugin)) {
    mods = event->state & gtk_accelerator_get_default_mod_mask ();
    have_delta = event->direction == GDK_SCROLL_SMOOTH &&
                 gdk_event_get_scroll_deltas ((GdkEvent *) event, &dx, &dy);

    if ((mods & GDK_SHIFT_MASK) != 0) {
      if (!have_delta) {
        if (event->direction == GDK_SCROLL_UP)
          dy = -1.0;
        else if (event->direction == GDK_SCROLL_DOWN)
          dy = 1.0;
        else if (event->direction == GDK_SCROLL_LEFT)
          dx = -1.0;
        else if (event->direction == GDK_SCROLL_RIGHT)
          dx = 1.0;
      }
      eog_crop_edit_pan (&plugin->edit,
                         dx * 48.0,
                         dy * 48.0,
                         plugin->geom.viewport_width,
                         plugin->geom.viewport_height);
    } else {
      factor = 1.1;
      if (have_delta) {
        if (dx == 0.0 && dy == 0.0)
          return TRUE;
        factor = (dy < 0.0 || (dy == 0.0 && dx < 0.0)) ? 1.1 : 1.0 / 1.1;
      } else if (event->direction == GDK_SCROLL_UP || event->direction == GDK_SCROLL_LEFT) {
        factor = 1.1;
      } else if (event->direction == GDK_SCROLL_DOWN || event->direction == GDK_SCROLL_RIGHT) {
        factor = 1.0 / 1.1;
      } else {
        return TRUE;
      }
      eog_crop_edit_zoom_by (&plugin->edit,
                             factor,
                             event->x,
                             event->y,
                             plugin->geom.viewport_width,
                             plugin->geom.viewport_height);
    }

    update_transform (NULL, plugin);
    return TRUE;
  }

  view = eog_window_get_view (plugin->window);
  if (view == NULL)
    return FALSE;

  plugin->forwarding_scroll = TRUE;
  handled = gtk_widget_event (view, (GdkEvent *) event);
  plugin->forwarding_scroll = FALSE;
  return handled;
}

static void
on_overlay_size (GtkWidget *widget G_GNUC_UNUSED,
                 GdkRectangle *allocation,
                 EogCropPlugin *plugin)
{
  if (allocation->width > 0 && allocation->height > 0) {
    plugin->geom.viewport_width = allocation->width;
    plugin->geom.viewport_height = allocation->height;
  }
  if (!plugin->crop_active)
    return;

  if (editing_surface_active (plugin))
    lock_host_view (plugin);
  else if (plugin->edit.fit_mode)
    fit_host_original (plugin);
  update_transform (NULL, plugin);
  reveal_restored_selection (plugin);
}

static gboolean
on_ruler_draw (GtkWidget *widget, cairo_t *cr, EogCropPlugin *plugin)
{
  EogCropRulerStrip horizontal;
  EogCropRulerStrip vertical;
  EogCropRulerStrip corner;
  EogCropPalette palette;
  GtkWidget *view;
  int x = 0;
  int y = 0;
  int width;
  int height;

  if (!plugin->crop_active || !plugin->margins_active || plugin->window == NULL)
    return FALSE;

  view = eog_window_get_view (plugin->window);
  if (view == NULL)
    return FALSE;
  if (!gtk_widget_translate_coordinates (view, widget, 0, 0, &x, &y))
    return FALSE;

  width = gtk_widget_get_allocated_width (view);
  height = gtk_widget_get_allocated_height (view);
  horizontal.x = x;
  horizontal.y = y + height;
  horizontal.width = width;
  horizontal.height = EOG_CROP_RULER_THICKNESS;
  vertical.x = x + width;
  vertical.y = y;
  vertical.width = EOG_CROP_RULER_THICKNESS;
  vertical.height = height;
  corner.x = x + width;
  corner.y = y + height;
  corner.width = EOG_CROP_RULER_THICKNESS;
  corner.height = EOG_CROP_RULER_THICKNESS;

  eog_crop_palette_from_style (gtk_widget_get_style_context (widget), &palette);
  eog_crop_render_rulers (cr,
                          &horizontal,
                          &vertical,
                          &corner,
                          &plugin->frame,
                          plugin->geom.image_width,
                          plugin->geom.image_height,
                          crop_selection_active (plugin),
                          &plugin->session.selection,
                          plugin->pointer_on_image,
                          plugin->pointer_image_x,
                          plugin->pointer_image_y,
                          &palette,
                          plugin->ruler_layout);
  return FALSE;
}

static void
on_statusbar_visible (GObject *object G_GNUC_UNUSED,
                      GParamSpec *pspec G_GNUC_UNUSED,
                      EogCropPlugin *plugin)
{
  if (plugin->crop_active)
    refresh_status (plugin);
}

static gboolean
focus_is_editable (EogCropPlugin *plugin)
{
  GtkWidget *focus;

  focus = gtk_window_get_focus (GTK_WINDOW (plugin->window));
  if (focus == NULL || focus == plugin->overlay || focus == GTK_WIDGET (plugin->window))
    return FALSE;

  return GTK_IS_EDITABLE (focus) || GTK_IS_TEXT_VIEW (focus);
}

static void
push_status (EogCropPlugin *plugin, const char *text)
{
  GtkWidget *bar;

  if (plugin->window == NULL)
    return;

  bar = eog_window_get_statusbar (plugin->window);
  if (bar == NULL)
    return;

  if (plugin->status_context_id == 0) {
    plugin->status_context_id =
      gtk_statusbar_get_context_id (GTK_STATUSBAR (bar), "eog-crop-plugin");
  }
  if (plugin->status_message_id != 0) {
    gtk_statusbar_remove (GTK_STATUSBAR (bar),
                          plugin->status_context_id,
                          plugin->status_message_id);
  }
  plugin->status_message_id =
    gtk_statusbar_push (GTK_STATUSBAR (bar), plugin->status_context_id, text);
}

static gboolean
reassert_status (gpointer data)
{
  EogCropPlugin *plugin = data;

  plugin->status_reassert_id = 0;
  if (!plugin->crop_active || plugin->status_text[0] == '\0')
    return G_SOURCE_REMOVE;

  push_status (plugin, plugin->status_text);
  return G_SOURCE_REMOVE;
}

static void
on_status_stack_changed (GtkStatusbar *bar G_GNUC_UNUSED,
                         guint context_id,
                         const char *text G_GNUC_UNUSED,
                         EogCropPlugin *plugin)
{
  if (!plugin->crop_active || plugin->status_text[0] == '\0')
    return;
  if (plugin->status_context_id != 0 && context_id == plugin->status_context_id)
    return;
  if (plugin->status_reassert_id == 0)
    plugin->status_reassert_id = g_idle_add (reassert_status, plugin);
}

static gboolean
log_editor_layout (gpointer data)
{
  EogCropPlugin *plugin = data;
  GtkAllocation allocation;

  plugin->toolbar_log_id = 0;
  if (!plugin->crop_active)
    return G_SOURCE_REMOVE;

  if (plugin->toolbar != NULL) {
    GtkWidget *host = gtk_widget_get_parent (plugin->toolbar);
    GtkWidget *view = plugin->window != NULL ? eog_window_get_view (plugin->window) : NULL;
    int toolbar_x = 0;
    int toolbar_y = 0;
    int view_x = 0;
    int view_y = 0;
    int line_w = 0;
    int line_h = 0;

    gtk_widget_get_allocation (plugin->toolbar, &allocation);
    if (host != NULL) {
      gtk_widget_translate_coordinates (plugin->toolbar, host, 0, 0, &toolbar_x, &toolbar_y);
      if (view != NULL)
        gtk_widget_translate_coordinates (view, host, 0, 0, &view_x, &view_y);
    }
    if (plugin->line_icon != NULL) {
      GtkAllocation icon_allocation;
      gtk_widget_get_allocation (plugin->line_icon, &icon_allocation);
      line_w = icon_allocation.width;
      line_h = icon_allocation.height;
      if (!plugin->line_icon_warned &&
          (line_w < 2 || line_h < 2 || !gtk_widget_get_visible (plugin->line_icon))) {
        plugin->line_icon_warned = TRUE;
        g_warning ("Editor: the Line icon is not drawable after layout (%dx%d, visible %d, mapped %d)",
                   line_w,
                   line_h,
                   gtk_widget_get_visible (plugin->line_icon),
                   gtk_widget_get_mapped (plugin->line_icon));
      }
    }
    editor_debug ("[Editor][Toolbar]",
                  "parent %s visible %d mapped %d allocation %d,%d %dx%d",
                  editor_widget_type (host),
                  gtk_widget_get_visible (plugin->toolbar),
                  gtk_widget_get_mapped (plugin->toolbar),
                  allocation.x,
                  allocation.y,
                  allocation.width,
                  allocation.height);
    editor_debug ("[Editor][Toolbar]",
                  "toolbar origin %d,%d view origin %d,%d margin %d line icon %dx%d",
                  toolbar_x,
                  toolbar_y,
                  view_x,
                  view_y,
                  view != NULL ? gtk_widget_get_margin_start (view) : 0,
                  line_w,
                  line_h);
    if (view != NULL && toolbar_x + allocation.width > view_x + 1)
      g_warning ("Editor: the toolbar overlaps the image view");
    if (plugin->crop_active &&
        (!gtk_widget_get_visible (plugin->toolbar) ||
         !gtk_widget_get_mapped (plugin->toolbar) ||
         allocation.width < 8 ||
         allocation.height < 8))
      g_warning ("Editor: the toolbar is not visible after layout (%dx%d, visible %d, mapped %d)",
                 allocation.width,
                 allocation.height,
                 gtk_widget_get_visible (plugin->toolbar),
                 gtk_widget_get_mapped (plugin->toolbar));
  }

  if (plugin->action_box != NULL && plugin->crop_active) {
    gtk_widget_get_allocation (plugin->action_box, &allocation);
    editor_debug ("[Editor][Tools]", "style flags %u",
                  plugin->select_tool_button != NULL
                  ? gtk_widget_get_state_flags (plugin->select_tool_button)
                  : 0);
    editor_debug ("[Editor][HeaderBar]",
                  "actions visible %d mapped %d allocation %dx%d; save visible %d",
                  gtk_widget_get_visible (plugin->action_box),
                  gtk_widget_get_mapped (plugin->action_box),
                  allocation.width,
                  allocation.height,
                  plugin->save_box != NULL && gtk_widget_get_visible (plugin->save_box));
    if (gtk_widget_get_visible (plugin->action_box) &&
        (allocation.width < 8 || allocation.height < 8))
      g_warning ("Editor: the header editing controls are shown but allocated %dx%d",
                 allocation.width,
                 allocation.height);
  }

  return G_SOURCE_REMOVE;
}

static gboolean
on_feedback_timeout (gpointer data)
{
  EogCropPlugin *plugin = data;

  plugin->feedback_id = 0;
  plugin->showing_feedback = FALSE;
  if (plugin->crop_active)
    refresh_status (plugin);
  else if (plugin->overlay != NULL)
    gtk_widget_queue_draw (plugin->overlay);
  return G_SOURCE_REMOVE;
}

static void
show_feedback (EogCropPlugin *plugin, const char *text)
{
  GtkWidget *bar;
  gboolean bar_visible;

  cancel_feedback (plugin);
  g_strlcpy (plugin->status_text, text, sizeof plugin->status_text);
  push_status (plugin, text);

  bar = plugin->window != NULL ? eog_window_get_statusbar (plugin->window) : NULL;
  bar_visible = bar != NULL &&
                gtk_widget_get_visible (bar) &&
                gtk_widget_get_allocated_height (bar) >= 2;
  plugin->showing_feedback = !bar_visible;
  if (plugin->showing_feedback && plugin->notice_layout != NULL) {
    pango_layout_set_text (plugin->notice_layout, text, -1);
    if (plugin->overlay != NULL)
      gtk_widget_queue_draw (plugin->overlay);
  }

  plugin->feedback_id = g_timeout_add (2000, on_feedback_timeout, plugin);
}

static void
present_edit (EogCropPlugin *plugin)
{
  refresh_working_pixbuf (plugin);
  update_image_size (plugin);
  if (editing_surface_active (plugin))
    lock_host_view (plugin);
  else if (plugin->edit.fit_mode)
    fit_host_original (plugin);
  update_transform (NULL, plugin);
  refresh_status (plugin);
  invalidate_all (plugin);
}

static void
apply_crop (EogCropPlugin *plugin)
{
  if (!plugin->crop_active || !plugin->session.has_selection)
    return;
  if (eog_crop_memory_should_store (EOG_CROP_REMEMBER_APPLY,
                                   &plugin->session.selection,
                                   plugin->geom.image_width,
                                   plugin->geom.image_height))
    eog_crop_memory_remember (&plugin->session.selection);
  commit_line_style (plugin);
  commit_rect_style (plugin);
  commit_ellipse_style (plugin);
  commit_pencil_style (plugin);
  if (!eog_editor_sheet_apply_crop (plugin->sheet, &plugin->edit, &plugin->session.selection))
    return;

  release_pointer (plugin);
  plugin->panning = FALSE;
  eog_crop_session_enter (&plugin->session);
  present_edit (plugin);
  update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
}

static void
undo_crop (EogCropPlugin *plugin)
{
  commit_line_style (plugin);
  commit_rect_style (plugin);
  commit_ellipse_style (plugin);
  commit_pencil_style (plugin);
  cancel_line_gesture (plugin);
  cancel_rect_gesture (plugin);
  cancel_ellipse_gesture (plugin);
  cancel_pencil_gesture (plugin);
  if (!eog_editor_sheet_undo (plugin->sheet, &plugin->edit))
    return;
  if (plugin->have_line_selected &&
      !eog_editor_sheet_find (plugin->sheet, plugin->selected_line, NULL))
    plugin->have_line_selected = FALSE;
  if (plugin->have_rect_selected &&
      !eog_editor_sheet_find_rect (plugin->sheet, plugin->selected_rect, NULL))
    plugin->have_rect_selected = FALSE;
  if (plugin->have_ellipse_selected &&
      !eog_editor_sheet_find_ellipse (plugin->sheet, plugin->selected_ellipse, NULL))
    plugin->have_ellipse_selected = FALSE;
  if (plugin->have_pencil_selected &&
      !eog_editor_sheet_find_pencil (plugin->sheet, plugin->selected_pencil, NULL))
    plugin->have_pencil_selected = FALSE;

  release_pointer (plugin);
  plugin->panning = FALSE;
  eog_crop_session_enter (&plugin->session);
  present_edit (plugin);
  update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
}

static void
redo_crop (EogCropPlugin *plugin)
{
  commit_line_style (plugin);
  commit_rect_style (plugin);
  commit_ellipse_style (plugin);
  commit_pencil_style (plugin);
  cancel_line_gesture (plugin);
  cancel_rect_gesture (plugin);
  cancel_ellipse_gesture (plugin);
  cancel_pencil_gesture (plugin);
  if (!eog_editor_sheet_redo (plugin->sheet, &plugin->edit))
    return;
  if (plugin->have_line_selected &&
      !eog_editor_sheet_find (plugin->sheet, plugin->selected_line, NULL))
    plugin->have_line_selected = FALSE;
  if (plugin->have_rect_selected &&
      !eog_editor_sheet_find_rect (plugin->sheet, plugin->selected_rect, NULL))
    plugin->have_rect_selected = FALSE;
  if (plugin->have_ellipse_selected &&
      !eog_editor_sheet_find_ellipse (plugin->sheet, plugin->selected_ellipse, NULL))
    plugin->have_ellipse_selected = FALSE;
  if (plugin->have_pencil_selected &&
      !eog_editor_sheet_find_pencil (plugin->sheet, plugin->selected_pencil, NULL))
    plugin->have_pencil_selected = FALSE;

  release_pointer (plugin);
  plugin->panning = FALSE;
  eog_crop_session_enter (&plugin->session);
  present_edit (plugin);
  update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
}

static void
copy_pixels (EogCropPlugin *plugin)
{
  EogCropRect local;
  EogCropRect absolute;
  EogCropRect working;
  GdkPixbuf *view;
  GdkPixbuf *owned;
  gboolean selected;

  if (plugin->original_pixbuf == NULL)
    return;

  selected = crop_selection_active (plugin);
  if (selected) {
    local = plugin->session.selection;
    if (eog_crop_memory_should_store (EOG_CROP_REMEMBER_COPY,
                                     &local,
                                     plugin->geom.image_width,
                                     plugin->geom.image_height))
      eog_crop_memory_remember (&local);
  } else {
    working = eog_crop_edit_working (&plugin->edit);
    local.x = 0;
    local.y = 0;
    local.width = working.width;
    local.height = working.height;
  }

  if (!eog_crop_edit_to_original (&plugin->edit, &local, &absolute))
    return;

  {
    int item_count = 0;
    const EogEditorItem *items = eog_editor_sheet_items (plugin->sheet, &item_count);
    view = eog_editor_compose_items (plugin->original_pixbuf, &absolute, items, item_count);
  }
  if (view == NULL)
    return;

  owned = gdk_pixbuf_copy (view);
  g_object_unref (view);
  if (owned == NULL)
    return;

  gtk_clipboard_set_image (gtk_clipboard_get (GDK_SELECTION_CLIPBOARD), owned);
  g_object_unref (owned);
  show_feedback (plugin,
                 selected ? _("Selection copied to clipboard")
                          : _("Image copied to clipboard"));
}

static const char *const crop_hook_names[EOG_CROP_HOOK_COUNT] = {
  "save",
  "save-as",
  "go-previous",
  "go-next",
  "go-first",
  "go-last",
  "go-random",
  "rotate-90",
  "rotate-270",
  "close"
};

static gboolean
session_is_dirty (EogCropPlugin *plugin)
{
  return eog_crop_document_is_dirty (&plugin->document,
                                     &plugin->edit,
                                     crop_selection_active (plugin) ? &plugin->session.selection : NULL,
                                     crop_selection_active (plugin)) ||
         eog_editor_sheet_annotations_dirty (plugin->sheet);
}

static GtkWidget *
question_dialog (EogCropPlugin *plugin, const char *title, const char *message)
{
  GtkWidget *dialog;

  dialog = gtk_message_dialog_new (GTK_WINDOW (plugin->window),
                                   GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                   GTK_MESSAGE_QUESTION,
                                   GTK_BUTTONS_NONE,
                                   "%s",
                                   message);
  gtk_window_set_title (GTK_WINDOW (dialog), title);
  return dialog;
}

static void
mark_destructive (GtkWidget *button)
{
  if (button != NULL)
    gtk_style_context_add_class (gtk_widget_get_style_context (button), "destructive-action");
}

static void
show_save_error (EogCropPlugin *plugin, const char *detail)
{
  GtkWidget *dialog;

  if (plugin->window == NULL || gtk_widget_in_destruction (GTK_WIDGET (plugin->window)))
    return;

  dialog = gtk_message_dialog_new (GTK_WINDOW (plugin->window),
                                   GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                   GTK_MESSAGE_ERROR,
                                   GTK_BUTTONS_CLOSE,
                                   "%s",
                                   _("Could not save the image."));
  gtk_window_set_title (GTK_WINDOW (dialog), _("Save"));
  if (detail != NULL && detail[0] != '\0')
    gtk_message_dialog_format_secondary_text (GTK_MESSAGE_DIALOG (dialog), "%s", detail);
  gtk_dialog_run (GTK_DIALOG (dialog));
  gtk_widget_destroy (dialog);
}

static gboolean
confirm_replace_path (EogCropPlugin *plugin, const char *path)
{
  GtkWidget *dialog;
  GtkWidget *replace;
  char *base;
  char *message;
  gint response;

  base = g_path_get_basename (path);
  message = g_strdup_printf (_("A file named %s already exists. Replace it?"), base);
  dialog = question_dialog (plugin, _("Replace file?"), message);
  gtk_dialog_add_button (GTK_DIALOG (dialog), _("_Cancel"), GTK_RESPONSE_CANCEL);
  replace = gtk_dialog_add_button (GTK_DIALOG (dialog), _("_Replace"), EOG_CROP_RESPONSE_REPLACE);
  mark_destructive (replace);
  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_CANCEL);
  response = gtk_dialog_run (GTK_DIALOG (dialog));
  gtk_widget_destroy (dialog);
  g_free (message);
  g_free (base);
  return response == EOG_CROP_RESPONSE_REPLACE;
}

static int
resolve_format_conflict (EogCropPlugin *plugin, const char *path)
{
  GtkWidget *dialog;
  char *base;
  char *message;
  gint response;

  base = g_path_get_basename (path);
  message = g_strdup_printf (_("The name “%s” does not match the selected PNG or JPEG format. Choose which format to write."),
                             base);
  dialog = question_dialog (plugin, _("Choose the file format"), message);
  gtk_dialog_add_button (GTK_DIALOG (dialog), _("_Cancel"), GTK_RESPONSE_CANCEL);
  gtk_dialog_add_button (GTK_DIALOG (dialog), _("Use _PNG"), EOG_CROP_RESPONSE_PNG);
  gtk_dialog_add_button (GTK_DIALOG (dialog), _("Use _JPEG"), EOG_CROP_RESPONSE_JPEG);
  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_CANCEL);
  response = gtk_dialog_run (GTK_DIALOG (dialog));
  gtk_widget_destroy (dialog);
  g_free (message);
  g_free (base);
  if (response == EOG_CROP_RESPONSE_PNG)
    return EOG_CROP_FORMAT_PNG;
  if (response == EOG_CROP_RESPONSE_JPEG)
    return EOG_CROP_FORMAT_JPEG;
  return -1;
}

static char *
export_name_stem (const char *filename)
{
  const char *base = filename;
  const char *slash;
  const char *dot;

  if (filename == NULL)
    return g_strdup ("");
  slash = strrchr (filename, '/');
  if (slash != NULL)
    base = slash + 1;
  dot = strrchr (base, '.');
  if (dot == NULL || dot == base)
    return g_strdup (base);
  return g_strndup (base, (gsize) (dot - base));
}

static void
on_export_filter_changed (GtkFileChooser *chooser, EogCropPlugin *plugin)
{
  GtkFileFilter *filter;
  EogCropFormat format = EOG_CROP_FORMAT_PNG;
  char *current;
  const char *last;
  char *current_stem;
  char *last_stem;
  char *next;

  if (GPOINTER_TO_INT (g_object_get_data (G_OBJECT (chooser), "crop-updating-name")) != 0)
    return;

  filter = gtk_file_chooser_get_filter (chooser);
  if (filter != NULL)
    format = (EogCropFormat) GPOINTER_TO_INT (g_object_get_data (G_OBJECT (filter), "crop-format"));

  current = gtk_file_chooser_get_current_name (chooser);
  last = g_object_get_data (G_OBJECT (chooser), "crop-suggestion");
  current_stem = export_name_stem (current);
  last_stem = export_name_stem (last);
  g_object_set_data (G_OBJECT (chooser), "crop-updating-name", GINT_TO_POINTER (1));
  if (last != NULL && current != NULL && current[0] != '\0' && g_strcmp0 (current_stem, last_stem) != 0) {
    next = eog_crop_save_filename_with_format (current, format);
    if (g_strcmp0 (next, current) != 0)
      gtk_file_chooser_set_current_name (chooser, next);
    g_free (next);
  } else {
    char *folder = NULL;
    char *source = NULL;
    if (plugin->document.original_path != NULL) {
      folder = g_path_get_dirname (plugin->document.original_path);
      source = g_path_get_basename (plugin->document.original_path);
    }
    next = eog_crop_save_suggest_marked (source, folder, plugin->document.original_path, format, export_marker (plugin));
    gtk_file_chooser_set_current_name (chooser, next);
    g_object_set_data_full (G_OBJECT (chooser), "crop-suggestion", next, g_free);
    g_free (folder);
    g_free (source);
  }
  g_object_set_data (G_OBJECT (chooser), "crop-updating-name", GINT_TO_POINTER (0));
  g_free (current_stem);
  g_free (last_stem);
  g_free (current);
}

static char *
choose_destination (EogCropPlugin *plugin, EogCropFormat *format)
{
  GtkWidget *dialog;
  GtkFileFilter *png_filter;
  GtkFileFilter *jpeg_filter;
  GtkFileFilter *selected;
  char *folder = NULL;
  char *source_name = NULL;
  char *suggested = NULL;
  char *picked = NULL;
  char *result = NULL;
  EogCropFormat chosen = EOG_CROP_FORMAT_PNG;
  EogCropExtension kind;
  gint response;

  dialog = gtk_file_chooser_dialog_new (_("Save Cropped Image As"),
                                        GTK_WINDOW (plugin->window),
                                        GTK_FILE_CHOOSER_ACTION_SAVE,
                                        _("_Cancel"), GTK_RESPONSE_CANCEL,
                                        _("_Save"), GTK_RESPONSE_ACCEPT,
                                        NULL);
  gtk_file_chooser_set_do_overwrite_confirmation (GTK_FILE_CHOOSER (dialog), TRUE);

  png_filter = gtk_file_filter_new ();
  gtk_file_filter_set_name (png_filter, _("PNG image"));
  gtk_file_filter_add_mime_type (png_filter, "image/png");
  gtk_file_filter_add_pattern (png_filter, "*.png");
  g_object_set_data (G_OBJECT (png_filter), "crop-format", GINT_TO_POINTER (EOG_CROP_FORMAT_PNG));

  jpeg_filter = gtk_file_filter_new ();
  gtk_file_filter_set_name (jpeg_filter, _("JPEG image"));
  gtk_file_filter_add_mime_type (jpeg_filter, "image/jpeg");
  gtk_file_filter_add_pattern (jpeg_filter, "*.jpg");
  gtk_file_filter_add_pattern (jpeg_filter, "*.jpeg");
  g_object_set_data (G_OBJECT (jpeg_filter), "crop-format", GINT_TO_POINTER (EOG_CROP_FORMAT_JPEG));

  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (dialog), png_filter);
  gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (dialog), jpeg_filter);
  gtk_file_chooser_set_filter (GTK_FILE_CHOOSER (dialog), png_filter);

  if (plugin->document.original_path != NULL)
    folder = g_path_get_dirname (plugin->document.original_path);
  if (folder != NULL)
    gtk_file_chooser_set_current_folder (GTK_FILE_CHOOSER (dialog), folder);

  if (plugin->document.original_path != NULL)
    source_name = g_path_get_basename (plugin->document.original_path);
  suggested = eog_crop_save_suggest_marked (source_name, folder, plugin->document.original_path, EOG_CROP_FORMAT_PNG, export_marker (plugin));
  g_object_set_data_full (G_OBJECT (dialog), "crop-suggestion", g_strdup (suggested), g_free);
  gtk_file_chooser_set_current_name (GTK_FILE_CHOOSER (dialog), suggested);
  g_signal_connect (dialog, "notify::filter", G_CALLBACK (on_export_filter_changed), plugin);

  response = gtk_dialog_run (GTK_DIALOG (dialog));
  if (response == GTK_RESPONSE_ACCEPT)
    picked = gtk_file_chooser_get_filename (GTK_FILE_CHOOSER (dialog));
  selected = gtk_file_chooser_get_filter (GTK_FILE_CHOOSER (dialog));
  if (selected != NULL)
    chosen = (EogCropFormat) GPOINTER_TO_INT (g_object_get_data (G_OBJECT (selected), "crop-format"));
  gtk_widget_destroy (dialog);
  g_free (folder);
  g_free (source_name);
  g_free (suggested);

  if (picked == NULL)
    return NULL;

  kind = eog_crop_save_extension_kind (picked);
  if (kind == EOG_CROP_EXT_NONE) {
    result = eog_crop_save_filename_with_format (picked, chosen);
  } else if (!eog_crop_save_extension_matches (chosen, kind)) {
    int resolved = resolve_format_conflict (plugin, picked);
    if (resolved < 0) {
      g_free (picked);
      return NULL;
    }
    chosen = (EogCropFormat) resolved;
    result = eog_crop_save_filename_with_format (picked, chosen);
  } else {
    result = g_strdup (picked);
  }

  if (g_strcmp0 (result, picked) != 0 && g_file_test (result, G_FILE_TEST_EXISTS)) {
    if (!confirm_replace_path (plugin, result)) {
      g_free (result);
      g_free (picked);
      return NULL;
    }
  }

  g_free (picked);
  *format = chosen;
  return result;
}

static void
explain_original_protected (EogCropPlugin *plugin)
{
  GtkWidget *dialog;

  if (plugin->window == NULL || gtk_widget_in_destruction (GTK_WIDGET (plugin->window)))
    return;

  dialog = gtk_message_dialog_new (GTK_WINDOW (plugin->window),
                                   GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
                                   GTK_MESSAGE_WARNING,
                                   GTK_BUTTONS_CLOSE,
                                   "%s",
                                   _("The original image cannot be replaced. Please choose a different file name."));
  gtk_window_set_title (GTK_WINDOW (dialog), _("Choose a different file name"));
  gtk_dialog_run (GTK_DIALOG (dialog));
  gtk_widget_destroy (dialog);
}

static void
cancel_export_navigation (EogCropPlugin *plugin)
{
  eog_editor_nav_watch_cancel (&plugin->export_nav);
  if (plugin->export_nav_id != 0) {
    g_source_remove (plugin->export_nav_id);
    plugin->export_nav_id = 0;
  }
  plugin->export_nav_started = FALSE;
  g_clear_object (&plugin->exported_file);
  plugin->export_replaced = FALSE;
}

static gboolean files_share_parent (GFile *first, GFile *second);
static EogImage *find_store_image (EogListStore *store, GFile *file);
static gboolean export_nav_idle (gpointer data);
static void present_export_notice (EogCropPlugin *plugin);

static gboolean
files_share_parent (GFile *first, GFile *second)
{
  GFile *parent_a;
  GFile *parent_b;
  gboolean same;

  if (first == NULL || second == NULL)
    return FALSE;
  parent_a = g_file_get_parent (first);
  parent_b = g_file_get_parent (second);
  same = parent_a != NULL && parent_b != NULL && g_file_equal (parent_a, parent_b);
  g_clear_object (&parent_a);
  g_clear_object (&parent_b);
  return same;
}

static EogImage *
find_store_image (EogListStore *store, GFile *file)
{
  gint length;
  gint pos;

  if (store == NULL || file == NULL)
    return NULL;
  length = eog_list_store_length (store);
  for (pos = 0; pos < length; pos++) {
    EogImage *image = eog_list_store_get_image_by_pos (store, pos);
    GFile *image_file;
    gboolean match;

    if (image == NULL)
      continue;
    image_file = eog_image_get_file (image);
    match = image_file != NULL && g_file_equal (image_file, file);
    g_clear_object (&image_file);
    if (match)
      return image;
    g_object_unref (image);
  }
  return NULL;
}

static gboolean
current_document_is (EogWindow *window, GFile *file)
{
  EogImage *image;
  GFile *current;
  gboolean match;

  if (window == NULL || file == NULL)
    return FALSE;
  image = eog_window_get_image (window);
  if (image == NULL)
    return FALSE;
  current = eog_image_get_file (image);
  match = current != NULL && g_file_equal (current, file);
  g_clear_object (&current);
  return match;
}

static void
report_export_open_failed (EogCropPlugin *plugin)
{
  char *base;
  char *text;

  if (plugin->exported_file == NULL || plugin->window == NULL)
    return;
  if (gtk_widget_in_destruction (GTK_WIDGET (plugin->window)))
    return;
  base = g_file_get_basename (plugin->exported_file);
  text = g_strdup_printf (_("Saved as %s, but it could not be opened automatically."), base);
  g_free (base);
  g_free (plugin->export_notice_text);
  plugin->export_notice_text = text;
  present_export_notice (plugin);
}

static void
finish_export_navigation (EogCropPlugin *plugin, gboolean opened)
{
  gboolean cancelled = plugin->export_nav.cancelled;

  if (plugin->export_nav_id != 0) {
    g_source_remove (plugin->export_nav_id);
    plugin->export_nav_id = 0;
  }
  eog_editor_nav_watch_finish (&plugin->export_nav);
  plugin->export_nav_started = FALSE;
  if (!opened && !cancelled)
    report_export_open_failed (plugin);
  g_clear_object (&plugin->exported_file);
  plugin->export_replaced = FALSE;
}

static void
select_exported_image (EogWindow *window, EogImage *image, gboolean replaced)
{
  GtkWidget *thumb = eog_window_get_thumb_view (window);

  if (replaced)
    eog_image_file_changed (image);
  if (thumb != NULL)
    eog_thumb_view_set_current_image ((EogThumbView *) thumb, image, TRUE);
}

static gboolean
try_export_navigation (EogCropPlugin *plugin)
{
  EogListStore *store;
  EogImage *current;
  GFile *current_file = NULL;
  EogImage *found;
  gboolean same_directory;
  EogEditorNavKind kind;
  GtkWidget *thumb;

  if (plugin->exported_file == NULL || !plugin->export_nav.active)
    return FALSE;
  if (plugin->window == NULL || gtk_widget_in_destruction (GTK_WIDGET (plugin->window))) {
    cancel_export_navigation (plugin);
    return FALSE;
  }
  if (!eog_editor_nav_watch_step (&plugin->export_nav)) {
    finish_export_navigation (plugin, FALSE);
    return FALSE;
  }
  if (current_document_is (plugin->window, plugin->exported_file)) {
    EogImage *image = eog_window_get_image (plugin->window);
    if (plugin->export_replaced && image != NULL)
      eog_image_file_changed (image);
    finish_export_navigation (plugin, TRUE);
    return TRUE;
  }

  current = eog_window_get_image (plugin->window);
  if (current != NULL)
    current_file = eog_image_get_file (current);
  same_directory = files_share_parent (current_file, plugin->exported_file);
  store = eog_window_get_store (plugin->window);
  found = find_store_image (store, plugin->exported_file);
  kind = eog_editor_export_navigation (EOG_EDITOR_EXPORT_SUCCEEDED,
                                       EOG_EDITOR_EXPORT_INDEPENDENT,
                                       same_directory,
                                       found != NULL);
  thumb = eog_window_get_thumb_view (plugin->window);

  if (kind == EOG_EDITOR_NAV_SELECT && found != NULL && thumb != NULL) {
    select_exported_image (plugin->window, found, plugin->export_replaced);
    g_object_unref (found);
    g_clear_object (&current_file);
    finish_export_navigation (plugin, TRUE);
    return TRUE;
  }
  if (found != NULL)
    g_object_unref (found);

  if (kind == EOG_EDITOR_NAV_ADD && store != NULL && !plugin->export_nav_started) {
    GList *files = g_list_append (NULL, g_object_ref (plugin->exported_file));
    eog_list_store_add_files (store, files);
    g_list_free_full (files, g_object_unref);
    plugin->export_nav_started = TRUE;
    found = find_store_image (store, plugin->exported_file);
    if (found != NULL && thumb != NULL) {
      select_exported_image (plugin->window, found, FALSE);
      g_object_unref (found);
      g_clear_object (&current_file);
      finish_export_navigation (plugin, TRUE);
      return TRUE;
    }
    if (found != NULL)
      g_object_unref (found);
  }

  if ((kind == EOG_EDITOR_NAV_OPEN || thumb == NULL) && !plugin->export_nav_started) {
    GSList *files = g_slist_append (NULL, g_object_ref (plugin->exported_file));
    eog_window_open_file_list (plugin->window, files);
    g_slist_free_full (files, g_object_unref);
    plugin->export_nav_started = TRUE;
    if (current_document_is (plugin->window, plugin->exported_file)) {
      g_clear_object (&current_file);
      finish_export_navigation (plugin, TRUE);
      return TRUE;
    }
  }

  g_clear_object (&current_file);
  if (plugin->export_nav_id == 0)
    plugin->export_nav_id = g_idle_add (export_nav_idle, plugin);
  return FALSE;
}

static gboolean
export_nav_idle (gpointer data)
{
  EogCropPlugin *plugin = data;

  plugin->export_nav_id = 0;
  if (!plugin->export_nav.active)
    return G_SOURCE_REMOVE;
  try_export_navigation (plugin);
  return G_SOURCE_REMOVE;
}

static void
begin_export_navigation (EogCropPlugin *plugin)
{
  if (plugin->exported_file == NULL || plugin->window == NULL)
    return;
  if (gtk_widget_in_destruction (GTK_WIDGET (plugin->window)))
    return;
  eog_editor_nav_watch_reset (&plugin->export_nav, 8);
  plugin->export_nav_started = FALSE;
  if (!eog_editor_nav_watch_begin (&plugin->export_nav))
    return;
  try_export_navigation (plugin);
}

static EogEditorExportOutcome
perform_export (EogCropPlugin *plugin)
{
  EogCropRect absolute;
  gboolean apply_selection = FALSE;
  char *path = NULL;
  gchar *bytes = NULL;
  gsize length = 0;
  GdkPixbuf *output = NULL;
  EogCropFormat format = EOG_CROP_FORMAT_PNG;
  GError *error = NULL;
  char *feedback;
  char *base;

  if (plugin->original_pixbuf == NULL ||
      !eog_crop_document_output (&plugin->edit,
                                crop_selection_active (plugin) ? &plugin->session.selection : NULL,
                                crop_selection_active (plugin),
                                &absolute,
                                &apply_selection)) {
    show_save_error (plugin, _("There is no image to save."));
    return EOG_EDITOR_EXPORT_FAILED;
  }

  {
    int item_count = 0;
    const EogEditorItem *items = eog_editor_sheet_items (plugin->sheet, &item_count);
    output = eog_editor_compose_items (plugin->original_pixbuf, &absolute, items, item_count);
  }
  if (output == NULL) {
    show_save_error (plugin, _("Could not read the cropped pixels."));
    return EOG_EDITOR_EXPORT_FAILED;
  }

  for (;;) {
    gboolean protected;

    g_free (path);
    path = choose_destination (plugin, &format);
    if (path == NULL) {
      g_object_unref (output);
      return EOG_EDITOR_EXPORT_CANCELLED;
    }
    protected = eog_crop_save_identifies_original (path, plugin->document.original_path);

    if (!protected && format == EOG_CROP_FORMAT_JPEG && eog_crop_save_has_transparency (output)) {
      GtkWidget *dialog;
      gint response;

      dialog = question_dialog (plugin,
                                _("JPEG does not support transparency"),
                                _("Transparent pixels will be flattened onto a white background. JPEG is lossy, so the saved file may not match the image exactly and will not keep all source metadata."));
      gtk_dialog_add_button (GTK_DIALOG (dialog), _("_Cancel"), GTK_RESPONSE_CANCEL);
      gtk_dialog_add_button (GTK_DIALOG (dialog), _("Save as _PNG"), EOG_CROP_RESPONSE_PNG);
      mark_destructive (gtk_dialog_add_button (GTK_DIALOG (dialog), _("Continue with _JPEG"), EOG_CROP_RESPONSE_JPEG));
      gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_CANCEL);
      response = gtk_dialog_run (GTK_DIALOG (dialog));
      gtk_widget_destroy (dialog);
      if (response == EOG_CROP_RESPONSE_PNG) {
        char *updated = eog_crop_save_filename_with_format (path, EOG_CROP_FORMAT_PNG);
        format = EOG_CROP_FORMAT_PNG;
        if (g_strcmp0 (updated, path) != 0 && g_file_test (updated, G_FILE_TEST_EXISTS) &&
            !confirm_replace_path (plugin, updated)) {
          g_free (updated);
          g_object_unref (output);
          g_free (path);
          return EOG_EDITOR_EXPORT_CANCELLED;
        }
        g_free (path);
        path = updated;
      } else if (response != EOG_CROP_RESPONSE_JPEG) {
        g_object_unref (output);
        g_free (path);
        return EOG_EDITOR_EXPORT_CANCELLED;
      }
    }

    if (eog_crop_save_identifies_original (path, plugin->document.original_path)) {
      explain_original_protected (plugin);
      continue;
    }

    g_free (bytes);
    bytes = NULL;
    if (!eog_crop_save_encode_buffer (output, format, &bytes, &length, &error)) {
      show_save_error (plugin, error != NULL ? error->message : NULL);
      g_clear_error (&error);
      g_object_unref (output);
      g_free (path);
      return EOG_EDITOR_EXPORT_FAILED;
    }

    if (eog_crop_save_identifies_original (path, plugin->document.original_path)) {
      explain_original_protected (plugin);
      g_free (bytes);
      bytes = NULL;
      continue;
    }

    if (!eog_crop_save_write_bytes (path,
                                   (const guint8 *) bytes,
                                   length,
                                   NULL,
                                   plugin->document.original_path,
                                   &error)) {
      show_save_error (plugin, error != NULL ? error->message : NULL);
      g_clear_error (&error);
      g_free (bytes);
      g_free (path);
      g_object_unref (output);
      return EOG_EDITOR_EXPORT_FAILED;
    }
    break;
  }
  g_free (bytes);
  g_object_unref (output);
  output = NULL;

  if (apply_selection &&
      eog_crop_memory_should_store (EOG_CROP_REMEMBER_EXPORT,
                                   &plugin->session.selection,
                                   plugin->geom.image_width,
                                   plugin->geom.image_height))
    eog_crop_memory_remember (&plugin->session.selection);

  if (apply_selection) {
    eog_editor_sheet_apply_crop (plugin->sheet, &plugin->edit, &plugin->session.selection);
    release_pointer (plugin);
    plugin->panning = FALSE;
    eog_crop_session_enter (&plugin->session);
    absolute = eog_crop_edit_working (&plugin->edit);
  }
  eog_crop_document_commit_export (&plugin->document, &absolute);
  eog_editor_sheet_mark_saved (plugin->sheet);
  plugin->selection_was_restored = FALSE;

  if (apply_selection)
    present_edit (plugin);
  else
    refresh_status (plugin);
  update_idle_cursor (plugin, plugin->last_x, plugin->last_y);

  base = g_path_get_basename (path);
  feedback = g_strdup_printf (_("Saved as %s"), base);
  g_free (base);
  g_free (plugin->export_notice_text);
  plugin->export_notice_text = feedback;
  {
    GFile *exported = g_file_new_for_path (path);
    EogListStore *store = plugin->window != NULL ? eog_window_get_store (plugin->window) : NULL;
    EogImage *existing = find_store_image (store, exported);

    g_clear_object (&plugin->exported_file);
    plugin->exported_file = exported;
    plugin->export_replaced = existing != NULL;
    if (existing != NULL)
      g_object_unref (existing);
  }
  g_free (path);
  return EOG_EDITOR_EXPORT_SUCCEEDED;
}

static void dismiss_export_notice (EogCropPlugin *plugin);

static gboolean
reassert_export_notice (gpointer data)
{
  EogCropPlugin *plugin = data;

  plugin->export_notice_reassert_id = 0;
  if (!plugin->export_notice_active ||
      plugin->export_notice_bar == NULL ||
      plugin->export_notice_text == NULL)
    return G_SOURCE_REMOVE;

  if (plugin->export_notice_message_id != 0) {
    gtk_statusbar_remove (GTK_STATUSBAR (plugin->export_notice_bar),
                          plugin->export_notice_context_id,
                          plugin->export_notice_message_id);
  }
  plugin->export_notice_message_id =
    gtk_statusbar_push (GTK_STATUSBAR (plugin->export_notice_bar),
                        plugin->export_notice_context_id,
                        plugin->export_notice_text);
  return G_SOURCE_REMOVE;
}

static void
on_export_notice_pushed (GtkStatusbar *bar G_GNUC_UNUSED,
                         guint context_id,
                         const char *text G_GNUC_UNUSED,
                         EogCropPlugin *plugin)
{
  if (!plugin->export_notice_active || plugin->export_notice_text == NULL)
    return;
  if (plugin->export_notice_context_id != 0 && context_id == plugin->export_notice_context_id)
    return;
  if (plugin->export_notice_reassert_id == 0)
    plugin->export_notice_reassert_id = g_idle_add (reassert_export_notice, plugin);
}

static void
dismiss_export_notice (EogCropPlugin *plugin)
{
  gboolean window_dying;

  plugin->export_notice_active = FALSE;
  if (plugin->export_notice_id != 0) {
    g_source_remove (plugin->export_notice_id);
    plugin->export_notice_id = 0;
  }
  if (plugin->export_notice_reassert_id != 0) {
    g_source_remove (plugin->export_notice_reassert_id);
    plugin->export_notice_reassert_id = 0;
  }

  window_dying = plugin->window == NULL ||
                 gtk_widget_in_destruction (GTK_WIDGET (plugin->window));
  if (plugin->export_notice_bar != NULL) {
    if (!window_dying) {
      if (plugin->export_notice_pushed_id != 0)
        g_signal_handler_disconnect (plugin->export_notice_bar, plugin->export_notice_pushed_id);
      if (plugin->export_notice_message_id != 0) {
        gtk_statusbar_remove (GTK_STATUSBAR (plugin->export_notice_bar),
                              plugin->export_notice_context_id,
                              plugin->export_notice_message_id);
      }
    }
    plugin->export_notice_pushed_id = 0;
    g_object_remove_weak_pointer (G_OBJECT (plugin->export_notice_bar),
                                  (gpointer *) &plugin->export_notice_bar);
    plugin->export_notice_bar = NULL;
  }
  plugin->export_notice_message_id = 0;
  if (plugin->export_notice_label != NULL) {
    if (!window_dying)
      gtk_widget_destroy (plugin->export_notice_label);
    plugin->export_notice_label = NULL;
  }
  g_clear_pointer (&plugin->export_notice_text, g_free);
}

static gboolean
on_export_notice_timeout (gpointer data)
{
  EogCropPlugin *plugin = data;

  plugin->export_notice_id = 0;
  dismiss_export_notice (plugin);
  return G_SOURCE_REMOVE;
}

static void
present_export_notice (EogCropPlugin *plugin)
{
  GtkWidget *bar;
  GtkWidget *host;
  GtkWidget *view;
  char *text;
  gboolean bar_visible;

  if (plugin->export_notice_text == NULL || plugin->window == NULL)
    return;
  if (gtk_widget_in_destruction (GTK_WIDGET (plugin->window)))
    return;

  text = g_strdup (plugin->export_notice_text);
  dismiss_export_notice (plugin);
  plugin->export_notice_text = text;
  plugin->export_notice_active = TRUE;

  bar = eog_window_get_statusbar (plugin->window);
  bar_visible = bar != NULL &&
                gtk_widget_get_visible (bar) &&
                gtk_widget_get_allocated_height (bar) >= 2;
  if (bar_visible) {
    plugin->export_notice_bar = bar;
    g_object_add_weak_pointer (G_OBJECT (bar), (gpointer *) &plugin->export_notice_bar);
    plugin->export_notice_context_id =
      gtk_statusbar_get_context_id (GTK_STATUSBAR (bar), "eog-editor-export");
    plugin->export_notice_message_id =
      gtk_statusbar_push (GTK_STATUSBAR (bar),
                          plugin->export_notice_context_id,
                          plugin->export_notice_text);
    plugin->export_notice_pushed_id =
      g_signal_connect (bar, "text-pushed", G_CALLBACK (on_export_notice_pushed), plugin);
  } else {
    view = host_view (plugin);
    host = view != NULL ? toolbar_overlay_host (view) : NULL;
    if (host != NULL) {
      GtkWidget *label = gtk_label_new (plugin->export_notice_text);
      GtkStyleContext *context = gtk_widget_get_style_context (label);

      gtk_style_context_add_class (context, "editor-export-notice");
      gtk_style_context_add_provider (context,
                                      GTK_STYLE_PROVIDER (editor_tool_css ()),
                                      GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
      gtk_widget_set_halign (label, GTK_ALIGN_CENTER);
      gtk_widget_set_valign (label, GTK_ALIGN_END);
      gtk_widget_set_margin_bottom (label, 16);
      gtk_overlay_add_overlay (GTK_OVERLAY (host), label);
      gtk_overlay_set_overlay_pass_through (GTK_OVERLAY (host), label, TRUE);
      gtk_widget_show (label);
      plugin->export_notice_label = label;
    }
  }

  plugin->export_notice_id = g_timeout_add (3000, on_export_notice_timeout, plugin);
  editor_debug ("[Editor]", "export notice armed for 3 seconds");
}

static gboolean
run_export (EogCropPlugin *plugin, EogEditorExportCause cause)
{
  EogEditorExportOutcome outcome;
  EogEditorSessionAction action;

  if (plugin->text_editing)
    confirm_text_editing (plugin);
  if (plugin->save_in_progress || !plugin->crop_active || plugin->original_pixbuf == NULL)
    return FALSE;

  plugin->save_in_progress = TRUE;
  outcome = perform_export (plugin);
  plugin->save_in_progress = FALSE;

  if (cause == EOG_EDITOR_EXPORT_INDEPENDENT) {
    action = eog_editor_export_session_action (outcome, cause);
  } else {
    eog_editor_pending_begin (&plugin->pending_exit, cause);
    action = eog_editor_pending_resolve (&plugin->pending_exit, outcome);
  }

  editor_debug ("[Editor]", "export outcome %d session action %d", (int) outcome, (int) action);
  if (outcome == EOG_EDITOR_EXPORT_SUCCEEDED)
    present_export_notice (plugin);

  if (action == EOG_EDITOR_SESSION_LEAVE) {
    plugin->restore_host_view = FALSE;
    eog_crop_plugin_leave (plugin);
    begin_export_navigation (plugin);
  } else if (plugin->crop_active && plugin->overlay != NULL) {
    g_clear_object (&plugin->exported_file);
    plugin->export_replaced = FALSE;
    gtk_widget_grab_focus (plugin->overlay);
  }

  return outcome == EOG_EDITOR_EXPORT_SUCCEEDED;
}

static gboolean
confirm_leave (EogCropPlugin *plugin, EogEditorExportCause cause)
{
  GtkWidget *dialog;
  GtkWidget *save_button;
  gint response;

  if (!plugin->crop_active || !session_is_dirty (plugin))
    return TRUE;
  if (plugin->window == NULL || gtk_widget_in_destruction (GTK_WIDGET (plugin->window)))
    return TRUE;

  dialog = question_dialog (plugin,
                            _("Save a copy of your changes?"),
                            _("Your crop changes have not been exported."));
  gtk_dialog_add_button (GTK_DIALOG (dialog), _("_Cancel"), GTK_RESPONSE_CANCEL);
  gtk_dialog_add_button (GTK_DIALOG (dialog), _("_Discard"), EOG_CROP_RESPONSE_DISCARD);
  save_button = gtk_dialog_add_button (GTK_DIALOG (dialog), _("Save _As…"), EOG_CROP_RESPONSE_SAVE_AS);
  gtk_style_context_add_class (gtk_widget_get_style_context (save_button), "suggested-action");
  gtk_dialog_set_default_response (GTK_DIALOG (dialog), GTK_RESPONSE_CANCEL);
  response = gtk_dialog_run (GTK_DIALOG (dialog));
  gtk_widget_destroy (dialog);

  if (response == EOG_CROP_RESPONSE_DISCARD)
    return TRUE;
  if (response == EOG_CROP_RESPONSE_SAVE_AS)
    return run_export (plugin, cause);
  return FALSE;
}

static void
return_edit_focus (EogCropPlugin *plugin)
{
  if (plugin->crop_active && plugin->overlay != NULL)
    gtk_widget_grab_focus (plugin->overlay);
}

static gboolean
run_crop_menu_action (gpointer data)
{
  EogCropPlugin *plugin = ((gpointer *) data)[0];
  int action = GPOINTER_TO_INT (((gpointer *) data)[1]);

  g_free (data);
  if (plugin->crop_active) {
    switch (action) {
      case 1:
        apply_crop (plugin);
        break;
      case 2:
        undo_crop (plugin);
        break;
      case 3:
        redo_crop (plugin);
        break;
      case 4:
        copy_pixels (plugin);
        break;
      case 5:
        release_pointer (plugin);
        eog_crop_session_select_all (&plugin->session,
                                     plugin->geom.image_width,
                                     plugin->geom.image_height);
        refresh_status (plugin);
        invalidate_all (plugin);
        update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
        break;
      case 7:
        run_export (plugin, EOG_EDITOR_EXPORT_INDEPENDENT);
        break;
      case 8:
        if (confirm_leave (plugin, EOG_EDITOR_EXPORT_PENDING_LEAVE))
          eog_crop_plugin_leave (plugin);
        break;
      default:
        break;
    }
    return_edit_focus (plugin);
  }
  g_object_unref (plugin);
  return G_SOURCE_REMOVE;
}

static void
on_crop_menu_activate (GtkMenuItem *item, EogCropPlugin *plugin)
{
  gpointer *request = g_new (gpointer, 2);

  /* Run after the menu closes so a dialog cannot destroy the item
   * while its activate handler is still on the stack. */
  request[0] = g_object_ref (plugin);
  request[1] = g_object_get_data (G_OBJECT (item), "crop-action");
  g_idle_add (run_crop_menu_action, request);
}

static GtkWidget *
crop_menu_item (EogCropPlugin *plugin, const char *label, int action, gboolean sensitive)
{
  GtkWidget *item = gtk_menu_item_new_with_mnemonic (label);

  gtk_widget_set_sensitive (item, sensitive);
  g_object_set_data (G_OBJECT (item), "crop-action", GINT_TO_POINTER (action));
  g_signal_connect (item, "activate", G_CALLBACK (on_crop_menu_activate), plugin);
  return item;
}

static gboolean
destroy_menu_idle (gpointer menu)
{
  gtk_widget_destroy (menu);
  g_object_unref (menu);
  return G_SOURCE_REMOVE;
}

static void
schedule_menu_destroy (GtkWidget *menu, gpointer unused G_GNUC_UNUSED)
{
  g_signal_handlers_disconnect_by_func (menu, (gpointer) schedule_menu_destroy, NULL);
  g_idle_add (destroy_menu_idle, menu);
}

static void
popup_crop_menu (EogCropPlugin *plugin, GdkEvent *event)
{
  GtkWidget *menu;
  gboolean entire = FALSE;

  if (!plugin->crop_active || plugin->overlay == NULL)
    return;
  if (plugin->session.has_selection)
    entire = eog_crop_edit_selection_is_entire (&plugin->edit, &plugin->session.selection);

  menu = gtk_menu_new ();
  gtk_menu_attach_to_widget (GTK_MENU (menu), plugin->overlay, NULL);
  gtk_menu_shell_append (GTK_MENU_SHELL (menu),
                         crop_menu_item (plugin, _("_Apply Crop"), 1,
                                         plugin->session.has_selection && !entire));
  gtk_menu_shell_append (GTK_MENU_SHELL (menu),
                         crop_menu_item (plugin, _("_Undo"), 2, eog_crop_edit_can_undo (&plugin->edit)));
  gtk_menu_shell_append (GTK_MENU_SHELL (menu),
                         crop_menu_item (plugin, _("_Redo"), 3, eog_crop_edit_can_redo (&plugin->edit)));
  gtk_menu_shell_append (GTK_MENU_SHELL (menu), gtk_separator_menu_item_new ());
  gtk_menu_shell_append (GTK_MENU_SHELL (menu),
                         crop_menu_item (plugin, _("_Copy"), 4, plugin->original_pixbuf != NULL));
  gtk_menu_shell_append (GTK_MENU_SHELL (menu),
                         crop_menu_item (plugin, _("Select _All"), 5, TRUE));
  gtk_menu_shell_append (GTK_MENU_SHELL (menu), gtk_separator_menu_item_new ());
  gtk_menu_shell_append (GTK_MENU_SHELL (menu),
                         crop_menu_item (plugin, _("Save _As…"), 7, plugin->original_pixbuf != NULL));
  gtk_menu_shell_append (GTK_MENU_SHELL (menu), gtk_separator_menu_item_new ());
  gtk_menu_shell_append (GTK_MENU_SHELL (menu),
                         crop_menu_item (plugin, _("_Exit Crop Mode"), 8, TRUE));
  gtk_widget_show_all (menu);
  g_object_ref_sink (menu);
  g_signal_connect (menu, "deactivate", G_CALLBACK (schedule_menu_destroy), NULL);
  if (event != NULL)
    gtk_menu_popup_at_pointer (GTK_MENU (menu), event);
  else
    gtk_menu_popup_at_widget (GTK_MENU (menu),
                              plugin->overlay,
                              GDK_GRAVITY_CENTER,
                              GDK_GRAVITY_NORTH_WEST,
                              NULL);
}

static void
forward_hooked_action (EogCropPlugin *plugin, int index, GVariant *parameter)
{
  GAction *original;

  if (index < 0 || index >= EOG_CROP_HOOK_COUNT)
    return;

  original = plugin->replaced_action[index];
  if (original == NULL)
    return;

  g_object_ref (original);
  unhook_window_actions (plugin);
  g_action_activate (original, parameter);
  g_object_unref (original);
  if (plugin->crop_active)
    hook_window_actions (plugin);
}

static void
on_replaced_action (GSimpleAction *action, GVariant *parameter, EogCropPlugin *plugin)
{
  int index;

  for (index = 0; index < EOG_CROP_HOOK_COUNT; index++) {
    if (plugin->crop_action[index] == action)
      break;
  }
  if (index >= EOG_CROP_HOOK_COUNT || !plugin->crop_active)
    return;

  if (index == EOG_CROP_HOOK_SAVE || index == EOG_CROP_HOOK_SAVE_AS) {
    run_export (plugin, EOG_EDITOR_EXPORT_INDEPENDENT);
    return;
  }

  if (session_is_dirty (plugin)) {
    GAction *original;
    EogEditorExportCause cause = EOG_EDITOR_EXPORT_PENDING_LEAVE;

    if (index == EOG_CROP_HOOK_CLOSE)
      cause = EOG_EDITOR_EXPORT_PENDING_CLOSE;
    else if (index == EOG_CROP_HOOK_PREVIOUS || index == EOG_CROP_HOOK_NEXT ||
             index == EOG_CROP_HOOK_FIRST || index == EOG_CROP_HOOK_LAST ||
             index == EOG_CROP_HOOK_RANDOM)
      cause = EOG_EDITOR_EXPORT_PENDING_NAVIGATION;

    if (!confirm_leave (plugin, cause))
      return;
    plugin->restore_host_view = FALSE;
    original = plugin->replaced_action[index];
    if (original != NULL)
      g_object_ref (original);
    eog_crop_plugin_leave (plugin);
    if (original != NULL) {
      g_action_activate (original, parameter);
      g_object_unref (original);
    }
    return;
  }

  if (index == EOG_CROP_HOOK_ROTATE_90 || index == EOG_CROP_HOOK_ROTATE_270) {
    forward_hooked_action (plugin, index, parameter);
    return;
  }

  forward_hooked_action (plugin, index, parameter);
}

static void
hook_window_actions (EogCropPlugin *plugin)
{
  GActionMap *map;
  int index;

  if (plugin->window == NULL || !G_IS_ACTION_MAP (plugin->window))
    return;

  map = G_ACTION_MAP (plugin->window);
  for (index = 0; index < EOG_CROP_HOOK_COUNT; index++) {
    GAction *existing;
    GSimpleAction *replacement;
    gboolean enabled;

    if (plugin->crop_action[index] != NULL)
      continue;

    existing = g_action_map_lookup_action (map, crop_hook_names[index]);
    if (existing == NULL)
      continue;

    g_object_ref (existing);
    g_action_map_remove_action (map, crop_hook_names[index]);
    replacement = g_simple_action_new (crop_hook_names[index], g_action_get_parameter_type (existing));
    enabled = g_action_get_enabled (existing);
    if (index == EOG_CROP_HOOK_SAVE || index == EOG_CROP_HOOK_SAVE_AS)
      enabled = TRUE;
    g_simple_action_set_enabled (replacement, enabled);
    g_signal_connect (replacement, "activate", G_CALLBACK (on_replaced_action), plugin);
    g_action_map_add_action (map, G_ACTION (replacement));
    plugin->replaced_action[index] = existing;
    plugin->crop_action[index] = replacement;
  }
}

static void
unhook_window_actions (EogCropPlugin *plugin)
{
  GActionMap *map = NULL;
  int index;

  if (plugin->window != NULL && G_IS_ACTION_MAP (plugin->window))
    map = G_ACTION_MAP (plugin->window);

  for (index = 0; index < EOG_CROP_HOOK_COUNT; index++) {
    if (map != NULL && plugin->crop_action[index] != NULL)
      g_action_map_remove_action (map, crop_hook_names[index]);
    g_clear_object (&plugin->crop_action[index]);
    if (map != NULL && plugin->replaced_action[index] != NULL)
      g_action_map_add_action (map, plugin->replaced_action[index]);
    g_clear_object (&plugin->replaced_action[index]);
  }
}

static void
on_apply_clicked (GtkButton *button G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  apply_crop (plugin);
}

static void
on_undo_clicked (GtkButton *button G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  undo_crop (plugin);
}

static void
on_redo_clicked (GtkButton *button G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  redo_crop (plugin);
}

static void
on_save_as_clicked (GtkButton *button G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  run_export (plugin, EOG_EDITOR_EXPORT_INDEPENDENT);
}

static gboolean
on_delete_event (GtkWidget *widget, GdkEvent *event G_GNUC_UNUSED, EogCropPlugin *plugin)
{
  if (!plugin->crop_active || !session_is_dirty (plugin))
    return FALSE;
  if (gtk_widget_in_destruction (widget))
    return FALSE;
  if (!confirm_leave (plugin, EOG_EDITOR_EXPORT_PENDING_CLOSE))
    return TRUE;

  eog_crop_plugin_leave (plugin);
  return FALSE;
}

static gboolean
on_key_release (GtkWidget *widget G_GNUC_UNUSED, GdkEventKey *event, EogCropPlugin *plugin)
{
  if (!plugin->crop_active)
    return FALSE;
  if (focus_is_editable (plugin))
    return FALSE;
  if (event->keyval != GDK_KEY_Shift_L && event->keyval != GDK_KEY_Shift_R)
    return FALSE;
  if (plugin->line_gesture)
    update_line_drag (plugin, plugin->last_x, plugin->last_y, FALSE);
  if (plugin->rect_gesture)
    update_rect_drag (plugin, plugin->last_x, plugin->last_y, FALSE);
  if (plugin->ellipse_gesture)
    update_ellipse_drag (plugin, plugin->last_x, plugin->last_y, FALSE);
  if (plugin->pencil_gesture)
    update_pencil_drag (plugin, plugin->last_x, plugin->last_y, FALSE);
  return plugin->line_gesture || plugin->rect_gesture || plugin->ellipse_gesture || plugin->pencil_gesture;
}

static gboolean
on_key (GtkWidget *widget G_GNUC_UNUSED, GdkEventKey *event, EogCropPlugin *plugin)
{
  guint mods;
  int step;
  int dx = 0;
  int dy = 0;
  gboolean arrow;
  gboolean control;

  if (!plugin->crop_active)
    return FALSE;
  if (plugin->eyedropper_active)
    return eyedropper_key (plugin, event);
  if (focus_is_editable (plugin))
    return FALSE;

  if (event->keyval == GDK_KEY_Escape) {
    EogEditorEscapeAction action;

    action = eog_editor_escape_action (plugin->tools.popover_open,
                                       plugin->line_gesture || plugin->preview_active ||
                                       plugin->rect_gesture || plugin->rect_preview_active ||
                                       plugin->ellipse_gesture || plugin->ellipse_preview_active ||
                                       plugin->pencil_gesture || plugin->pencil_preview_active ||
                                       plugin->text_gesture || plugin->text_preview_active ||
                                       plugin->text_editing,
                                       plugin->have_line_selected || plugin->have_rect_selected ||
                                       plugin->have_ellipse_selected || plugin->have_pencil_selected ||
                                       plugin->have_text_selected,
                                       plugin->session.has_selection ||
                                       eog_crop_phase_is_dragging (plugin->session.phase),
                                       plugin->tools.active);
    if (action == EOG_EDITOR_ESCAPE_POPOVER) {
      eog_editor_tools_escape (&plugin->tools);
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
      return TRUE;
    }
    if (action == EOG_EDITOR_ESCAPE_CANCEL) {
      cancel_line_gesture (plugin);
      cancel_rect_gesture (plugin);
      cancel_ellipse_gesture (plugin);
      cancel_pencil_gesture (plugin);
      cancel_text_gesture (plugin);
      if (plugin->text_editing)
        cancel_text_editing (plugin);
      refresh_status (plugin);
      update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
      return TRUE;
    }
    if (action == EOG_EDITOR_ESCAPE_CLEAR_OBJECT) {
      commit_line_style (plugin);
      commit_rect_style (plugin);
      commit_ellipse_style (plugin);
      commit_pencil_style (plugin);
      commit_text_style (plugin);
      plugin->have_line_selected = FALSE;
      plugin->have_rect_selected = FALSE;
      plugin->have_ellipse_selected = FALSE;
      plugin->have_pencil_selected = FALSE;
      plugin->have_text_selected = FALSE;
      refresh_status (plugin);
      invalidate_all (plugin);
      update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
      return TRUE;
    }
    if (action == EOG_EDITOR_ESCAPE_CLEAR_CROP) {
      release_pointer (plugin);
      plugin->panning = FALSE;
      eog_crop_session_enter (&plugin->session);
      plugin->selection_was_restored = FALSE;
      refresh_status (plugin);
      invalidate_all (plugin);
      update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
      return TRUE;
    }
    if (action == EOG_EDITOR_ESCAPE_SELECT) {
      activate_tool (plugin, EOG_EDITOR_TOOL_SELECT, EOG_EDITOR_TOOL_PRIMARY);
      return TRUE;
    }
    if (!confirm_leave (plugin, EOG_EDITOR_EXPORT_PENDING_LEAVE))
      return TRUE;
    eog_crop_plugin_leave (plugin);
    return TRUE;
  }

  if (event->keyval == GDK_KEY_Return || event->keyval == GDK_KEY_KP_Enter) {
    if (tool_is_crop (plugin))
      apply_crop (plugin);
    return TRUE;
  }

  if ((plugin->line_gesture || plugin->rect_gesture || plugin->ellipse_gesture || plugin->pencil_gesture || plugin->text_gesture) &&
      (event->keyval == GDK_KEY_Shift_L || event->keyval == GDK_KEY_Shift_R)) {
    gboolean released = event->type == GDK_KEY_RELEASE;
    if (plugin->line_gesture)
      update_line_drag (plugin, plugin->last_x, plugin->last_y, !released);
    if (plugin->rect_gesture)
      update_rect_drag (plugin, plugin->last_x, plugin->last_y, !released);
    if (plugin->ellipse_gesture)
      update_ellipse_drag (plugin, plugin->last_x, plugin->last_y, !released);
    if (plugin->pencil_gesture)
      update_pencil_drag (plugin, plugin->last_x, plugin->last_y, !released);
    if (plugin->text_gesture)
      update_text_drag (plugin, plugin->last_x, plugin->last_y, !released);
    return TRUE;
  }

  mods = event->state & gtk_accelerator_get_default_mod_mask ();
  control = (mods & GDK_CONTROL_MASK) != 0 &&
            (mods & (GDK_MOD1_MASK | GDK_SUPER_MASK)) == 0;
  if (!control && (event->keyval == GDK_KEY_v || event->keyval == GDK_KEY_V)) {
    activate_tool (plugin, EOG_EDITOR_TOOL_SELECT, EOG_EDITOR_TOOL_PRIMARY);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_c || event->keyval == GDK_KEY_C)) {
    activate_tool (plugin, EOG_EDITOR_TOOL_CROP, EOG_EDITOR_TOOL_PRIMARY);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_l || event->keyval == GDK_KEY_L)) {
    activate_tool (plugin, EOG_EDITOR_TOOL_LINE, EOG_EDITOR_TOOL_PRIMARY);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_r || event->keyval == GDK_KEY_R)) {
    activate_tool (plugin, EOG_EDITOR_TOOL_RECTANGLE, EOG_EDITOR_TOOL_PRIMARY);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_o || event->keyval == GDK_KEY_O)) {
    activate_tool (plugin, EOG_EDITOR_TOOL_ELLIPSE, EOG_EDITOR_TOOL_PRIMARY);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_p || event->keyval == GDK_KEY_P)) {
    activate_tool (plugin, EOG_EDITOR_TOOL_PENCIL, EOG_EDITOR_TOOL_PRIMARY);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_t || event->keyval == GDK_KEY_T)) {
    activate_tool (plugin, EOG_EDITOR_TOOL_TEXT, EOG_EDITOR_TOOL_PRIMARY);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_Delete || event->keyval == GDK_KEY_KP_Delete) &&
      eog_editor_tool_manipulates (plugin->tools.active) && plugin->have_text_selected &&
      !plugin->text_editing) {
    commit_text_style (plugin);
    eog_editor_sheet_delete_text (plugin->sheet, &plugin->edit, plugin->selected_text);
    plugin->have_text_selected = FALSE;
    plugin->text_style_pending = FALSE;
    eog_editor_text_clear (&plugin->text_style_before);
    refresh_status (plugin);
    invalidate_all (plugin);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_Delete || event->keyval == GDK_KEY_KP_Delete) &&
      eog_editor_tool_manipulates (plugin->tools.active) && plugin->have_pencil_selected) {
    commit_pencil_style (plugin);
    eog_editor_sheet_delete_pencil (plugin->sheet, &plugin->edit, plugin->selected_pencil);
    plugin->have_pencil_selected = FALSE;
    plugin->pencil_style_pending = FALSE;
    refresh_status (plugin);
    invalidate_all (plugin);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_Delete || event->keyval == GDK_KEY_KP_Delete) &&
      eog_editor_tool_manipulates (plugin->tools.active) && plugin->have_ellipse_selected) {
    commit_ellipse_style (plugin);
    eog_editor_sheet_delete_ellipse (plugin->sheet, &plugin->edit, plugin->selected_ellipse);
    plugin->have_ellipse_selected = FALSE;
    plugin->ellipse_style_pending = FALSE;
    refresh_status (plugin);
    invalidate_all (plugin);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_Delete || event->keyval == GDK_KEY_KP_Delete) &&
      eog_editor_tool_manipulates (plugin->tools.active) && plugin->have_rect_selected) {
    commit_rect_style (plugin);
    eog_editor_sheet_delete_rect (plugin->sheet, &plugin->edit, plugin->selected_rect);
    plugin->have_rect_selected = FALSE;
    plugin->rect_style_pending = FALSE;
    refresh_status (plugin);
    invalidate_all (plugin);
    return TRUE;
  }
  if (!control && (event->keyval == GDK_KEY_Delete || event->keyval == GDK_KEY_KP_Delete) &&
      eog_editor_tool_manipulates (plugin->tools.active) && plugin->have_line_selected) {
    eog_editor_sheet_delete_line (plugin->sheet, &plugin->edit, plugin->selected_line);
    plugin->have_line_selected = FALSE;
    refresh_status (plugin);
    invalidate_all (plugin);
    return TRUE;
  }
  if (control && (event->keyval == GDK_KEY_s || event->keyval == GDK_KEY_S)) {
    run_export (plugin, EOG_EDITOR_EXPORT_INDEPENDENT);
    return TRUE;
  }
  if (event->keyval == GDK_KEY_Menu ||
      (event->keyval == GDK_KEY_F10 && (mods & GDK_SHIFT_MASK) != 0)) {
    popup_crop_menu (plugin, NULL);
    return TRUE;
  }
  if (control && (event->keyval == GDK_KEY_z || event->keyval == GDK_KEY_Z)) {
    if ((mods & GDK_SHIFT_MASK) != 0)
      redo_crop (plugin);
    else
      undo_crop (plugin);
    return TRUE;
  }
  if (control && (event->keyval == GDK_KEY_y || event->keyval == GDK_KEY_Y)) {
    redo_crop (plugin);
    return TRUE;
  }
  if (control && (mods & GDK_SHIFT_MASK) == 0 &&
      (event->keyval == GDK_KEY_c || event->keyval == GDK_KEY_C)) {
    copy_pixels (plugin);
    return TRUE;
  }
  if (control && (mods & GDK_SHIFT_MASK) == 0 &&
      (event->keyval == GDK_KEY_a || event->keyval == GDK_KEY_A) &&
      tool_is_crop (plugin)) {
    release_pointer (plugin);
    if (!eog_crop_session_select_all (&plugin->session,
                                      plugin->geom.image_width,
                                      plugin->geom.image_height))
      return TRUE;
    refresh_status (plugin);
    invalidate_all (plugin);
    update_idle_cursor (plugin, plugin->last_x, plugin->last_y);
    return TRUE;
  }

  arrow = event->keyval == GDK_KEY_Left || event->keyval == GDK_KEY_KP_Left ||
          event->keyval == GDK_KEY_Right || event->keyval == GDK_KEY_KP_Right ||
          event->keyval == GDK_KEY_Up || event->keyval == GDK_KEY_KP_Up ||
          event->keyval == GDK_KEY_Down || event->keyval == GDK_KEY_KP_Down;
  if (arrow && eog_editor_tool_manipulates (plugin->tools.active) &&
      (plugin->have_line_selected || plugin->have_rect_selected ||
       plugin->have_ellipse_selected || plugin->have_pencil_selected || plugin->have_text_selected)) {
    if ((mods & (GDK_CONTROL_MASK | GDK_MOD1_MASK)) != 0)
      return FALSE;
    step = (mods & GDK_SHIFT_MASK) != 0 ? 10 : 1;
    if (event->keyval == GDK_KEY_Left || event->keyval == GDK_KEY_KP_Left)
      dx = -step;
    else if (event->keyval == GDK_KEY_Right || event->keyval == GDK_KEY_KP_Right)
      dx = step;
    else if (event->keyval == GDK_KEY_Up || event->keyval == GDK_KEY_KP_Up)
      dy = -step;
    else
      dy = step;
    if (plugin->have_pencil_selected)
      nudge_selected_pencil (plugin, dx, dy);
    if (plugin->have_text_selected)
      nudge_selected_text (plugin, dx, dy);
    else if (plugin->have_ellipse_selected)
      nudge_selected_ellipse (plugin, dx, dy);
    else if (plugin->have_rect_selected)
      nudge_selected_rect (plugin, dx, dy);
    else
      nudge_selected_line (plugin, dx, dy);
    return TRUE;
  }
  if (!arrow || !tool_is_crop (plugin))
    return FALSE;
  if (focus_is_editable (plugin))
    return FALSE;
  if ((mods & (GDK_CONTROL_MASK | GDK_MOD1_MASK)) != 0)
    return FALSE;
  if (!plugin->session.has_selection && !eog_crop_phase_is_dragging (plugin->session.phase)) {
    if (editing_surface_active (plugin))
      return TRUE;
    return FALSE;
  }
  if (eog_crop_phase_is_dragging (plugin->session.phase))
    return TRUE;

  step = (mods & GDK_SHIFT_MASK) != 0 ? 10 : 1;
  if (event->keyval == GDK_KEY_Left || event->keyval == GDK_KEY_KP_Left)
    dx = -step;
  else if (event->keyval == GDK_KEY_Right || event->keyval == GDK_KEY_KP_Right)
    dx = step;
  else if (event->keyval == GDK_KEY_Up || event->keyval == GDK_KEY_KP_Up)
    dy = -step;
  else
    dy = step;

  if (!eog_crop_session_nudge (&plugin->session, dx, dy,
                               plugin->geom.image_width,
                               plugin->geom.image_height))
    return TRUE;

  if (eog_crop_memory_should_store (EOG_CROP_REMEMBER_NUDGE,
                                   &plugin->session.selection,
                                   plugin->geom.image_width,
                                   plugin->geom.image_height))
    eog_crop_memory_remember (&plugin->session.selection);
  plugin->selection_was_restored = FALSE;
  refresh_status (plugin);
  invalidate_all (plugin);
  return TRUE;
}

static void
on_overlay_realize (GtkWidget *widget, EogCropPlugin *plugin)
{
  GdkWindow *window;
  GdkDisplay *display;
  GdkDevice *device;
  gint x = 0;
  gint y = 0;

  window = gtk_widget_get_window (widget);
  if (window == NULL)
    return;

  display = gtk_widget_get_display (widget);
  device = gdk_seat_get_pointer (gdk_display_get_default_seat (display));
  if (gdk_window_get_device_position (window, device, &x, &y, NULL) != NULL)
    pointer_moved (plugin, x, y);
  else
    apply_cursor (plugin,
                  (tool_is_line (plugin) || tool_is_rectangle (plugin))
                  ? EOG_CROP_CURSOR_CROSSHAIR
                  : EOG_CROP_CURSOR_ARROW);
}

static GdkCursor *
load_cursor (GdkDisplay *display, const char *name, GdkCursorType fallback)
{
  GdkCursor *cursor;

  cursor = gdk_cursor_new_from_name (display, name);
  if (cursor == NULL)
    cursor = gdk_cursor_new_for_display (display, fallback);
  return cursor;
}

static void
load_cursors (EogCropPlugin *plugin)
{
  GdkDisplay *display = gtk_widget_get_display (GTK_WIDGET (plugin->window));

  plugin->cursors[EOG_CROP_CURSOR_DEFAULT] = NULL;
  plugin->cursors[EOG_CROP_CURSOR_CROSSHAIR] = load_cursor (display, "crosshair", GDK_CROSSHAIR);
  plugin->cursors[EOG_CROP_CURSOR_MOVE] = load_cursor (display, "move", GDK_FLEUR);
  plugin->cursors[EOG_CROP_CURSOR_NS] = load_cursor (display, "ns-resize", GDK_SB_V_DOUBLE_ARROW);
  plugin->cursors[EOG_CROP_CURSOR_EW] = load_cursor (display, "ew-resize", GDK_SB_H_DOUBLE_ARROW);
  plugin->cursors[EOG_CROP_CURSOR_NWSE] = load_cursor (display, "nwse-resize", GDK_TOP_LEFT_CORNER);
  plugin->cursors[EOG_CROP_CURSOR_NESW] = load_cursor (display, "nesw-resize", GDK_TOP_RIGHT_CORNER);
  plugin->cursors[EOG_CROP_CURSOR_ARROW] = load_cursor (display, "default", GDK_LEFT_PTR);
  plugin->cursor_kind = -1;
}

static void
clear_cursors (EogCropPlugin *plugin)
{
  int index;

  if (plugin->overlay != NULL) {
    GdkWindow *window = gtk_widget_get_window (plugin->overlay);
    if (window != NULL)
      gdk_window_set_cursor (window, NULL);
  }

  for (index = 0; index < EOG_CROP_CURSOR_COUNT; index++)
    g_clear_object (&plugin->cursors[index]);
  plugin->cursor_kind = -1;
}

static void
prepare_layouts (EogCropPlugin *plugin)
{
  PangoFontDescription *ruler_font;
  PangoFontDescription *label_font;

  plugin->label_layout = gtk_widget_create_pango_layout (plugin->overlay, "");
  plugin->notice_layout = gtk_widget_create_pango_layout (plugin->overlay, "");
  plugin->ruler_layout = gtk_widget_create_pango_layout (plugin->overlay, "");

  label_font = pango_font_description_new ();
  pango_font_description_set_family (label_font, "Sans");
  pango_font_description_set_absolute_size (label_font, 11 * PANGO_SCALE);
  pango_layout_set_font_description (plugin->label_layout, label_font);
  pango_layout_set_font_description (plugin->notice_layout, label_font);
  pango_font_description_free (label_font);

  ruler_font = pango_font_description_new ();
  pango_font_description_set_family (ruler_font, "Sans");
  pango_font_description_set_absolute_size (ruler_font, 8 * PANGO_SCALE);
  pango_layout_set_font_description (plugin->ruler_layout, ruler_font);
  pango_font_description_free (ruler_font);
}

static void
restore_margins (EogCropPlugin *plugin)
{
  GtkWidget *view;

  if (!plugin->margins_active || plugin->window == NULL) {
    plugin->margins_active = FALSE;
    return;
  }

  view = eog_window_get_view (plugin->window);
  if (view != NULL) {
    gtk_widget_set_margin_bottom (view, plugin->saved_margin_bottom);
    gtk_widget_set_margin_end (view, plugin->saved_margin_end);
  }
  plugin->margins_active = FALSE;
}

static void
detach_rulers (EogCropPlugin *plugin)
{
  if (plugin->ruler_host != NULL) {
    disconnect_handler (plugin->ruler_host, &plugin->ruler_draw_id);
    g_object_remove_weak_pointer (G_OBJECT (plugin->ruler_host),
                                  (gpointer *) &plugin->ruler_host);
    plugin->ruler_host = NULL;
  }
  plugin->ruler_draw_id = 0;
  plugin->ruler_area_valid = FALSE;
  restore_margins (plugin);
}

static void
attach_rulers (EogCropPlugin *plugin, GtkWidget *view)
{
  GtkWidget *host;

  host = gtk_widget_get_parent (view);
  if (host == NULL) {
    g_warning ("Editor: the image view has no parent; rulers were not added");
    return;
  }

  plugin->saved_margin_bottom = gtk_widget_get_margin_bottom (view);
  plugin->saved_margin_end = gtk_widget_get_margin_end (view);
  gtk_widget_set_margin_bottom (view, plugin->saved_margin_bottom + EOG_CROP_RULER_THICKNESS);
  gtk_widget_set_margin_end (view, plugin->saved_margin_end + EOG_CROP_RULER_THICKNESS);
  plugin->margins_active = TRUE;

  plugin->ruler_host = host;
  g_object_add_weak_pointer (G_OBJECT (host), (gpointer *) &plugin->ruler_host);
  plugin->ruler_draw_id = g_signal_connect_after (host, "draw", G_CALLBACK (on_ruler_draw), plugin);
}

static gboolean
image_is_header_bar (GtkWidget *widget)
{
  GType handy_header_bar;

  handy_header_bar = hdy_header_bar_get_type ();
  if (handy_header_bar != G_TYPE_INVALID &&
      G_TYPE_CHECK_INSTANCE_TYPE (widget, handy_header_bar))
    return TRUE;

  return GTK_IS_HEADER_BAR (widget);
}

/*
 * EOG 45.3 keeps its HdyHeaderBar as a child of the window box. It is not
 * installed with gtk_window_set_titlebar(), so the search is by type rather
 * than by child index. This is the only place that depends on that layout.
 */
static GtkWidget *
find_header_bar (GtkWidget *widget)
{
  GList *children;
  GList *link;

  if (widget == NULL)
    return NULL;

  if (image_is_header_bar (widget))
    return widget;

  if (!GTK_IS_CONTAINER (widget))
    return NULL;

  children = gtk_container_get_children (GTK_CONTAINER (widget));
  for (link = children; link != NULL; link = link->next) {
    GtkWidget *found = find_header_bar (link->data);
    if (found != NULL) {
      g_list_free (children);
      return found;
    }
  }

  g_list_free (children);
  return NULL;
}

static void
pack_header_button (GtkWidget *header_bar, GtkWidget *button)
{
  GType handy_header_bar;

  handy_header_bar = hdy_header_bar_get_type ();
  if (handy_header_bar != G_TYPE_INVALID &&
      G_TYPE_CHECK_INSTANCE_TYPE (header_bar, handy_header_bar)) {
    hdy_header_bar_pack_end (header_bar, button);
    return;
  }

  if (GTK_IS_HEADER_BAR (header_bar)) {
    gtk_header_bar_pack_end (GTK_HEADER_BAR (header_bar), button);
    return;
  }

  gtk_container_add (GTK_CONTAINER (header_bar), button);
}

static GdkPixbuf *
fallback_crop_icon (int scale)
{
  const int size = 16 * MAX (scale, 1);
  cairo_surface_t *surface;
  cairo_t *cr;
  GdkPixbuf *pixbuf;
  const double inset = 3.0 * scale;
  const double arm = 5.0 * scale;

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, size, size);
  cr = cairo_create (surface);
  cairo_set_source_rgba (cr, 0.15, 0.15, 0.15, 1.0);
  cairo_set_line_width (cr, MAX (1.0, scale));
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_SQUARE);

  cairo_move_to (cr, inset, inset + arm);
  cairo_line_to (cr, inset, inset);
  cairo_line_to (cr, inset + arm, inset);

  cairo_move_to (cr, size - inset - arm, inset);
  cairo_line_to (cr, size - inset, inset);
  cairo_line_to (cr, size - inset, inset + arm);

  cairo_move_to (cr, inset, size - inset - arm);
  cairo_line_to (cr, inset, size - inset);
  cairo_line_to (cr, inset + arm, size - inset);

  cairo_move_to (cr, size - inset - arm, size - inset);
  cairo_line_to (cr, size - inset, size - inset);
  cairo_line_to (cr, size - inset, size - inset - arm);
  cairo_stroke (cr);

  pixbuf = gdk_pixbuf_get_from_surface (surface, 0, 0, size, size);
  cairo_destroy (cr);
  cairo_surface_destroy (surface);
  return pixbuf;
}

static GtkWidget *
crop_button_image (GtkWidget *reference)
{
  GtkIconTheme *theme;
  const gchar *icon_names[] = { "image-crop-symbolic", "crop-symbolic", NULL };
  guint index;

  theme = gtk_icon_theme_get_for_screen (gtk_widget_get_screen (reference));
  for (index = 0; icon_names[index] != NULL; index++) {
    if (gtk_icon_theme_has_icon (theme, icon_names[index]))
      return gtk_image_new_from_icon_name (icon_names[index], GTK_ICON_SIZE_BUTTON);
  }

  {
    GdkPixbuf *pixbuf = fallback_crop_icon (gtk_widget_get_scale_factor (reference));
    GtkWidget *image = gtk_image_new_from_pixbuf (pixbuf);
    g_object_unref (pixbuf);
    return image;
  }
}

static void
on_crop_toggled (GtkToggleButton *button, EogCropPlugin *plugin)
{
  if (plugin->updating_button)
    return;

  if (gtk_toggle_button_get_active (button)) {
    if (!image_is_valid (plugin)) {
      set_button_active (plugin, FALSE);
      return;
    }
    eog_crop_plugin_enter (plugin);
    return;
  }

  if (plugin->crop_active) {
    if (plugin->window != NULL && gtk_widget_in_destruction (GTK_WIDGET (plugin->window))) {
      eog_crop_plugin_leave (plugin);
      return;
    }
    if (!confirm_leave (plugin, EOG_EDITOR_EXPORT_PENDING_LEAVE)) {
      set_button_active (plugin, TRUE);
      return;
    }
  }

  eog_crop_plugin_leave (plugin);
}

static gboolean drop_key_filter_idle (gpointer data);
static GdkFilterReturn crop_key_filter (GdkXEvent *xevent, GdkEvent *event, gpointer data);

static void
unhook_key_filter (EogCropPlugin *plugin)
{
  GdkWindow *window;

  if (plugin->in_key_filter) {
    if (plugin->key_filter_installed && plugin->filter_idle_id == 0)
      plugin->filter_idle_id = g_idle_add (drop_key_filter_idle, plugin);
    return;
  }

  if (plugin->filter_idle_id != 0) {
    g_source_remove (plugin->filter_idle_id);
    plugin->filter_idle_id = 0;
  }

  if (!plugin->key_filter_installed)
    return;

  window = plugin->window != NULL ? gtk_widget_get_window (GTK_WIDGET (plugin->window)) : NULL;
  if (window != NULL)
    gdk_window_remove_filter (window, crop_key_filter, plugin);
  plugin->key_filter_installed = FALSE;
}

static gboolean
drop_key_filter_idle (gpointer data)
{
  EogCropPlugin *plugin = data;

  plugin->filter_idle_id = 0;
  plugin->in_key_filter = FALSE;
  unhook_key_filter (plugin);
  return G_SOURCE_REMOVE;
}

static GdkFilterReturn
crop_key_filter (GdkXEvent *xevent G_GNUC_UNUSED, GdkEvent *event, gpointer data)
{
  EogCropPlugin *plugin = data;
  gboolean handled;

  /* GDK sees the key before GTK accelerators, so native Save and Undo cannot
   * run while this crop session wants the shortcut. */
  if (event->type == GDK_KEY_RELEASE && plugin->crop_active &&
      (plugin->line_gesture || plugin->rect_gesture || plugin->ellipse_gesture || plugin->pencil_gesture || plugin->text_gesture) &&
      (event->key.keyval == GDK_KEY_Shift_L || event->key.keyval == GDK_KEY_Shift_R)) {
    if (plugin->line_gesture)
      update_line_drag (plugin, plugin->last_x, plugin->last_y, FALSE);
    if (plugin->rect_gesture)
      update_rect_drag (plugin, plugin->last_x, plugin->last_y, FALSE);
    if (plugin->ellipse_gesture)
      update_ellipse_drag (plugin, plugin->last_x, plugin->last_y, FALSE);
    if (plugin->pencil_gesture)
      update_pencil_drag (plugin, plugin->last_x, plugin->last_y, FALSE);
    return GDK_FILTER_REMOVE;
  }
  if (event->type != GDK_KEY_PRESS || !plugin->crop_active)
    return GDK_FILTER_CONTINUE;

  plugin->in_key_filter = TRUE;
  handled = on_key (NULL, &event->key, plugin);
  plugin->in_key_filter = FALSE;
  return handled ? GDK_FILTER_REMOVE : GDK_FILTER_CONTINUE;
}

static const char *const eog_editor_floating_icons[] = {
  "go-previous-symbolic",
  "go-next-symbolic",
  "object-rotate-left-symbolic",
  "object-rotate-right-symbolic"
};

static gboolean
floating_icon_name (const char *name)
{
  gsize index;

  if (name == NULL)
    return FALSE;
  for (index = 0; index < G_N_ELEMENTS (eog_editor_floating_icons); index++) {
    if (g_strcmp0 (name, eog_editor_floating_icons[index]) == 0)
      return TRUE;
  }
  return FALSE;
}

static void
find_image_icon (GtkWidget *widget, const char **name)
{
  if (name == NULL || *name != NULL || widget == NULL)
    return;
  if (GTK_IS_IMAGE (widget)) {
    gtk_image_get_icon_name (GTK_IMAGE (widget), name, NULL);
    return;
  }
  if (GTK_IS_CONTAINER (widget) && !GTK_IS_BUTTON (widget)) {
    GList *children = gtk_container_get_children (GTK_CONTAINER (widget));
    GList *iter;

    for (iter = children; iter != NULL && *name == NULL; iter = iter->next)
      find_image_icon (iter->data, name);
    g_list_free (children);
  }
}

typedef struct {
  int buttons;
  int floating;
  gboolean foreign;
} EogEditorFloatingCensus;

static void
census_floating_widget (GtkWidget *widget, EogEditorFloatingCensus *census)
{
  const char *name = NULL;

  if (GTK_IS_BUTTON (widget)) {
    census->buttons++;
    find_image_icon (widget, &name);
    if (name == NULL)
      find_image_icon (gtk_button_get_image (GTK_BUTTON (widget)), &name);
    if (floating_icon_name (name))
      census->floating++;
    else
      census->foreign = TRUE;
    return;
  }
  if (GTK_IS_RANGE (widget) || GTK_IS_ENTRY (widget) || GTK_IS_SCROLLED_WINDOW (widget) ||
      GTK_IS_TEXT_VIEW (widget) || GTK_IS_DRAWING_AREA (widget) || GTK_IS_SPIN_BUTTON (widget)) {
    census->foreign = TRUE;
    return;
  }
  if (GTK_IS_CONTAINER (widget)) {
    GList *children = gtk_container_get_children (GTK_CONTAINER (widget));
    GList *iter;

    for (iter = children; iter != NULL; iter = iter->next)
      census_floating_widget (iter->data, census);
    g_list_free (children);
  }
}

static void
on_floating_visible (GObject *object, GParamSpec *pspec G_GNUC_UNUSED, gpointer data)
{
  EogCropPlugin *plugin = data;

  if (plugin == NULL || !plugin->floating_suppressed || !GTK_IS_WIDGET (object))
    return;
  if (!gtk_widget_get_visible (GTK_WIDGET (object)))
    return;
  g_signal_handlers_block_by_func (object, on_floating_visible, plugin);
  gtk_widget_hide (GTK_WIDGET (object));
  g_signal_handlers_unblock_by_func (object, on_floating_visible, plugin);
}

static void
on_floating_weak (gpointer data, GObject *object)
{
  EogEditorFloatingGuard *guard = data;

  if (guard->widget == GTK_WIDGET (object))
    guard->widget = NULL;
}

static void
guard_floating_widget (EogCropPlugin *plugin, GtkWidget *widget)
{
  EogEditorFloatingGuard *guard = g_new0 (EogEditorFloatingGuard, 1);

  guard->widget = widget;
  guard->was_visible = gtk_widget_get_visible (widget);
  guard->next = plugin->floating_guards;
  plugin->floating_guards = guard;
  g_object_weak_ref (G_OBJECT (widget), on_floating_weak, guard);
  g_signal_connect (widget, "notify::visible", G_CALLBACK (on_floating_visible), plugin);
  if (gtk_widget_get_visible (widget))
    gtk_widget_hide (widget);
}

static void
suppress_floating_controls (EogCropPlugin *plugin, GtkWidget *view)
{
  GtkWidget *main_child;
  GList *children;
  GList *iter;
  int hidden = 0;

  if (plugin->floating_suppressed || view == NULL || !GTK_IS_OVERLAY (view))
    return;
  plugin->floating_suppressed = TRUE;
  main_child = gtk_bin_get_child (GTK_BIN (view));
  children = gtk_container_get_children (GTK_CONTAINER (view));
  for (iter = children; iter != NULL; iter = iter->next) {
    GtkWidget *child = iter->data;
    EogEditorFloatingCensus census = { 0, 0, FALSE };

    if (child == main_child || child == plugin->overlay || child == plugin->toolbar)
      continue;
    census_floating_widget (child, &census);
    if (census.buttons > 0 && census.floating == census.buttons && !census.foreign) {
      guard_floating_widget (plugin, child);
      hidden++;
    }
  }
  g_list_free (children);
  editor_debug ("[Editor][Floating]", "hid %d native overlay control group%s",
                hidden, hidden == 1 ? "" : "s");
  if (hidden == 0) {
    editor_debug ("[Editor][Floating]",
                  "no previous, next, or rotation controls were identified on the image view");
  }
}

static void
restore_floating_controls (EogCropPlugin *plugin)
{
  EogEditorFloatingGuard *guard;

  plugin->floating_suppressed = FALSE;
  guard = plugin->floating_guards;
  plugin->floating_guards = NULL;
  while (guard != NULL) {
    EogEditorFloatingGuard *next = guard->next;

    if (guard->widget != NULL && GTK_IS_WIDGET (guard->widget)) {
      if (!gtk_widget_in_destruction (guard->widget)) {
        g_signal_handlers_disconnect_by_func (guard->widget, on_floating_visible, plugin);
        if (guard->was_visible)
          gtk_widget_show (guard->widget);
      }
      g_object_weak_unref (G_OBJECT (guard->widget), on_floating_weak, guard);
    }
    g_free (guard);
    guard = next;
  }
}

static void
eog_crop_plugin_enter (EogCropPlugin *plugin)
{
  GtkWidget *view;

  cancel_export_navigation (plugin);
  GtkWidget *statusbar;

  if (plugin->crop_active || plugin->window == NULL)
    return;

  if (!image_is_valid (plugin)) {
    set_button_active (plugin, FALSE);
    return;
  }

  view = eog_window_get_view (plugin->window);
  if (view == NULL || !GTK_IS_OVERLAY (view)) {
    g_warning ("Editor: the image view does not provide a GtkOverlay");
    set_button_active (plugin, FALSE);
    return;
  }

  plugin->overlay = gtk_drawing_area_new ();
  gtk_widget_set_app_paintable (plugin->overlay, TRUE);
  gtk_widget_set_can_focus (plugin->overlay, TRUE);
  gtk_widget_set_hexpand (plugin->overlay, TRUE);
  gtk_widget_set_vexpand (plugin->overlay, TRUE);
  gtk_widget_set_halign (plugin->overlay, GTK_ALIGN_FILL);
  gtk_widget_set_valign (plugin->overlay, GTK_ALIGN_FILL);
  gtk_widget_add_events (plugin->overlay,
                         GDK_KEY_PRESS_MASK |
                         GDK_BUTTON_PRESS_MASK |
                         GDK_BUTTON_RELEASE_MASK |
                         GDK_POINTER_MOTION_MASK |
                         GDK_ENTER_NOTIFY_MASK |
                         GDK_LEAVE_NOTIFY_MASK |
                         GDK_SCROLL_MASK |
                         GDK_SMOOTH_SCROLL_MASK |
                         GDK_FOCUS_CHANGE_MASK |
                         GDK_STRUCTURE_MASK);

  plugin->overlay_draw_id =
    g_signal_connect (plugin->overlay, "draw", G_CALLBACK (on_overlay_draw), plugin);
  plugin->overlay_realize_id =
    g_signal_connect (plugin->overlay, "realize", G_CALLBACK (on_overlay_realize), plugin);
  plugin->overlay_button_id =
    g_signal_connect (plugin->overlay, "button-press-event", G_CALLBACK (on_overlay_button_press), plugin);
  plugin->overlay_release_id =
    g_signal_connect (plugin->overlay, "button-release-event", G_CALLBACK (on_overlay_button_release), plugin);
  plugin->overlay_motion_id =
    g_signal_connect (plugin->overlay, "motion-notify-event", G_CALLBACK (on_overlay_motion), plugin);
  plugin->overlay_leave_id =
    g_signal_connect (plugin->overlay, "leave-notify-event", G_CALLBACK (on_overlay_leave), plugin);
  plugin->overlay_grab_id =
    g_signal_connect (plugin->overlay, "grab-broken-event", G_CALLBACK (on_grab_broken), plugin);
  plugin->overlay_focus_id =
    g_signal_connect (plugin->overlay, "focus-out-event", G_CALLBACK (on_focus_out), plugin);
  plugin->overlay_scroll_id =
    g_signal_connect (plugin->overlay, "scroll-event", G_CALLBACK (on_overlay_scroll), plugin);
  plugin->overlay_size_id =
    g_signal_connect (plugin->overlay, "size-allocate", G_CALLBACK (on_overlay_size), plugin);

  track_widget (&plugin->overlay, plugin->overlay);
  remember_focus (plugin);
  prepare_layouts (plugin);
  load_cursors (plugin);
  eog_editor_tools_init (&plugin->tools);
  install_toolbar (plugin, view);
  attach_rulers (plugin, view);

  plugin->zoom_id = g_signal_connect (view, "zoom-changed", G_CALLBACK (on_zoom_changed), plugin);
  plugin->rotation_id =
    g_signal_connect (view, "rotation-changed", G_CALLBACK (on_rotation_changed), plugin);

  statusbar = eog_window_get_statusbar (plugin->window);
  if (statusbar != NULL) {
    plugin->statusbar = statusbar;
    g_object_add_weak_pointer (G_OBJECT (statusbar), (gpointer *) &plugin->statusbar);
    plugin->status_visible_id =
      g_signal_connect (statusbar, "notify::visible", G_CALLBACK (on_statusbar_visible), plugin);
    plugin->status_pushed_id =
      g_signal_connect (statusbar, "text-pushed", G_CALLBACK (on_status_stack_changed), plugin);
    plugin->status_popped_id =
      g_signal_connect (statusbar, "text-popped", G_CALLBACK (on_status_stack_changed), plugin);
    editor_debug ("[Editor]", "status bar is %s", editor_widget_type (statusbar));
  } else {
    g_warning ("Editor: this window has no status bar");
  }

  eog_crop_session_enter (&plugin->session);
  editor_debug ("[Editor]", "editing session started");
  editor_debug ("[Editor][Tools]", "default tool Select");
  if (plugin->sheet != NULL)
    eog_editor_sheet_reset (plugin->sheet);
  eog_editor_prefs_get_style ("Line", &plugin->line_color, &plugin->line_stroke);
  load_rectangle_prefs (plugin);
  load_ellipse_prefs (plugin);
  load_pencil_prefs (plugin);
  load_text_prefs (plugin);
  plugin->have_line_selected = FALSE;
  plugin->have_rect_selected = FALSE;
  plugin->have_ellipse_selected = FALSE;
  plugin->have_pencil_selected = FALSE;
  plugin->have_text_selected = FALSE;
  plugin->line_gesture = FALSE;
  plugin->ellipse_gesture = FALSE;
  plugin->ellipse_preview_active = FALSE;
  plugin->ellipse_style_pending = FALSE;
  plugin->pencil_gesture = FALSE;
  plugin->pencil_preview_active = FALSE;
  plugin->pencil_style_pending = FALSE;
  plugin->pencil_pen_down = FALSE;
  plugin->text_gesture = FALSE;
  plugin->text_preview_active = FALSE;
  plugin->text_style_pending = FALSE;
  plugin->text_editing = FALSE;
  plugin->text_edit_is_new = FALSE;
  eog_editor_text_clear (&plugin->text_preview);
  eog_editor_text_clear (&plugin->text_gesture_before);
  eog_editor_text_clear (&plugin->text_style_before);
  eog_editor_text_clear (&plugin->text_edit_snapshot);
  eog_editor_text_clear (&plugin->text_edit_before);
  destroy_text_editor (plugin);
  if (plugin->pencil_live_points != NULL) {
    editor_debug ("[Editor][Pencil]", "session cleanup releases live points");
    eog_editor_pencil_points_unref (plugin->pencil_live_points);
    plugin->pencil_live_points = NULL;
  }
  eog_editor_pencil_clear (&plugin->pencil_preview);
  editor_debug ("[Editor][Pencil]", "session destruction cleared pencil state");
  plugin->preview_active = FALSE;
  plugin->style_pending = FALSE;
  plugin->crop_active = TRUE;
  capture_original (plugin);
  bind_open_document (plugin);
  save_host_view (plugin);
  update_image_size (plugin);
  update_transform (NULL, plugin);
  reveal_restored_selection (plugin);

  gtk_overlay_add_overlay (GTK_OVERLAY (view), plugin->overlay);
  gtk_overlay_set_overlay_pass_through (GTK_OVERLAY (view), plugin->overlay, FALSE);
  gtk_widget_show (plugin->overlay);
  gtk_widget_grab_focus (plugin->overlay);
  suppress_floating_controls (plugin, view);
  if (plugin->action_box != NULL)
    gtk_widget_show (plugin->action_box);
  if (plugin->save_box != NULL)
    gtk_widget_show (plugin->save_box);
  hook_window_actions (plugin);
  if (gtk_widget_get_window (GTK_WIDGET (plugin->window)) != NULL) {
    gdk_window_add_filter (gtk_widget_get_window (GTK_WIDGET (plugin->window)),
                           crop_key_filter,
                           plugin);
    plugin->key_filter_installed = TRUE;
  }
  refresh_status (plugin);
  set_button_active (plugin, TRUE);
  if (plugin->toolbar_log_id != 0)
    g_source_remove (plugin->toolbar_log_id);
  plugin->toolbar_log_id = g_timeout_add (300, log_editor_layout, plugin);
  editor_debug ("[Editor][HeaderBar]", "showing contextual controls");
}

static void
restore_remembered_selection (EogCropPlugin *plugin)
{
  EogCropRect rect;

  if (!eog_crop_memory_should_restore (EOG_CROP_RESTORE_ENTER))
    return;
  if (plugin->session.has_selection || eog_crop_phase_is_dragging (plugin->session.phase))
    return;
  if (!eog_crop_memory_get (&rect))
    return;
  if (!eog_crop_selection_fits (&rect, plugin->geom.image_width, plugin->geom.image_height))
    return;

  plugin->session.has_selection = TRUE;
  plugin->session.selection = rect;
  plugin->session.origin = rect;
  plugin->session.phase = EOG_CROP_PHASE_SELECTED;
  plugin->selection_was_restored = TRUE;
}

static void
reveal_restored_selection (EogCropPlugin *plugin)
{
  EogCropBox box;
  GtkWidget *view;
  GtkAdjustment *hadjustment;
  GtkAdjustment *vadjustment;
  double value;

  if (plugin->revealing_selection || !plugin->selection_was_restored || !plugin->session.has_selection)
    return;
  if (plugin->geom.viewport_width < 1 || plugin->geom.viewport_height < 1)
    return;
  plugin->revealing_selection = TRUE;
  update_transform (NULL, plugin);
  if (!eog_crop_selection_box (&plugin->frame,
                              plugin->geom.image_width,
                              plugin->geom.image_height,
                              &plugin->session.selection,
                              &box)) {
    plugin->revealing_selection = FALSE;
    return;
  }

  view = host_view (plugin);
  if (view == NULL || !GTK_IS_SCROLLABLE (view)) {
    plugin->revealing_selection = FALSE;
    return;
  }

  hadjustment = gtk_scrollable_get_hadjustment (GTK_SCROLLABLE (view));
  vadjustment = gtk_scrollable_get_vadjustment (GTK_SCROLLABLE (view));
  if (!plugin->frame.centered_x && hadjustment != NULL &&
      (box.x + box.width <= 0.0 || box.x >= plugin->geom.viewport_width)) {
    value = gtk_adjustment_get_value (hadjustment) + box.x;
    gtk_adjustment_set_value (hadjustment, value);
  }
  if (!plugin->frame.centered_y && vadjustment != NULL &&
      (box.y + box.height <= 0.0 || box.y >= plugin->geom.viewport_height)) {
    value = gtk_adjustment_get_value (vadjustment) + box.y;
    gtk_adjustment_set_value (vadjustment, value);
  }
  update_transform (NULL, plugin);
  plugin->revealing_selection = FALSE;
}

static void
bind_open_document (EogCropPlugin *plugin)
{
  EogCropRect full = { 0, 0, plugin->edit.original_width, plugin->edit.original_height };
  char *path;

  path = current_image_path (plugin);
  eog_crop_document_set_original (&plugin->document, &full, path);
  g_free (path);
  eog_editor_sheet_mark_saved (plugin->sheet);
}

static void
eog_crop_plugin_leave (EogCropPlugin *plugin)
{
  GtkWidget *overlay;
  GtkWidget *view;

  plugin->leaving = TRUE;
  restore_floating_controls (plugin);
  eog_crop_memory_flush ();
  unhook_window_actions (plugin);

  if (!plugin->crop_active && plugin->overlay == NULL &&
      !plugin->margins_active && plugin->status_message_id == 0) {
    eog_crop_document_clear (&plugin->document);
    plugin->selection_was_restored = FALSE;
    plugin->leaving = FALSE;
    set_button_active (plugin, FALSE);
    return;
  }

  unhook_key_filter (plugin);

  plugin->crop_active = FALSE;
  plugin->panning = FALSE;
  release_pointer (plugin);
  eog_crop_session_leave (&plugin->session);
  cancel_feedback (plugin);
  plugin->showing_feedback = FALSE;
  clear_status (plugin);
  plugin->pointer_on_image = FALSE;
  if (plugin->window != NULL && gtk_widget_in_destruction (GTK_WIDGET (plugin->window)))
    plugin->restore_host_view = FALSE;

  if (plugin->window != NULL) {
    view = eog_window_get_view (plugin->window);
    disconnect_handler (view, &plugin->zoom_id);
    disconnect_handler (view, &plugin->rotation_id);
  } else {
    plugin->zoom_id = 0;
    plugin->rotation_id = 0;
  }

  restore_host_view_state (plugin);
  eog_crop_edit_clear (&plugin->edit);
  g_clear_object (&plugin->working_pixbuf);
  g_clear_object (&plugin->original_pixbuf);
  if (plugin->action_box != NULL)
    gtk_widget_hide (plugin->action_box);
  if (plugin->save_box != NULL)
    gtk_widget_hide (plugin->save_box);

  disconnect_handler (plugin->hadjustment, &plugin->hadjustment_id);
  disconnect_handler (plugin->vadjustment, &plugin->vadjustment_id);
  plugin->hadjustment = NULL;
  plugin->vadjustment = NULL;

  if (plugin->statusbar != NULL) {
    disconnect_handler (plugin->statusbar, &plugin->status_visible_id);
    disconnect_handler (plugin->statusbar, &plugin->status_pushed_id);
    disconnect_handler (plugin->statusbar, &plugin->status_popped_id);
    g_object_remove_weak_pointer (G_OBJECT (plugin->statusbar),
                                  (gpointer *) &plugin->statusbar);
    plugin->statusbar = NULL;
  }
  plugin->status_visible_id = 0;
  plugin->status_pushed_id = 0;
  plugin->status_popped_id = 0;
  if (plugin->toolbar_log_id != 0) {
    g_source_remove (plugin->toolbar_log_id);
    plugin->toolbar_log_id = 0;
  }
  editor_debug ("[Editor]", "editing session ended");

  if (plugin->eyedropper_active)
    cancel_eyedropper (plugin, FALSE);
  if (plugin->text_editing)
    destroy_text_editor (plugin);
  plugin->text_editing = FALSE;
  eog_editor_text_clear (&plugin->text_preview);
  eog_editor_text_clear (&plugin->text_gesture_before);
  eog_editor_text_clear (&plugin->text_style_before);
  eog_editor_text_clear (&plugin->text_edit_snapshot);
  eog_editor_text_clear (&plugin->text_edit_before);

  detach_rulers (plugin);
  remove_toolbar (plugin);
  clear_cursors (plugin);
  g_clear_object (&plugin->label_layout);
  g_clear_object (&plugin->notice_layout);
  g_clear_object (&plugin->ruler_layout);

  overlay = plugin->overlay;
  if (overlay != NULL) {
    disconnect_handler (overlay, &plugin->overlay_draw_id);
    disconnect_handler (overlay, &plugin->overlay_realize_id);
    disconnect_handler (overlay, &plugin->overlay_button_id);
    disconnect_handler (overlay, &plugin->overlay_release_id);
    disconnect_handler (overlay, &plugin->overlay_motion_id);
    disconnect_handler (overlay, &plugin->overlay_leave_id);
    disconnect_handler (overlay, &plugin->overlay_grab_id);
    disconnect_handler (overlay, &plugin->overlay_focus_id);
    disconnect_handler (overlay, &plugin->overlay_scroll_id);
    disconnect_handler (overlay, &plugin->overlay_size_id);
    release_widget (&plugin->overlay);
  }

  restore_focus (plugin);
  set_button_active (plugin, FALSE);

  eog_crop_document_clear (&plugin->document);
  plugin->selection_was_restored = FALSE;
  plugin->leaving = FALSE;
}

static GtkWidget *action_button (GtkWidget *reference,
                                     const char *primary,
                                     const char *fallback,
                                     const char *tooltip);

static void
add_crop_button (EogCropPlugin *plugin)
{
  GtkWidget *header_bar;
  GtkWidget *image;

  header_bar = find_header_bar (GTK_WIDGET (plugin->window));
  if (header_bar == NULL) {
    g_warning ("Editor: could not find a header bar; the Editor button was not added");
    return;
  }

  plugin->button = gtk_toggle_button_new ();
  gtk_button_set_always_show_image (GTK_BUTTON (plugin->button), TRUE);
  gtk_widget_set_focus_on_click (plugin->button, FALSE);
  gtk_widget_set_tooltip_text (plugin->button, _("Edit Image"));
  gtk_widget_set_sensitive (plugin->button, FALSE);

  {
    GtkIconTheme *theme = gtk_icon_theme_get_for_screen (gtk_widget_get_screen (GTK_WIDGET (plugin->window)));
    const char *icon = "document-edit-symbolic";
    if (!gtk_icon_theme_has_icon (theme, icon) && gtk_icon_theme_has_icon (theme, "edit-symbolic"))
      icon = "edit-symbolic";
    image = gtk_image_new_from_icon_name (icon, GTK_ICON_SIZE_BUTTON);
  }
  gtk_button_set_image (GTK_BUTTON (plugin->button), image);

  plugin->toggled_id =
    g_signal_connect (plugin->button, "toggled", G_CALLBACK (on_crop_toggled), plugin);

  track_widget (&plugin->button, plugin->button);
  pack_header_button (header_bar, plugin->button);
  gtk_widget_show (plugin->button);

  plugin->action_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_style_context_add_class (gtk_widget_get_style_context (plugin->action_box),
                               GTK_STYLE_CLASS_LINKED);
  gtk_widget_set_no_show_all (plugin->action_box, TRUE);

  plugin->undo_button = action_button (GTK_WIDGET (plugin->window),
                                       "edit-undo-symbolic",
                                       "edit-undo",
                                       _("Undo"));
  plugin->redo_button = action_button (GTK_WIDGET (plugin->window),
                                       "edit-redo-symbolic",
                                       "edit-redo",
                                       _("Redo"));
  plugin->apply_button = action_button (GTK_WIDGET (plugin->window),
                                        "object-select-symbolic",
                                        "emblem-ok-symbolic",
                                        _("Apply Crop"));

  gtk_box_pack_start (GTK_BOX (plugin->action_box), plugin->undo_button, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (plugin->action_box), plugin->redo_button, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (plugin->action_box), plugin->apply_button, FALSE, FALSE, 0);

  plugin->save_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_style_context_add_class (gtk_widget_get_style_context (plugin->save_box),
                               GTK_STYLE_CLASS_LINKED);
  gtk_widget_set_no_show_all (plugin->save_box, TRUE);
  plugin->save_as_button = action_button (GTK_WIDGET (plugin->window),
                                          "document-save-as-symbolic",
                                          "document-save-as",
                                          _("Save As…"));
  gtk_box_pack_start (GTK_BOX (plugin->save_box), plugin->save_as_button, FALSE, FALSE, 0);

  plugin->undo_clicked_id =
    g_signal_connect (plugin->undo_button, "clicked", G_CALLBACK (on_undo_clicked), plugin);
  plugin->redo_clicked_id =
    g_signal_connect (plugin->redo_button, "clicked", G_CALLBACK (on_redo_clicked), plugin);
  plugin->apply_clicked_id =
    g_signal_connect (plugin->apply_button, "clicked", G_CALLBACK (on_apply_clicked), plugin);
  plugin->save_as_clicked_id =
    g_signal_connect (plugin->save_as_button, "clicked", G_CALLBACK (on_save_as_clicked), plugin);

  track_widget (&plugin->undo_button, plugin->undo_button);
  track_widget (&plugin->redo_button, plugin->redo_button);
  track_widget (&plugin->apply_button, plugin->apply_button);
  track_widget (&plugin->save_as_button, plugin->save_as_button);
  track_widget (&plugin->action_box, plugin->action_box);
  track_widget (&plugin->save_box, plugin->save_box);
  pack_header_button (header_bar, plugin->action_box);
  pack_header_button (header_bar, plugin->save_box);
  gtk_widget_show (plugin->undo_button);
  gtk_widget_show (plugin->redo_button);
  gtk_widget_show (plugin->apply_button);
  gtk_widget_show (plugin->save_as_button);
  gtk_widget_hide (plugin->action_box);
  gtk_widget_hide (plugin->save_box);
  editor_debug ("[Editor][HeaderBar]", "found %s and created Apply, Undo, Redo and Save As",
                editor_widget_type (header_bar));
  update_actions (plugin);
}

static GtkWidget *
action_button (GtkWidget *reference, const char *primary, const char *fallback, const char *tooltip)
{
  GtkIconTheme *theme = gtk_icon_theme_get_for_screen (gtk_widget_get_screen (reference));
  const char *name = primary;
  GtkWidget *button;

  if (!gtk_icon_theme_has_icon (theme, primary) &&
      fallback != NULL &&
      gtk_icon_theme_has_icon (theme, fallback))
    name = fallback;

  button = gtk_button_new_from_icon_name (name, GTK_ICON_SIZE_BUTTON);
  gtk_button_set_always_show_image (GTK_BUTTON (button), TRUE);
  gtk_widget_set_focus_on_click (button, FALSE);
  gtk_widget_set_tooltip_text (button, tooltip);
  return button;
}

static void
eog_crop_plugin_activate (EogWindowActivatable *activatable)
{
  EogCropPlugin *plugin = EOG_CROP_PLUGIN (activatable);
  GtkWidget *view;

  if (plugin->activated)
    return;

  if (plugin->window == NULL) {
    g_warning ("Editor: activated without a window");
    return;
  }

  plugin->activated = TRUE;
  editor_debug ("[Editor]", "plugin activated");
  add_crop_button (plugin);

  view = eog_window_get_view (plugin->window);
  if (view != NULL) {
    plugin->view_image_id =
      g_signal_connect (view, "notify::image", G_CALLBACK (on_view_image_notify), plugin);
  } else {
    g_warning ("Editor: this window has no image view");
  }

  plugin->window_key_id =
    g_signal_connect (plugin->window, "key-press-event", G_CALLBACK (on_key), plugin);
  plugin->window_key_release_id =
    g_signal_connect (plugin->window, "key-release-event", G_CALLBACK (on_key_release), plugin);
  plugin->delete_event_id =
    g_signal_connect (plugin->window, "delete-event", G_CALLBACK (on_delete_event), plugin);

  watch_image (plugin);
  eog_crop_plugin_update_sensitivity (plugin);
}

static void
eog_crop_plugin_deactivate (EogWindowActivatable *activatable)
{
  EogCropPlugin *plugin = EOG_CROP_PLUGIN (activatable);
  GtkWidget *view;

  if (!plugin->activated)
    return;

  cancel_export_navigation (plugin);
  eog_crop_plugin_leave (plugin);
  dismiss_export_notice (plugin);

  if (plugin->window != NULL) {
    view = eog_window_get_view (plugin->window);
    disconnect_handler (view, &plugin->view_image_id);
    disconnect_handler (plugin->window, &plugin->window_key_id);
    disconnect_handler (plugin->window, &plugin->window_key_release_id);
    disconnect_handler (plugin->window, &plugin->delete_event_id);
  } else {
    plugin->view_image_id = 0;
    plugin->window_key_id = 0;
    plugin->window_key_release_id = 0;
    plugin->delete_event_id = 0;
  }

  clear_image_watch (plugin);

  if (plugin->button != NULL)
    disconnect_handler (plugin->button, &plugin->toggled_id);
  release_widget (&plugin->button);

  disconnect_handler (plugin->apply_button, &plugin->apply_clicked_id);
  disconnect_handler (plugin->undo_button, &plugin->undo_clicked_id);
  disconnect_handler (plugin->redo_button, &plugin->redo_clicked_id);
  disconnect_handler (plugin->save_as_button, &plugin->save_as_clicked_id);
  release_widget (&plugin->action_box);
  release_widget (&plugin->save_box);

  plugin->activated = FALSE;
}

static void
eog_crop_plugin_activatable_init (EogWindowActivatableInterface *iface)
{
  iface->activate = eog_crop_plugin_activate;
  iface->deactivate = eog_crop_plugin_deactivate;
}

static void
eog_crop_plugin_set_property (GObject *object,
                              guint property_id,
                              const GValue *value,
                              GParamSpec *pspec)
{
  EogCropPlugin *plugin = EOG_CROP_PLUGIN (object);

  switch (property_id) {
    case PROP_WINDOW:
      g_clear_object (&plugin->window);
      plugin->window = g_value_dup_object (value);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
  }
}

static void
eog_crop_plugin_get_property (GObject *object,
                              guint property_id,
                              GValue *value,
                              GParamSpec *pspec)
{
  EogCropPlugin *plugin = EOG_CROP_PLUGIN (object);

  switch (property_id) {
    case PROP_WINDOW:
      g_value_set_object (value, plugin->window);
      break;
    default:
      G_OBJECT_WARN_INVALID_PROPERTY_ID (object, property_id, pspec);
      break;
  }
}

static void
eog_crop_plugin_finalize (GObject *object)
{
  EogCropPlugin *plugin = EOG_CROP_PLUGIN (object);

  cancel_export_navigation (plugin);
  dismiss_export_notice (plugin);
  eog_crop_plugin_deactivate ((EogWindowActivatable *) plugin);
  if (plugin->toolbar_log_id != 0) {
    g_source_remove (plugin->toolbar_log_id);
    plugin->toolbar_log_id = 0;
  }
  if (plugin->status_reassert_id != 0) {
    g_source_remove (plugin->status_reassert_id);
    plugin->status_reassert_id = 0;
  }
  if (plugin->filter_idle_id != 0) {
    g_source_remove (plugin->filter_idle_id);
    plugin->filter_idle_id = 0;
  }
  g_clear_object (&plugin->window);
  eog_editor_sheet_free (plugin->sheet);
  plugin->sheet = NULL;

  G_OBJECT_CLASS (eog_crop_plugin_parent_class)->finalize (object);
}

static void
eog_crop_plugin_class_init (EogCropPluginClass *klass)
{
  GObjectClass *object_class = G_OBJECT_CLASS (klass);

  object_class->set_property = eog_crop_plugin_set_property;
  object_class->get_property = eog_crop_plugin_get_property;
  object_class->finalize = eog_crop_plugin_finalize;
  g_object_class_override_property (object_class, PROP_WINDOW, "window");
}

static void
eog_crop_plugin_class_finalize (EogCropPluginClass *klass G_GNUC_UNUSED)
{
}

static void
eog_crop_plugin_init (EogCropPlugin *plugin)
{
  plugin->cursor_kind = -1;
  plugin->line_color = EOG_EDITOR_LINE_COLOR_DEFAULT;
  plugin->line_stroke = EOG_EDITOR_LINE_WIDTH_DEFAULT;
  plugin->rect_border = EOG_EDITOR_RECT_BORDER_DEFAULT;
  plugin->rect_fill = EOG_EDITOR_RECT_FILL_DEFAULT;
  plugin->rect_stroke = EOG_EDITOR_RECT_WIDTH_DEFAULT;
  plugin->rect_mode = EOG_EDITOR_RECT_OUTLINE;
  plugin->rect_radius = 0;
  plugin->ellipse_border = EOG_EDITOR_ELLIPSE_BORDER_DEFAULT;
  plugin->ellipse_fill = EOG_EDITOR_ELLIPSE_FILL_DEFAULT;
  plugin->ellipse_stroke = EOG_EDITOR_ELLIPSE_WIDTH_DEFAULT;
  plugin->ellipse_mode = EOG_EDITOR_RECT_OUTLINE;
  plugin->pencil_color = EOG_EDITOR_PENCIL_COLOR_DEFAULT;
  plugin->pencil_stroke = EOG_EDITOR_PENCIL_WIDTH_DEFAULT;
  plugin->pencil_smoothing = EOG_EDITOR_PENCIL_SMOOTH_DEFAULT;
  eog_editor_nav_watch_reset (&plugin->export_nav, 8);
  plugin->sheet = eog_editor_sheet_new ();
  eog_editor_tools_init (&plugin->tools);
  eog_crop_document_init (&plugin->document);
}

G_MODULE_EXPORT void
peas_register_types (PeasObjectModule *module)
{
  eog_crop_plugin_register_type (G_TYPE_MODULE (module));
  peas_object_module_register_extension_type (module,
                                              eog_window_activatable_get_type (),
                                              EOG_TYPE_CROP_PLUGIN);
}
