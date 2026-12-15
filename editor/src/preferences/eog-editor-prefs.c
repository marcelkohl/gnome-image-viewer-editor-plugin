#include "eog-crop-memory.h"
#include "eog-editor-prefs.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define EOG_EDITOR_PREFS_DEBOUNCE_MS 400

static const EogEditorSwatch palette[] = {
  { "Red", 0xE53935 },
  { "Orange", 0xFB8C00 },
  { "Yellow", 0xFDD835 },
  { "Green", 0x43A047 },
  { "Blue", 0x1E88E5 },
  { "Purple", 0x8E24AA },
  { "Black", 0x000000 },
  { "White", 0xFFFFFF }
};

typedef struct {
  char *name;
  guint32 color;
  int stroke;
} EogEditorStyle;

static char *config_directory;
static EogCropRect remembered;
static gboolean have_rect;
static gboolean dirty;
static gboolean loaded;
static gint64 changed_usec;
static guint write_timer;
static EogEditorStyle *styles;
static int style_count;
static guint32 recent_colors[EOG_EDITOR_RECENT_LIMIT];
static int recent_count;
static gboolean recent_known;
static guint32 rectangle_border = EOG_EDITOR_RECT_BORDER_DEFAULT;
static guint32 rectangle_fill = EOG_EDITOR_RECT_FILL_DEFAULT;
static int rectangle_stroke = EOG_EDITOR_RECT_WIDTH_DEFAULT;
static int rectangle_mode = 0;
static int rectangle_radius = 0;
static gboolean rectangle_known;
static guint32 ellipse_border = EOG_EDITOR_ELLIPSE_BORDER_DEFAULT;
static guint32 ellipse_fill = EOG_EDITOR_ELLIPSE_FILL_DEFAULT;
static int ellipse_stroke = EOG_EDITOR_ELLIPSE_WIDTH_DEFAULT;
static int ellipse_mode = 0;
static gboolean ellipse_known;
static int pencil_smoothing = EOG_EDITOR_PENCIL_SMOOTH_DEFAULT;
static gboolean pencil_smoothing_known;
static EogEditorTextPrefs text_prefs;
static gboolean text_prefs_known;

static void
text_prefs_reset_defaults (void)
{
  memset (&text_prefs, 0, sizeof text_prefs);
  g_strlcpy (text_prefs.font_family, EOG_EDITOR_TEXT_FONT_PREF_DEFAULT, sizeof text_prefs.font_family);
  text_prefs.font_size = EOG_EDITOR_TEXT_SIZE_PREF_DEFAULT;
  text_prefs.align = 0;
  text_prefs.color = EOG_EDITOR_TEXT_COLOR_PREF_DEFAULT;
  text_prefs.outline_enabled = FALSE;
  text_prefs.outline_width = EOG_EDITOR_TEXT_OUTLINE_WIDTH_PREF_DEFAULT;
  text_prefs.outline_color = EOG_EDITOR_TEXT_OUTLINE_COLOR_PREF_DEFAULT;
  text_prefs.background_enabled = FALSE;
  text_prefs.background_color = EOG_EDITOR_TEXT_BACKGROUND_COLOR_PREF_DEFAULT;
}

const EogEditorSwatch *
eog_editor_palette (int *count)
{
  if (count != NULL)
    *count = (int) G_N_ELEMENTS (palette);
  return palette;
}

gboolean
eog_editor_color_parse (const char *text, guint32 *color)
{
  guint32 value = 0;
  int index;

  if (text == NULL || text[0] != '#' || strlen (text) != 7 || color == NULL)
    return FALSE;
  for (index = 1; index < 7; index++) {
    char digit = text[index];
    guint32 nibble;

    if (digit >= '0' && digit <= '9')
      nibble = (guint32) (digit - '0');
    else if (digit >= 'a' && digit <= 'f')
      nibble = (guint32) (digit - 'a' + 10);
    else if (digit >= 'A' && digit <= 'F')
      nibble = (guint32) (digit - 'A' + 10);
    else
      return FALSE;
    value = (value << 4) | nibble;
  }
  *color = value;
  return TRUE;
}

char *
eog_editor_color_format (guint32 color)
{
  return g_strdup_printf ("#%06X", color & 0xFFFFFFu);
}

void
eog_editor_colors_push (guint32 *colors, int *count, guint32 color)
{
  int index;
  int found = -1;
  int next;

  if (colors == NULL || count == NULL)
    return;
  color &= 0xFFFFFFu;
  for (index = 0; index < *count; index++) {
    if (colors[index] == color)
      found = index;
  }
  if (found == 0)
    return;
  if (found > 0) {
    memmove (&colors[1], &colors[0], (size_t) found * sizeof (guint32));
    colors[0] = color;
    return;
  }
  next = *count < EOG_EDITOR_RECENT_LIMIT ? *count + 1 : EOG_EDITOR_RECENT_LIMIT;
  if (next > 1)
    memmove (&colors[1], &colors[0], (size_t) (next - 1) * sizeof (guint32));
  colors[0] = color;
  *count = next;
}

static void
free_styles (void)
{
  int index;

  for (index = 0; index < style_count; index++)
    g_free (styles[index].name);
  g_free (styles);
  styles = NULL;
  style_count = 0;
}

char *
eog_crop_memory_config_path (void)
{
  const char *base = config_directory;

  if (base == NULL || base[0] == '\0')
    base = g_get_user_config_dir ();
  return g_build_filename (base, "image-viewer-plugins", "editor.ini", NULL);
}

void
eog_crop_memory_set_directory (const char *directory)
{
  g_free (config_directory);
  config_directory = g_strdup (directory);
  loaded = FALSE;
}

static gboolean
parse_int (const char *text, gint64 *value)
{
  char *end = NULL;
  gint64 parsed;

  if (text == NULL || text[0] == '\0')
    return FALSE;
  errno = 0;
  parsed = g_ascii_strtoll (text, &end, 10);
  if (errno != 0 || end == text || *end != '\0')
    return FALSE;
  *value = parsed;
  return TRUE;
}

static gboolean
read_key (GKeyFile *file, const char *group, const char *key, int *value, gint64 minimum)
{
  char *text;
  gint64 parsed;
  GError *error = NULL;

  text = g_key_file_get_string (file, group, key, &error);
  if (text == NULL) {
    g_clear_error (&error);
    return FALSE;
  }
  if (!parse_int (g_strstrip (text), &parsed) || parsed < minimum || parsed > G_MAXINT) {
    g_free (text);
    return FALSE;
  }
  *value = (int) parsed;
  g_free (text);
  return TRUE;
}

static gboolean
read_crop_rect (GKeyFile *file, EogCropRect *rect)
{
  EogCropRect loaded_rect;

  if (read_key (file, "Crop", "LastSelectionX", &loaded_rect.x, 0) &&
      read_key (file, "Crop", "LastSelectionY", &loaded_rect.y, 0) &&
      read_key (file, "Crop", "LastSelectionWidth", &loaded_rect.width, 1) &&
      read_key (file, "Crop", "LastSelectionHeight", &loaded_rect.height, 1)) {
    *rect = loaded_rect;
    return TRUE;
  }
  if (read_key (file, "LastSelection", "X", &loaded_rect.x, 0) &&
      read_key (file, "LastSelection", "Y", &loaded_rect.y, 0) &&
      read_key (file, "LastSelection", "Width", &loaded_rect.width, 1) &&
      read_key (file, "LastSelection", "Height", &loaded_rect.height, 1)) {
    *rect = loaded_rect;
    return TRUE;
  }
  return FALSE;
}

static void
remember_style (const char *name, guint32 color, int stroke)
{
  int index;

  if (name == NULL || stroke < 1 || stroke > 100)
    return;
  for (index = 0; index < style_count; index++) {
    if (g_strcmp0 (styles[index].name, name) == 0) {
      styles[index].color = color & 0xFFFFFFu;
      styles[index].stroke = stroke;
      return;
    }
  }
  styles = g_renew (EogEditorStyle, styles, (guint) style_count + 1);
  styles[style_count].name = g_strdup (name);
  styles[style_count].color = color & 0xFFFFFFu;
  styles[style_count].stroke = stroke;
  style_count++;
}

static void
read_styles (GKeyFile *file)
{
  gchar **groups;
  gsize count = 0;
  gsize index;

  groups = g_key_file_get_groups (file, &count);
  for (index = 0; index < count; index++) {
    char *text;
    guint32 color = EOG_EDITOR_LINE_COLOR_DEFAULT;
    int stroke = EOG_EDITOR_LINE_WIDTH_DEFAULT;

    if (g_strcmp0 (groups[index], "Crop") == 0 ||
        g_strcmp0 (groups[index], "Colors") == 0 ||
        g_strcmp0 (groups[index], "LastSelection") == 0 ||
        g_strcmp0 (groups[index], "Rectangle") == 0 ||
        g_strcmp0 (groups[index], "Ellipse") == 0)
      continue;
    text = g_key_file_get_string (file, groups[index], "Color", NULL);
    if (text != NULL && !eog_editor_color_parse (g_strstrip (text), &color)) {
      if (g_strcmp0 (groups[index], "Line") == 0)
        color = EOG_EDITOR_LINE_COLOR_DEFAULT;
      else if (g_strcmp0 (groups[index], "Pencil") == 0)
        color = EOG_EDITOR_PENCIL_COLOR_DEFAULT;
      else
        color = 0;
    }
    g_free (text);
    if (!read_key (file, groups[index], "StrokeWidth", &stroke, 1) || stroke > 100)
      stroke = g_strcmp0 (groups[index], "Pencil") == 0
               ? EOG_EDITOR_PENCIL_WIDTH_DEFAULT
               : EOG_EDITOR_LINE_WIDTH_DEFAULT;
    if (g_key_file_has_key (file, groups[index], "Color", NULL) ||
        g_key_file_has_key (file, groups[index], "StrokeWidth", NULL))
      remember_style (groups[index], color, stroke);
  }
  g_strfreev (groups);
}

static int
rectangle_mode_from_text (const char *text)
{
  if (g_strcmp0 (text, "fill") == 0)
    return 1;
  if (g_strcmp0 (text, "both") == 0)
    return 2;
  return 0;
}

static const char *
rectangle_mode_text (int mode)
{
  if (mode == 1)
    return "fill";
  if (mode == 2)
    return "both";
  return "outline";
}

static void
read_rectangle (GKeyFile *file)
{
  char *border_text;
  char *fill_text;
  char *mode_text;
  int stroke = EOG_EDITOR_RECT_WIDTH_DEFAULT;
  int radius = 0;
  gboolean present = FALSE;

  rectangle_border = EOG_EDITOR_RECT_BORDER_DEFAULT;
  rectangle_fill = EOG_EDITOR_RECT_FILL_DEFAULT;
  rectangle_stroke = EOG_EDITOR_RECT_WIDTH_DEFAULT;
  rectangle_mode = 0;
  rectangle_radius = 0;
  rectangle_known = FALSE;
  if (!g_key_file_has_group (file, "Rectangle"))
    return;

  border_text = g_key_file_get_string (file, "Rectangle", "BorderColor", NULL);
  fill_text = g_key_file_get_string (file, "Rectangle", "FillColor", NULL);
  mode_text = g_key_file_get_string (file, "Rectangle", "Mode", NULL);
  if (border_text != NULL && eog_editor_color_parse (g_strstrip (border_text), &rectangle_border))
    present = TRUE;
  if (fill_text != NULL && eog_editor_color_parse (g_strstrip (fill_text), &rectangle_fill))
    present = TRUE;
  if (read_key (file, "Rectangle", "StrokeWidth", &stroke, 1) && stroke <= 100) {
    rectangle_stroke = stroke;
    present = TRUE;
  }
  if (mode_text != NULL) {
    rectangle_mode = rectangle_mode_from_text (g_strstrip (mode_text));
    present = TRUE;
  }
  if (read_key (file, "Rectangle", "CornerRadius", &radius, 0) &&
      radius <= EOG_EDITOR_RECT_RADIUS_MAX) {
    rectangle_radius = radius;
    present = TRUE;
  }
  rectangle_known = present;
  g_free (border_text);
  g_free (fill_text);
  g_free (mode_text);
}

static void
read_ellipse (GKeyFile *file)
{
  char *border_text;
  char *fill_text;
  char *mode_text;
  int stroke = EOG_EDITOR_ELLIPSE_WIDTH_DEFAULT;
  gboolean present = FALSE;

  ellipse_border = EOG_EDITOR_ELLIPSE_BORDER_DEFAULT;
  ellipse_fill = EOG_EDITOR_ELLIPSE_FILL_DEFAULT;
  ellipse_stroke = EOG_EDITOR_ELLIPSE_WIDTH_DEFAULT;
  ellipse_mode = 0;
  ellipse_known = FALSE;
  if (!g_key_file_has_group (file, "Ellipse"))
    return;

  border_text = g_key_file_get_string (file, "Ellipse", "BorderColor", NULL);
  fill_text = g_key_file_get_string (file, "Ellipse", "FillColor", NULL);
  mode_text = g_key_file_get_string (file, "Ellipse", "Mode", NULL);
  if (border_text != NULL && eog_editor_color_parse (g_strstrip (border_text), &ellipse_border))
    present = TRUE;
  if (fill_text != NULL && eog_editor_color_parse (g_strstrip (fill_text), &ellipse_fill))
    present = TRUE;
  if (read_key (file, "Ellipse", "StrokeWidth", &stroke, 1) && stroke <= 100) {
    ellipse_stroke = stroke;
    present = TRUE;
  }
  if (mode_text != NULL) {
    ellipse_mode = rectangle_mode_from_text (g_strstrip (mode_text));
    present = TRUE;
  }
  ellipse_known = present;
  g_free (border_text);
  g_free (fill_text);
  g_free (mode_text);
}

static int
pencil_smoothing_from_text (const char *text)
{
  if (text == NULL)
    return EOG_EDITOR_PENCIL_SMOOTH_DEFAULT;
  if (g_ascii_strcasecmp (text, "none") == 0)
    return 0;
  if (g_ascii_strcasecmp (text, "medium") == 0)
    return 2;
  if (g_ascii_strcasecmp (text, "high") == 0)
    return 3;
  return 1;
}

static const char *
pencil_smoothing_text (int smoothing)
{
  switch (smoothing) {
  case 0:
    return "none";
  case 2:
    return "medium";
  case 3:
    return "high";
  default:
    return "low";
  }
}

static void
read_pencil_smoothing (GKeyFile *file)
{
  char *text;

  pencil_smoothing = EOG_EDITOR_PENCIL_SMOOTH_DEFAULT;
  pencil_smoothing_known = FALSE;
  if (!g_key_file_has_group (file, "Pencil"))
    return;
  text = g_key_file_get_string (file, "Pencil", "Smoothing", NULL);
  if (text != NULL) {
    pencil_smoothing = pencil_smoothing_from_text (g_strstrip (text));
    pencil_smoothing_known = TRUE;
  }
  g_free (text);
}

static void
read_text_prefs (GKeyFile *file)
{
  char *text;
  guint32 color;

  text_prefs_reset_defaults ();
  text_prefs_known = FALSE;
  if (!g_key_file_has_group (file, "Text"))
    return;
  text_prefs_known = TRUE;
  text = g_key_file_get_string (file, "Text", "FontFamily", NULL);
  if (text != NULL && text[0] != '\0')
    g_strlcpy (text_prefs.font_family, g_strstrip (text), sizeof text_prefs.font_family);
  g_free (text);
  if (g_key_file_has_key (file, "Text", "FontSize", NULL))
    text_prefs.font_size = g_key_file_get_integer (file, "Text", "FontSize", NULL);
  if (text_prefs.font_size < 1)
    text_prefs.font_size = 1;
  if (text_prefs.font_size > 512)
    text_prefs.font_size = 512;
  text_prefs.bold = g_key_file_get_boolean (file, "Text", "Bold", NULL);
  text_prefs.italic = g_key_file_get_boolean (file, "Text", "Italic", NULL);
  text_prefs.underline = g_key_file_get_boolean (file, "Text", "Underline", NULL);
  text = g_key_file_get_string (file, "Text", "Alignment", NULL);
  if (text != NULL) {
    if (g_ascii_strcasecmp (g_strstrip (text), "center") == 0)
      text_prefs.align = 1;
    else if (g_ascii_strcasecmp (text, "right") == 0)
      text_prefs.align = 2;
    else
      text_prefs.align = 0;
  }
  g_free (text);
  text = g_key_file_get_string (file, "Text", "Color", NULL);
  if (text != NULL && eog_editor_color_parse (g_strstrip (text), &color))
    text_prefs.color = color;
  g_free (text);
  text_prefs.outline_enabled = g_key_file_get_boolean (file, "Text", "OutlineEnabled", NULL);
  if (g_key_file_has_key (file, "Text", "OutlineWidth", NULL))
    text_prefs.outline_width = g_key_file_get_integer (file, "Text", "OutlineWidth", NULL);
  text = g_key_file_get_string (file, "Text", "OutlineColor", NULL);
  if (text != NULL && eog_editor_color_parse (g_strstrip (text), &color))
    text_prefs.outline_color = color;
  g_free (text);
  text_prefs.background_enabled = g_key_file_get_boolean (file, "Text", "BackgroundEnabled", NULL);
  text = g_key_file_get_string (file, "Text", "BackgroundColor", NULL);
  if (text != NULL && eog_editor_color_parse (g_strstrip (text), &color))
    text_prefs.background_color = color;
  g_free (text);
  /* Legacy Text Padding and CornerRadius keys are ignored. */
}

static void
read_recent (GKeyFile *file)
{
  char *text = g_key_file_get_string (file, "Colors", "Recent", NULL);
  char **parts;
  int index;

  recent_count = 0;
  recent_known = FALSE;
  if (text == NULL)
    return;
  recent_known = TRUE;
  parts = g_strsplit (text, ";", -1);
  for (index = 0; parts != NULL && parts[index] != NULL; index++) {
    guint32 color;

    if (eog_editor_color_parse (g_strstrip (parts[index]), &color))
      eog_editor_colors_push (recent_colors, &recent_count, color);
  }
  g_strfreev (parts);
  g_free (text);
  /* Push inserts at the front, so reverse the file order back to most-recent-first. */
  if (recent_count > 1) {
    int left = 0;
    int right = recent_count - 1;
    while (left < right) {
      guint32 swap = recent_colors[left];
      recent_colors[left] = recent_colors[right];
      recent_colors[right] = swap;
      left++;
      right--;
    }
  }
}

static void
note_mtime (const char *path)
{
  struct stat status;

  changed_usec = 0;
  if (stat (path, &status) != 0)
    return;
  changed_usec = (gint64) status.st_mtim.tv_sec * G_USEC_PER_SEC + status.st_mtim.tv_nsec / 1000;
}

static gboolean
load_key_file (const char *path, GKeyFile **file_out)
{
  GKeyFile *file = g_key_file_new ();

  if (!g_key_file_load_from_file (file, path, G_KEY_FILE_KEEP_COMMENTS | G_KEY_FILE_KEEP_TRANSLATIONS, NULL)) {
    g_key_file_free (file);
    return FALSE;
  }
  *file_out = file;
  return TRUE;
}

static void
schedule_write (void);
static gboolean ensure_loaded (void);

static gboolean
adopt_file (const char *path)
{
  GKeyFile *file = NULL;
  EogCropRect rect;

  if (!load_key_file (path, &file))
    return FALSE;
  free_styles ();
  recent_count = 0;
  recent_known = FALSE;
  rectangle_known = FALSE;
  ellipse_known = FALSE;
  pencil_smoothing_known = FALSE;
  text_prefs_known = FALSE;
  have_rect = FALSE;
  if (read_crop_rect (file, &rect)) {
    remembered = rect;
    have_rect = TRUE;
  }
  read_styles (file);
  read_rectangle (file);
  read_ellipse (file);
  read_pencil_smoothing (file);
  read_text_prefs (file);
  read_recent (file);
  g_key_file_free (file);
  note_mtime (path);
  return TRUE;
}

static gboolean
ensure_loaded (void)
{
  char *path;

  if (loaded)
    return have_rect;

  loaded = TRUE;
  path = eog_crop_memory_config_path ();
  adopt_file (path);
  g_free (path);
  return have_rect;
}

gboolean
eog_crop_memory_get (EogCropRect *rect)
{
  if (!ensure_loaded () || rect == NULL)
    return FALSE;
  *rect = remembered;
  return TRUE;
}

static char *
recent_text (void)
{
  GString *text = g_string_new (NULL);
  int index;

  for (index = 0; index < recent_count; index++) {
    char *formatted = eog_editor_color_format (recent_colors[index]);
    g_string_append (text, formatted);
    g_string_append_c (text, ';');
    g_free (formatted);
  }
  return g_string_free (text, FALSE);
}

static gboolean
write_config (void)
{
  char *path;
  char *directory;
  GKeyFile *file;
  char *data = NULL;
  gsize length = 0;
  char *temporary = NULL;
  int descriptor = -1;
  gboolean ok = FALSE;
  int index;

  path = eog_crop_memory_config_path ();
  directory = g_path_get_dirname (path);
  if (g_mkdir_with_parents (directory, 0700) != 0) {
    g_free (directory);
    g_free (path);
    return FALSE;
  }

  file = g_key_file_new ();
  g_key_file_load_from_file (file, path, G_KEY_FILE_KEEP_COMMENTS | G_KEY_FILE_KEEP_TRANSLATIONS, NULL);
  if (have_rect) {
    g_key_file_set_integer (file, "Crop", "LastSelectionX", remembered.x);
    g_key_file_set_integer (file, "Crop", "LastSelectionY", remembered.y);
    g_key_file_set_integer (file, "Crop", "LastSelectionWidth", remembered.width);
    g_key_file_set_integer (file, "Crop", "LastSelectionHeight", remembered.height);
  }
  for (index = 0; index < style_count; index++) {
    char *formatted = eog_editor_color_format (styles[index].color);
    g_key_file_set_string (file, styles[index].name, "Color", formatted);
    g_key_file_set_integer (file, styles[index].name, "StrokeWidth", styles[index].stroke);
    g_free (formatted);
  }
  if (rectangle_known) {
    char *border = eog_editor_color_format (rectangle_border);
    char *fill = eog_editor_color_format (rectangle_fill);
    g_key_file_set_string (file, "Rectangle", "BorderColor", border);
    g_key_file_set_string (file, "Rectangle", "FillColor", fill);
    g_key_file_set_integer (file, "Rectangle", "StrokeWidth", rectangle_stroke);
    g_key_file_set_string (file, "Rectangle", "Mode", rectangle_mode_text (rectangle_mode));
    g_key_file_set_integer (file, "Rectangle", "CornerRadius", rectangle_radius);
    g_free (border);
    g_free (fill);
  }
  if (ellipse_known) {
    char *border = eog_editor_color_format (ellipse_border);
    char *fill = eog_editor_color_format (ellipse_fill);
    g_key_file_set_string (file, "Ellipse", "BorderColor", border);
    g_key_file_set_string (file, "Ellipse", "FillColor", fill);
    g_key_file_set_integer (file, "Ellipse", "StrokeWidth", ellipse_stroke);
    g_key_file_set_string (file, "Ellipse", "Mode", rectangle_mode_text (ellipse_mode));
    g_free (border);
    g_free (fill);
  }
  if (pencil_smoothing_known) {
    g_key_file_set_string (file, "Pencil", "Smoothing", pencil_smoothing_text (pencil_smoothing));
  }
  if (text_prefs_known) {
    char *color;
    g_key_file_set_string (file, "Text", "FontFamily", text_prefs.font_family);
    g_key_file_set_integer (file, "Text", "FontSize", text_prefs.font_size);
    g_key_file_set_boolean (file, "Text", "Bold", text_prefs.bold);
    g_key_file_set_boolean (file, "Text", "Italic", text_prefs.italic);
    g_key_file_set_boolean (file, "Text", "Underline", text_prefs.underline);
    g_key_file_set_string (file, "Text", "Alignment",
                           text_prefs.align == 1 ? "center" :
                           text_prefs.align == 2 ? "right" : "left");
    color = eog_editor_color_format (text_prefs.color);
    g_key_file_set_string (file, "Text", "Color", color);
    g_free (color);
    g_key_file_set_boolean (file, "Text", "OutlineEnabled", text_prefs.outline_enabled);
    g_key_file_set_integer (file, "Text", "OutlineWidth", text_prefs.outline_width);
    color = eog_editor_color_format (text_prefs.outline_color);
    g_key_file_set_string (file, "Text", "OutlineColor", color);
    g_free (color);
    g_key_file_set_boolean (file, "Text", "BackgroundEnabled", text_prefs.background_enabled);
    color = eog_editor_color_format (text_prefs.background_color);
    g_key_file_set_string (file, "Text", "BackgroundColor", color);
    g_free (color);
    if (g_key_file_has_key (file, "Text", "Padding", NULL))
      g_key_file_remove_key (file, "Text", "Padding", NULL);
    if (g_key_file_has_key (file, "Text", "CornerRadius", NULL))
      g_key_file_remove_key (file, "Text", "CornerRadius", NULL);
  }
  if (recent_known) {
    char *joined = recent_text ();
    g_key_file_set_string (file, "Colors", "Recent", joined);
    g_free (joined);
  }
  data = g_key_file_to_data (file, &length, NULL);
  g_key_file_free (file);
  if (data == NULL) {
    g_free (directory);
    g_free (path);
    return FALSE;
  }

  temporary = g_strdup_printf ("%s/.editor-ini-XXXXXX", directory);
  descriptor = g_mkstemp (temporary);
  if (descriptor >= 0 &&
      write (descriptor, data, length) == (ssize_t) length &&
      fsync (descriptor) == 0 &&
      fchmod (descriptor, 0600) == 0 &&
      close (descriptor) == 0) {
    descriptor = -1;
    if (rename (temporary, path) == 0) {
      g_free (temporary);
      temporary = NULL;
      ok = TRUE;
    }
  }

  if (descriptor >= 0)
    close (descriptor);
  if (temporary != NULL)
    unlink (temporary);
  g_free (temporary);
  g_free (data);
  g_free (directory);
  g_free (path);
  return ok;
}

static gboolean
file_is_newer (const char *path)
{
  struct stat status;
  gint64 mtime;

  if (stat (path, &status) != 0)
    return FALSE;
  mtime = (gint64) status.st_mtim.tv_sec * G_USEC_PER_SEC + status.st_mtim.tv_nsec / 1000;
  return mtime > changed_usec;
}

void
eog_crop_memory_flush (void)
{
  char *path;

  if (write_timer != 0) {
    g_source_remove (write_timer);
    write_timer = 0;
  }
  if (!dirty)
    return;

  path = eog_crop_memory_config_path ();
  if (file_is_newer (path) && adopt_file (path)) {
    dirty = FALSE;
    g_free (path);
    return;
  }

  if (write_config ()) {
    dirty = FALSE;
    note_mtime (path);
    changed_usec = 0;
  }
  g_free (path);
}

static gboolean
flush_timeout (gpointer data)
{
  (void) data;
  write_timer = 0;
  eog_crop_memory_flush ();
  return G_SOURCE_REMOVE;
}

static void
schedule_write (void)
{
  dirty = TRUE;
  if (changed_usec == 0)
    changed_usec = g_get_real_time ();
  if (write_timer != 0)
    g_source_remove (write_timer);
  write_timer = g_timeout_add (EOG_EDITOR_PREFS_DEBOUNCE_MS, flush_timeout, NULL);
}

void
eog_crop_memory_remember (const EogCropRect *rect)
{
  if (rect == NULL || rect->width < 1 || rect->height < 1 || rect->x < 0 || rect->y < 0)
    return;

  ensure_loaded ();
  if (have_rect &&
      remembered.x == rect->x && remembered.y == rect->y &&
      remembered.width == rect->width && remembered.height == rect->height)
    return;

  remembered = *rect;
  have_rect = TRUE;
  changed_usec = g_get_real_time ();
  schedule_write ();
}

void
eog_crop_memory_set_pending_for_test (const EogCropRect *rect, gint64 change_time)
{
  if (write_timer != 0) {
    g_source_remove (write_timer);
    write_timer = 0;
  }
  remembered = *rect;
  have_rect = TRUE;
  dirty = TRUE;
  loaded = TRUE;
  changed_usec = change_time;
}

void
eog_crop_memory_reset_for_tests (void)
{
  if (write_timer != 0) {
    g_source_remove (write_timer);
    write_timer = 0;
  }
  g_free (config_directory);
  config_directory = NULL;
  free_styles ();
  have_rect = FALSE;
  dirty = FALSE;
  loaded = FALSE;
  changed_usec = 0;
  recent_count = 0;
  recent_known = FALSE;
  rectangle_border = EOG_EDITOR_RECT_BORDER_DEFAULT;
  rectangle_fill = EOG_EDITOR_RECT_FILL_DEFAULT;
  rectangle_stroke = EOG_EDITOR_RECT_WIDTH_DEFAULT;
  rectangle_mode = 0;
  rectangle_radius = 0;
  rectangle_known = FALSE;
  ellipse_border = EOG_EDITOR_ELLIPSE_BORDER_DEFAULT;
  ellipse_fill = EOG_EDITOR_ELLIPSE_FILL_DEFAULT;
  ellipse_stroke = EOG_EDITOR_ELLIPSE_WIDTH_DEFAULT;
  ellipse_mode = 0;
  ellipse_known = FALSE;
  pencil_smoothing = EOG_EDITOR_PENCIL_SMOOTH_DEFAULT;
  pencil_smoothing_known = FALSE;
  text_prefs_reset_defaults ();
  text_prefs_known = FALSE;
  memset (&remembered, 0, sizeof remembered);
}

gboolean
eog_crop_memory_should_store (EogCropRememberReason reason,
                              const EogCropRect *rect,
                              int image_width,
                              int image_height)
{
  if (reason != EOG_CROP_REMEMBER_DRAG &&
      reason != EOG_CROP_REMEMBER_MOVE &&
      reason != EOG_CROP_REMEMBER_RESIZE &&
      reason != EOG_CROP_REMEMBER_NUDGE &&
      reason != EOG_CROP_REMEMBER_COPY &&
      reason != EOG_CROP_REMEMBER_APPLY &&
      reason != EOG_CROP_REMEMBER_EXPORT)
    return FALSE;
  if (rect == NULL || rect->x < 0 || rect->y < 0 || rect->width < 1 || rect->height < 1)
    return FALSE;
  if (image_width > 0 && image_height > 0 &&
      rect->x == 0 && rect->y == 0 &&
      rect->width == image_width && rect->height == image_height)
    return FALSE;
  return TRUE;
}

gboolean
eog_crop_memory_should_restore (EogCropRestoreWhen when)
{
  return when == EOG_CROP_RESTORE_ENTER;
}

gboolean
eog_crop_selection_fits (const EogCropRect *rect, int image_width, int image_height)
{
  if (rect == NULL || image_width < 1 || image_height < 1)
    return FALSE;
  if (rect->x < 0 || rect->y < 0 || rect->width < 1 || rect->height < 1)
    return FALSE;
  if (rect->width > image_width || rect->height > image_height)
    return FALSE;
  if (rect->x > image_width - rect->width)
    return FALSE;
  if (rect->y > image_height - rect->height)
    return FALSE;
  return TRUE;
}

static void
default_style (const char *tool, guint32 *color, int *stroke)
{
  if (g_strcmp0 (tool, "Line") == 0) {
    *color = EOG_EDITOR_LINE_COLOR_DEFAULT;
    *stroke = EOG_EDITOR_LINE_WIDTH_DEFAULT;
  } else if (g_strcmp0 (tool, "Pencil") == 0) {
    *color = EOG_EDITOR_PENCIL_COLOR_DEFAULT;
    *stroke = EOG_EDITOR_PENCIL_WIDTH_DEFAULT;
  } else {
    *color = 0;
    *stroke = EOG_EDITOR_LINE_WIDTH_DEFAULT;
  }
}

void
eog_editor_prefs_get_style (const char *tool, guint32 *color, int *stroke)
{
  int index;
  guint32 fallback_color;
  int fallback_stroke;

  ensure_loaded ();
  default_style (tool, &fallback_color, &fallback_stroke);
  for (index = 0; index < style_count; index++) {
    if (g_strcmp0 (styles[index].name, tool) == 0) {
      fallback_color = styles[index].color;
      fallback_stroke = styles[index].stroke;
      break;
    }
  }
  if (color != NULL)
    *color = fallback_color;
  if (stroke != NULL)
    *stroke = fallback_stroke;
}

void
eog_editor_prefs_get_rectangle (guint32 *border,
                                guint32 *fill,
                                int *stroke,
                                int *mode,
                                int *radius)
{
  ensure_loaded ();
  if (border != NULL)
    *border = rectangle_border;
  if (fill != NULL)
    *fill = rectangle_fill;
  if (stroke != NULL)
    *stroke = rectangle_stroke;
  if (mode != NULL)
    *mode = rectangle_mode;
  if (radius != NULL)
    *radius = rectangle_radius;
}

void
eog_editor_prefs_set_rectangle (guint32 border,
                                guint32 fill,
                                int stroke,
                                int mode,
                                int radius)
{
  if (stroke < 1 || stroke > 100 || radius < 0 || radius > EOG_EDITOR_RECT_RADIUS_MAX)
    return;
  if (mode < 0 || mode > 2)
    mode = 0;
  ensure_loaded ();
  border &= 0xFFFFFFu;
  fill &= 0xFFFFFFu;
  if (rectangle_known &&
      rectangle_border == border &&
      rectangle_fill == fill &&
      rectangle_stroke == stroke &&
      rectangle_mode == mode &&
      rectangle_radius == radius)
    return;
  rectangle_border = border;
  rectangle_fill = fill;
  rectangle_stroke = stroke;
  rectangle_mode = mode;
  rectangle_radius = radius;
  rectangle_known = TRUE;
  changed_usec = g_get_real_time ();
  schedule_write ();
}

void
eog_editor_prefs_get_ellipse (guint32 *border,
                             guint32 *fill,
                             int *stroke,
                             int *mode)
{
  ensure_loaded ();
  if (border != NULL)
    *border = ellipse_border;
  if (fill != NULL)
    *fill = ellipse_fill;
  if (stroke != NULL)
    *stroke = ellipse_stroke;
  if (mode != NULL)
    *mode = ellipse_mode;
}

void
eog_editor_prefs_set_ellipse (guint32 border,
                             guint32 fill,
                             int stroke,
                             int mode)
{
  if (stroke < 1 || stroke > 100)
    return;
  if (mode < 0 || mode > 2)
    mode = 0;
  ensure_loaded ();
  border &= 0xFFFFFFu;
  fill &= 0xFFFFFFu;
  if (ellipse_known &&
      ellipse_border == border &&
      ellipse_fill == fill &&
      ellipse_stroke == stroke &&
      ellipse_mode == mode)
    return;
  ellipse_border = border;
  ellipse_fill = fill;
  ellipse_stroke = stroke;
  ellipse_mode = mode;
  ellipse_known = TRUE;
  changed_usec = g_get_real_time ();
  schedule_write ();
}

void
eog_editor_prefs_get_pencil (guint32 *color, int *stroke, int *smoothing)
{
  ensure_loaded ();
  eog_editor_prefs_get_style ("Pencil", color, stroke);
  if (smoothing != NULL)
    *smoothing = pencil_smoothing;
}

void
eog_editor_prefs_set_pencil (guint32 color, int stroke, int smoothing)
{
  if (stroke < 1 || stroke > 100)
    return;
  if (smoothing < 0)
    smoothing = 0;
  if (smoothing > 3)
    smoothing = 3;
  eog_editor_prefs_set_style ("Pencil", color, stroke);
  ensure_loaded ();
  if (pencil_smoothing_known && pencil_smoothing == smoothing)
    return;
  pencil_smoothing = smoothing;
  pencil_smoothing_known = TRUE;
  changed_usec = g_get_real_time ();
  schedule_write ();
}

void
eog_editor_prefs_get_text (EogEditorTextPrefs *prefs)
{
  ensure_loaded ();
  if (prefs == NULL)
    return;
  if (!text_prefs_known)
    text_prefs_reset_defaults ();
  *prefs = text_prefs;
}

void
eog_editor_prefs_set_text (const EogEditorTextPrefs *prefs)
{
  EogEditorTextPrefs next;

  if (prefs == NULL)
    return;
  ensure_loaded ();
  next = *prefs;
  if (next.font_family[0] == '\0')
    g_strlcpy (next.font_family, EOG_EDITOR_TEXT_FONT_PREF_DEFAULT, sizeof next.font_family);
  if (next.font_size < 1)
    next.font_size = 1;
  if (next.font_size > 512)
    next.font_size = 512;
  if (next.align < 0)
    next.align = 0;
  if (next.align > 2)
    next.align = 2;
  next.color &= 0xFFFFFFu;
  next.outline_color &= 0xFFFFFFu;
  next.background_color &= 0xFFFFFFu;
  if (next.outline_width < 1)
    next.outline_width = 1;
  if (next.outline_width > 32)
    next.outline_width = 32;
  if (text_prefs_known &&
      memcmp (&text_prefs, &next, sizeof next) == 0)
    return;
  text_prefs = next;
  text_prefs_known = TRUE;
  changed_usec = g_get_real_time ();
  schedule_write ();
}

void
eog_editor_prefs_set_style (const char *tool, guint32 color, int stroke)
{
  guint32 current_color;
  int current_stroke;

  if (tool == NULL || tool[0] == '\0' || stroke < 1 || stroke > 100)
    return;
  eog_editor_prefs_get_style (tool, &current_color, &current_stroke);
  if (current_color == (color & 0xFFFFFFu) && current_stroke == stroke && style_count > 0) {
    int index;
    for (index = 0; index < style_count; index++) {
      if (g_strcmp0 (styles[index].name, tool) == 0)
        return;
    }
  }
  remember_style (tool, color, stroke);
  changed_usec = g_get_real_time ();
  schedule_write ();
}

int
eog_editor_prefs_recent (guint32 *colors, int max_count)
{
  int count;

  ensure_loaded ();
  count = recent_count;
  if (max_count < count)
    count = max_count;
  if (colors != NULL && count > 0)
    memcpy (colors, recent_colors, (size_t) count * sizeof (guint32));
  return count;
}

void
eog_editor_prefs_push_recent (guint32 color)
{
  int before = recent_count;
  guint32 first = recent_count > 0 ? recent_colors[0] : 0;
  guint32 normalized = color & 0xFFFFFFu;

  ensure_loaded ();
  eog_editor_colors_push (recent_colors, &recent_count, normalized);
  if (g_getenv ("EOG_EDITOR_DEBUG") != NULL &&
      g_strcmp0 (g_getenv ("EOG_EDITOR_DEBUG"), "0") != 0) {
    g_printerr ("[Editor][RecentColors] push #%06X before=%d after=%d front=#%06X\n",
                normalized,
                before,
                recent_count,
                recent_count > 0 ? recent_colors[0] : 0u);
  }
  if (recent_known && recent_count == before && recent_colors[0] == first)
    return;
  recent_known = TRUE;
  changed_usec = g_get_real_time ();
  schedule_write ();
}
