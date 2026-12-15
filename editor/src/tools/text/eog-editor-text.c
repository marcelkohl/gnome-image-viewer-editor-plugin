#include "eog-editor-text.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static char *
dup_string (const char *text)
{
  size_t length;
  char *copy;

  if (text == NULL)
    text = "";
  length = strlen (text);
  copy = malloc (length + 1);
  if (copy == NULL)
    return NULL;
  memcpy (copy, text, length + 1);
  return copy;
}

static void
rgb_source (cairo_t *cr, unsigned rgb, double alpha)
{
  cairo_set_source_rgba (cr,
                         ((rgb >> 16) & 255) / 255.0,
                         ((rgb >> 8) & 255) / 255.0,
                         (rgb & 255) / 255.0,
                         alpha);
}

static void
clamp_style (EogEditorText *text)
{
  if (text->font_size < EOG_EDITOR_TEXT_SIZE_MIN)
    text->font_size = EOG_EDITOR_TEXT_SIZE_MIN;
  if (text->font_size > EOG_EDITOR_TEXT_SIZE_MAX)
    text->font_size = EOG_EDITOR_TEXT_SIZE_MAX;
  if (text->align < EOG_EDITOR_TEXT_ALIGN_LEFT)
    text->align = EOG_EDITOR_TEXT_ALIGN_LEFT;
  if (text->align > EOG_EDITOR_TEXT_ALIGN_RIGHT)
    text->align = EOG_EDITOR_TEXT_ALIGN_RIGHT;
  text->color &= 0xFFFFFFu;
  text->outline_color &= 0xFFFFFFu;
  text->background_color &= 0xFFFFFFu;
  if (text->outline_width < 1)
    text->outline_width = 1;
  if (text->outline_width > EOG_EDITOR_TEXT_OUTLINE_WIDTH_MAX)
    text->outline_width = EOG_EDITOR_TEXT_OUTLINE_WIDTH_MAX;
  /* Decorative padding and corner radius are out of scope for Text. */
  text->padding = 0;
  text->radius = 0;
}

void
eog_editor_text_defaults (EogEditorText *text)
{
  if (text == NULL)
    return;
  memset (text, 0, sizeof *text);
  text->font_family = dup_string (EOG_EDITOR_TEXT_FONT_DEFAULT);
  text->content = dup_string ("");
  text->font_size = EOG_EDITOR_TEXT_SIZE_DEFAULT;
  text->align = EOG_EDITOR_TEXT_ALIGN_LEFT;
  text->color = EOG_EDITOR_TEXT_COLOR_DEFAULT;
  text->outline_enabled = false;
  text->outline_width = EOG_EDITOR_TEXT_OUTLINE_WIDTH_DEFAULT;
  text->outline_color = EOG_EDITOR_TEXT_OUTLINE_COLOR_DEFAULT;
  text->background_enabled = false;
  text->background_color = EOG_EDITOR_TEXT_BACKGROUND_COLOR_DEFAULT;
  text->padding = EOG_EDITOR_TEXT_PADDING_DEFAULT;
  text->radius = EOG_EDITOR_TEXT_RADIUS_DEFAULT;
}

void
eog_editor_text_init (EogEditorText *text,
                     double x,
                     double y,
                     double width,
                     double height,
                     const char *content,
                     const char *font_family,
                     int font_size,
                     bool bold,
                     bool italic,
                     bool underline,
                     int align,
                     unsigned color)
{
  if (text == NULL)
    return;
  /* Do not free prior pointers; destination may be uninitialized. */
  memset (text, 0, sizeof *text);
  text->x = x;
  text->y = y;
  text->width = width;
  text->height = height;
  text->content = dup_string (content != NULL ? content : "");
  text->font_family = dup_string (font_family != NULL && font_family[0] != '\0'
                                  ? font_family
                                  : EOG_EDITOR_TEXT_FONT_DEFAULT);
  text->font_size = font_size;
  text->bold = bold;
  text->italic = italic;
  text->underline = underline;
  text->align = align;
  text->color = color;
  text->outline_enabled = false;
  text->outline_width = EOG_EDITOR_TEXT_OUTLINE_WIDTH_DEFAULT;
  text->outline_color = EOG_EDITOR_TEXT_OUTLINE_COLOR_DEFAULT;
  text->background_enabled = false;
  text->background_color = EOG_EDITOR_TEXT_BACKGROUND_COLOR_DEFAULT;
  text->padding = EOG_EDITOR_TEXT_PADDING_DEFAULT;
  text->radius = EOG_EDITOR_TEXT_RADIUS_DEFAULT;
  clamp_style (text);
}

void
eog_editor_text_clear (EogEditorText *text)
{
  if (text == NULL)
    return;
  free (text->content);
  free (text->font_family);
  memset (text, 0, sizeof *text);
}

void
eog_editor_text_copy (EogEditorText *destination, const EogEditorText *source)
{
  EogEditorText copy;
  char *content;
  char *family;

  if (destination == NULL)
    return;
  if (source == NULL) {
    memset (destination, 0, sizeof *destination);
    return;
  }
  content = dup_string (source->content != NULL ? source->content : "");
  family = dup_string (source->font_family != NULL && source->font_family[0] != '\0'
                       ? source->font_family
                       : EOG_EDITOR_TEXT_FONT_DEFAULT);
  if (destination == source) {
    free (destination->content);
    free (destination->font_family);
    destination->content = content;
    destination->font_family = family;
    return;
  }
  /* Destination may be uninitialized; do not free prior pointers here.
   * Use eog_editor_text_assign to replace an already-owned text. */
  copy = *source;
  copy.content = content;
  copy.font_family = family;
  *destination = copy;
}

void
eog_editor_text_assign (EogEditorText *destination, const EogEditorText *source)
{
  EogEditorText copy;

  if (destination == NULL || source == NULL)
    return;
  eog_editor_text_copy (&copy, source);
  eog_editor_text_clear (destination);
  *destination = copy;
}

bool
eog_editor_text_set_content (EogEditorText *text, const char *content)
{
  char *copy;

  if (text == NULL)
    return false;
  copy = dup_string (content != NULL ? content : "");
  if (copy == NULL)
    return false;
  free (text->content);
  text->content = copy;
  return true;
}

bool
eog_editor_text_set_font_family (EogEditorText *text, const char *font_family)
{
  char *copy;

  if (text == NULL)
    return false;
  copy = dup_string (font_family != NULL && font_family[0] != '\0'
                     ? font_family
                     : EOG_EDITOR_TEXT_FONT_DEFAULT);
  if (copy == NULL)
    return false;
  free (text->font_family);
  text->font_family = copy;
  return true;
}

bool
eog_editor_text_content_meaningful (const char *content)
{
  const unsigned char *cursor;

  if (content == NULL)
    return false;
  for (cursor = (const unsigned char *) content; *cursor != '\0'; cursor++) {
    if (!isspace (*cursor))
      return true;
  }
  return false;
}

bool
eog_editor_text_is_drawable (const EogEditorText *text)
{
  return text != NULL &&
         eog_editor_rect_is_drawable (text->width, text->height) &&
         text->content != NULL &&
         text->font_family != NULL;
}

bool
eog_editor_text_equal (const EogEditorText *first, const EogEditorText *second)
{
  if (first == second)
    return true;
  if (first == NULL || second == NULL)
    return false;
  return first->id == second->id &&
         fabs (first->x - second->x) < 0.001 &&
         fabs (first->y - second->y) < 0.001 &&
         fabs (first->width - second->width) < 0.001 &&
         fabs (first->height - second->height) < 0.001 &&
         first->font_size == second->font_size &&
         first->bold == second->bold &&
         first->italic == second->italic &&
         first->underline == second->underline &&
         first->align == second->align &&
         first->color == second->color &&
         first->outline_enabled == second->outline_enabled &&
         first->outline_width == second->outline_width &&
         first->outline_color == second->outline_color &&
         first->background_enabled == second->background_enabled &&
         first->background_color == second->background_color &&
         first->padding == second->padding &&
         first->radius == second->radius &&
         strcmp (first->content != NULL ? first->content : "",
                 second->content != NULL ? second->content : "") == 0 &&
         strcmp (first->font_family != NULL ? first->font_family : "",
                 second->font_family != NULL ? second->font_family : "") == 0;
}

void
eog_editor_text_from_corners (double x1,
                             double y1,
                             double x2,
                             double y2,
                             double *x,
                             double *y,
                             double *width,
                             double *height)
{
  eog_editor_rect_from_corners (x1, y1, x2, y2, x, y, width, height);
}

void
eog_editor_text_translate (EogEditorText *text,
                          double dx,
                          double dy,
                          double image_width,
                          double image_height)
{
  EogEditorRect box;

  if (text == NULL)
    return;
  box.x = text->x;
  box.y = text->y;
  box.width = text->width;
  box.height = text->height;
  eog_editor_rect_translate (&box, dx, dy, image_width, image_height);
  text->x = box.x;
  text->y = box.y;
  text->width = box.width;
  text->height = box.height;
}

void
eog_editor_text_resize (const EogEditorText *origin,
                       EogEditorRectHit handle,
                       double dx,
                       double dy,
                       bool proportional,
                       double image_width,
                       double image_height,
                       EogEditorText *result)
{
  EogEditorRect box;
  EogEditorRect resized;

  if (origin == NULL || result == NULL)
    return;
  eog_editor_text_copy (result, origin);
  box.x = origin->x;
  box.y = origin->y;
  box.width = origin->width;
  box.height = origin->height;
  eog_editor_rect_resize (&box, handle, dx, dy, proportional, image_width, image_height, &resized);
  result->x = resized.x;
  result->y = resized.y;
  result->width = resized.width;
  result->height = resized.height;
}

bool
eog_editor_text_contains (const EogEditorText *text,
                         double image_x,
                         double image_y,
                         double tolerance)
{
  if (text == NULL || !eog_editor_text_is_drawable (text))
    return false;
  return image_x >= text->x - tolerance &&
         image_x <= text->x + text->width + tolerance &&
         image_y >= text->y - tolerance &&
         image_y <= text->y + text->height + tolerance;
}

int
eog_editor_text_effective_padding (const EogEditorText *text)
{
  (void) text;
  return 0;
}

int
eog_editor_text_effective_radius (const EogEditorText *text)
{
  (void) text;
  return 0;
}

void
eog_editor_text_layout_box (const EogEditorText *text,
                           double *x,
                           double *y,
                           double *width,
                           double *height)
{
  int padding;

  if (text == NULL)
    return;
  padding = eog_editor_text_effective_padding (text);
  if (x != NULL)
    *x = text->x + padding;
  if (y != NULL)
    *y = text->y + padding;
  if (width != NULL) {
    *width = text->width - padding * 2.0;
    if (*width < 1.0)
      *width = 1.0;
  }
  if (height != NULL) {
    *height = text->height - padding * 2.0;
    if (*height < 1.0)
      *height = 1.0;
  }
}

const char *
eog_editor_text_resolve_family (const char *requested)
{
  /* Pango substitutes missing families at layout time. Avoid enumerating the
   * system font map here: that triggers large Fontconfig allocations that
   * LeakSanitizer reports as process-exit leaks in short headless tests. */
  if (requested == NULL || requested[0] == '\0')
    return EOG_EDITOR_TEXT_FONT_DEFAULT;
  return requested;
}

static PangoAlignment
pango_align (int align)
{
  if (align == EOG_EDITOR_TEXT_ALIGN_CENTER)
    return PANGO_ALIGN_CENTER;
  if (align == EOG_EDITOR_TEXT_ALIGN_RIGHT)
    return PANGO_ALIGN_RIGHT;
  return PANGO_ALIGN_LEFT;
}

PangoLayout *
eog_editor_text_create_layout (PangoContext *context, const EogEditorText *text)
{
  PangoLayout *layout;
  PangoFontDescription *desc;
  PangoAttrList *attrs;
  double layout_x;
  double layout_y;
  double layout_width;
  double layout_height;
  const char *family;

  if (text == NULL)
    return NULL;
  if (context == NULL) {
    context = pango_font_map_create_context (pango_cairo_font_map_get_default ());
    if (context == NULL)
      return NULL;
    layout = pango_layout_new (context);
    g_object_unref (context);
  } else {
    /* Caller retains ownership of context. */
    layout = pango_layout_new (context);
  }
  if (layout == NULL)
    return NULL;

  eog_editor_text_layout_box (text, &layout_x, &layout_y, &layout_width, &layout_height);
  family = eog_editor_text_resolve_family (text->font_family);
  desc = pango_font_description_new ();
  pango_font_description_set_family (desc, family);
  pango_font_description_set_absolute_size (desc, (double) text->font_size * PANGO_SCALE);
  pango_font_description_set_weight (desc, text->bold ? PANGO_WEIGHT_BOLD : PANGO_WEIGHT_NORMAL);
  pango_font_description_set_style (desc, text->italic ? PANGO_STYLE_ITALIC : PANGO_STYLE_NORMAL);
  pango_layout_set_font_description (layout, desc);
  pango_font_description_free (desc);

  pango_layout_set_text (layout, text->content != NULL ? text->content : "", -1);
  pango_layout_set_width (layout, (int) (layout_width * PANGO_SCALE));
  pango_layout_set_wrap (layout, PANGO_WRAP_WORD_CHAR);
  pango_layout_set_alignment (layout, pango_align (text->align));

  if (text->underline) {
    attrs = pango_attr_list_new ();
    pango_attr_list_insert (attrs, pango_attr_underline_new (PANGO_UNDERLINE_SINGLE));
    pango_layout_set_attributes (layout, attrs);
    pango_attr_list_unref (attrs);
  }
  return layout;
}

double
eog_editor_text_layout_height (PangoContext *context, const EogEditorText *text)
{
  PangoLayout *layout;
  PangoRectangle ink;
  PangoRectangle logical;
  double height;

  layout = eog_editor_text_create_layout (context, text);
  if (layout == NULL)
    return 0.0;
  pango_layout_get_pixel_extents (layout, &ink, &logical);
  height = logical.height;
  if (ink.height + ink.y > height)
    height = ink.height + ink.y;
  if (text != NULL && text->outline_enabled)
    height += text->outline_width;
  g_object_unref (layout);
  return height;
}

bool
eog_editor_text_fit_height (EogEditorText *text,
                           PangoContext *context,
                           double image_height)
{
  /* Fixed user-defined geometry: layout never mutates the box. */
  (void) text;
  (void) context;
  (void) image_height;
  return false;
}

bool
eog_editor_text_overflows (PangoContext *context, const EogEditorText *text)
{
  double layout_x;
  double layout_y;
  double layout_width;
  double layout_height;
  double content_height;

  if (text == NULL)
    return false;
  eog_editor_text_layout_box (text, &layout_x, &layout_y, &layout_width, &layout_height);
  content_height = eog_editor_text_layout_height (context, text);
  return content_height > layout_height + 0.5;
}

static void
paint_background (cairo_t *cr, const EogEditorText *text, double offset_x, double offset_y)
{
  if (!text->background_enabled)
    return;
  eog_editor_rect_paint (cr,
                         text->x - offset_x,
                         text->y - offset_y,
                         text->width,
                         text->height,
                         0.0,
                         1.0,
                         EOG_EDITOR_RECT_FILL,
                         text->background_color,
                         text->background_color);
}

static void
paint_outline_only (cairo_t *cr, const EogEditorText *text, double offset_x, double offset_y)
{
  PangoLayout *layout;
  double layout_x;
  double layout_y;
  double layout_width;
  double layout_height;
  PangoContext *pango_context;

  if (!text->outline_enabled || text->outline_width <= 0)
    return;

  pango_context = pango_cairo_create_context (cr);
  layout = eog_editor_text_create_layout (pango_context, text);
  g_object_unref (pango_context);
  if (layout == NULL)
    return;

  eog_editor_text_layout_box (text, &layout_x, &layout_y, &layout_width, &layout_height);
  cairo_save (cr);
  cairo_rectangle (cr, text->x - offset_x, text->y - offset_y, text->width, text->height);
  cairo_clip (cr);
  cairo_move_to (cr, layout_x - offset_x, layout_y - offset_y);
  pango_cairo_layout_path (cr, layout);
  rgb_source (cr, text->outline_color, 1.0);
  cairo_set_line_width (cr, text->outline_width * 2.0);
  cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  cairo_stroke (cr);
  cairo_restore (cr);
  g_object_unref (layout);
}

static void
paint_glyphs (cairo_t *cr, const EogEditorText *text, double offset_x, double offset_y)
{
  PangoLayout *layout;
  double layout_x;
  double layout_y;
  double layout_width;
  double layout_height;
  PangoContext *pango_context;

  pango_context = pango_cairo_create_context (cr);
  layout = eog_editor_text_create_layout (pango_context, text);
  g_object_unref (pango_context);
  if (layout == NULL)
    return;
  eog_editor_text_layout_box (text, &layout_x, &layout_y, &layout_width, &layout_height);
  cairo_save (cr);
  cairo_rectangle (cr, text->x - offset_x, text->y - offset_y, text->width, text->height);
  cairo_clip (cr);
  cairo_move_to (cr, layout_x - offset_x, layout_y - offset_y);

  if (text->outline_enabled && text->outline_width > 0) {
    pango_cairo_layout_path (cr, layout);
    rgb_source (cr, text->outline_color, 1.0);
    cairo_set_line_width (cr, text->outline_width * 2.0);
    cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
    cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
    cairo_stroke (cr);
    cairo_move_to (cr, layout_x - offset_x, layout_y - offset_y);
  }

  rgb_source (cr, text->color, 1.0);
  pango_cairo_show_layout (cr, layout);
  cairo_restore (cr);
  g_object_unref (layout);
}

void
eog_editor_text_paint (cairo_t *cr,
                      const EogEditorText *text,
                      double offset_x,
                      double offset_y)
{
  if (cr == NULL || !eog_editor_text_is_drawable (text))
    return;
  paint_background (cr, text, offset_x, offset_y);
  paint_glyphs (cr, text, offset_x, offset_y);
}

void
eog_editor_text_paint_chrome (cairo_t *cr,
                             const EogEditorText *text,
                             double offset_x,
                             double offset_y)
{
  if (cr == NULL || text == NULL || !eog_editor_rect_is_drawable (text->width, text->height))
    return;
  paint_background (cr, text, offset_x, offset_y);
  paint_outline_only (cr, text, offset_x, offset_y);
}

void
eog_editor_text_paint_overflow (cairo_t *cr,
                               const EogEditorText *text,
                               double offset_x,
                               double offset_y)
{
  double marker = 8.0;
  double right;
  double bottom;

  if (cr == NULL || text == NULL)
    return;
  right = text->x - offset_x + text->width;
  bottom = text->y - offset_y + text->height;
  if (marker > text->width * 0.35)
    marker = text->width * 0.35;
  if (marker > text->height * 0.35)
    marker = text->height * 0.35;
  if (marker < 4.0)
    marker = 4.0;

  cairo_save (cr);
  cairo_set_source_rgba (cr, 0.85, 0.15, 0.1, 0.92);
  cairo_move_to (cr, right, bottom - marker);
  cairo_line_to (cr, right, bottom);
  cairo_line_to (cr, right - marker, bottom);
  cairo_close_path (cr);
  cairo_fill (cr);
  cairo_restore (cr);
}

void
eog_editor_text_paint_creation_guide (cairo_t *cr,
                                     double x,
                                     double y,
                                     double width,
                                     double height)
{
  static const double dashes[] = { 4.0, 3.0 };
  double stroke_w;
  double stroke_h;

  if (cr == NULL || width < 1.0 || height < 1.0)
    return;

  /* Keep a paintable path even for 1×1 boxes (width-1 would otherwise be 0). */
  stroke_w = width > 1.0 ? width - 1.0 : 1.0;
  stroke_h = height > 1.0 ? height - 1.0 : 1.0;

  cairo_save (cr);
  cairo_new_path (cr);
  cairo_rectangle (cr, x + 0.5, y + 0.5, stroke_w, stroke_h);
  cairo_set_dash (cr, dashes, 2, 0.0);
  cairo_set_line_width (cr, 3.0);
  cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.70);
  cairo_stroke_preserve (cr);
  cairo_set_line_width (cr, 1.0);
  cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 0.95);
  cairo_stroke (cr);
  cairo_restore (cr);
}

int
eog_editor_text_creation_guide_visible_pixels (int width, int height)
{
  cairo_surface_t *surface;
  cairo_t *cr;
  unsigned char *data;
  int stride;
  int x;
  int y;
  int visible = 0;
  const int pad = 4;
  int surface_w;
  int surface_h;

  if (width < 1 || height < 1)
    return 0;
  /* Pad so thick two-tone strokes are not clipped away on tiny rectangles. */
  surface_w = width + pad * 2;
  surface_h = height + pad * 2;
  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, surface_w, surface_h);
  if (cairo_surface_status (surface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy (surface);
    return 0;
  }
  cr = cairo_create (surface);
  eog_editor_text_paint_creation_guide (cr, (double) pad, (double) pad,
                                        (double) width, (double) height);
  cairo_surface_flush (surface);
  data = cairo_image_surface_get_data (surface);
  stride = cairo_image_surface_get_stride (surface);
  for (y = 0; y < surface_h; y++) {
    for (x = 0; x < surface_w; x++) {
      unsigned char alpha = data[y * stride + x * 4 + 3];
      if (alpha > 0)
        visible++;
    }
  }
  cairo_destroy (cr);
  cairo_surface_destroy (surface);
  return visible;
}

int
eog_editor_text_align_from_text (const char *text)
{
  if (text == NULL)
    return EOG_EDITOR_TEXT_ALIGN_LEFT;
  if (g_ascii_strcasecmp (text, "center") == 0)
    return EOG_EDITOR_TEXT_ALIGN_CENTER;
  if (g_ascii_strcasecmp (text, "right") == 0)
    return EOG_EDITOR_TEXT_ALIGN_RIGHT;
  return EOG_EDITOR_TEXT_ALIGN_LEFT;
}

const char *
eog_editor_text_align_text (int align)
{
  if (align == EOG_EDITOR_TEXT_ALIGN_CENTER)
    return "center";
  if (align == EOG_EDITOR_TEXT_ALIGN_RIGHT)
    return "right";
  return "left";
}
