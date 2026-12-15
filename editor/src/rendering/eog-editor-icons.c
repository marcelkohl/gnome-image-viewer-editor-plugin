#include "eog-editor-icons.h"

#include <stddef.h>

#ifndef MIN
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#endif

static double
channel_luminance (const EogEditorIconColor *color)
{
  return 0.2126 * color->red + 0.7152 * color->green + 0.0722 * color->blue;
}

void
eog_editor_line_icon_geometry (int width, int height, EogEditorLineIconGeometry *geometry)
{
  double strip_width;

  if (geometry == NULL)
    return;
  if (width < 1)
    width = 1;
  if (height < 1)
    height = 1;

  strip_width = width - 2.0;
  if (strip_width > 20.0)
    strip_width = 20.0;
  if (strip_width < 1.0)
    strip_width = width;
  geometry->strip_width = strip_width;
  geometry->strip_height = 3.0;
  if (geometry->strip_height > height)
    geometry->strip_height = height;
  geometry->strip_x = (width - geometry->strip_width) / 2.0;
  geometry->strip_y = height - 1.0 - geometry->strip_height;
  if (geometry->strip_y < 0.0)
    geometry->strip_y = 0.0;

  geometry->x1 = 2.0;
  geometry->y1 = geometry->strip_y - 3.0;
  geometry->x2 = width - 2.0;
  geometry->y2 = 2.0;
  if (geometry->x2 < geometry->x1)
    geometry->x2 = geometry->x1;
  if (geometry->y1 < geometry->y2)
    geometry->y1 = geometry->y2;
}

bool
eog_editor_icon_foreground (EogEditorIconColor *color, const EogEditorIconColor *background)
{
  double background_luminance = 0.5;
  bool usable;

  if (color == NULL)
    return false;
  if (background != NULL && background->alpha >= 0.2)
    background_luminance = channel_luminance (background);

  usable = color->alpha >= 0.2;
  if (usable && background != NULL && background->alpha >= 0.2) {
    double delta = channel_luminance (color) - background_luminance;
    if (delta < 0.0)
      delta = -delta;
    if (delta < 0.25)
      usable = false;
  }

  if (!usable) {
    double ink = background_luminance > 0.55 ? 0.05 : 0.95;
    color->red = ink;
    color->green = ink;
    color->blue = ink;
  }
  color->alpha = 1.0;
  return usable;
}

void
eog_editor_line_icon_paint (cairo_t *cr,
                            int width,
                            int height,
                            const EogEditorIconColor *foreground,
                            unsigned drawing_rgb)
{
  EogEditorLineIconGeometry geometry;
  EogEditorIconColor ink = { 0.05, 0.05, 0.05, 1.0 };
  const int content_width = 20;
  const int content_height = 22;
  double origin_x;
  double origin_y;
  double red = ((drawing_rgb >> 16) & 255) / 255.0;
  double green = ((drawing_rgb >> 8) & 255) / 255.0;
  double blue = (drawing_rgb & 255) / 255.0;
  double luminance = 0.2126 * red + 0.7152 * green + 0.0722 * blue;

  if (cr == NULL || width < 1 || height < 1)
    return;
  if (foreground != NULL)
    ink = *foreground;
  ink.alpha = 1.0;

  origin_x = (width - content_width) / 2.0;
  origin_y = (height - content_height) / 2.0;
  eog_editor_line_icon_geometry (content_width, content_height, &geometry);

  cairo_save (cr);
  cairo_translate (cr, origin_x, origin_y);
  cairo_rectangle (cr, 0, 0, content_width, content_height);
  cairo_clip (cr);

  cairo_set_source_rgba (cr, ink.red, ink.green, ink.blue, 1.0);
  cairo_set_line_width (cr, 2.0);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  cairo_move_to (cr, geometry.x1, geometry.y1);
  cairo_line_to (cr, geometry.x2, geometry.y2);
  cairo_stroke (cr);

  cairo_set_source_rgba (cr, red, green, blue, 1.0);
  cairo_rectangle (cr,
                   geometry.strip_x,
                   geometry.strip_y,
                   geometry.strip_width,
                   geometry.strip_height);
  cairo_fill (cr);
  cairo_set_source_rgba (cr,
                         luminance > 0.7 ? 0.0 : 1.0,
                         luminance > 0.7 ? 0.0 : 1.0,
                         luminance > 0.7 ? 0.0 : 1.0,
                         0.55);
  cairo_set_line_width (cr, 1.0);
  cairo_rectangle (cr,
                   geometry.strip_x + 0.5,
                   geometry.strip_y + 0.5,
                   geometry.strip_width - 1.0,
                   geometry.strip_height - 1.0);
  cairo_stroke (cr);
  cairo_restore (cr);
}

void
eog_editor_rect_icon_paint (cairo_t *cr,
                            int width,
                            int height,
                            const EogEditorIconColor *foreground,
                            unsigned drawing_rgb)
{
  EogEditorLineIconGeometry geometry;
  EogEditorIconColor ink = { 0.05, 0.05, 0.05, 1.0 };
  const int content_width = 20;
  const int content_height = 22;
  double origin_x;
  double origin_y;
  double red = ((drawing_rgb >> 16) & 255) / 255.0;
  double green = ((drawing_rgb >> 8) & 255) / 255.0;
  double blue = (drawing_rgb & 255) / 255.0;
  double luminance = 0.2126 * red + 0.7152 * green + 0.0722 * blue;
  double rect_height;

  if (cr == NULL || width < 1 || height < 1)
    return;
  if (foreground != NULL)
    ink = *foreground;
  ink.alpha = 1.0;

  origin_x = (width - content_width) / 2.0;
  origin_y = (height - content_height) / 2.0;
  eog_editor_line_icon_geometry (content_width, content_height, &geometry);
  rect_height = geometry.strip_y - 4.0;
  if (rect_height < 8.0)
    rect_height = 8.0;

  cairo_save (cr);
  cairo_translate (cr, origin_x, origin_y);
  cairo_rectangle (cr, 0, 0, content_width, content_height);
  cairo_clip (cr);

  cairo_set_source_rgba (cr, ink.red, ink.green, ink.blue, 1.0);
  cairo_set_line_width (cr, 1.6);
  cairo_set_line_join (cr, CAIRO_LINE_JOIN_MITER);
  cairo_rectangle (cr, 2.0, 2.0, 16.0, rect_height);
  cairo_stroke (cr);

  cairo_set_source_rgba (cr, red, green, blue, 1.0);
  cairo_rectangle (cr,
                   geometry.strip_x,
                   geometry.strip_y,
                   geometry.strip_width,
                   geometry.strip_height);
  cairo_fill (cr);
  cairo_set_source_rgba (cr,
                         luminance > 0.7 ? 0.0 : 1.0,
                         luminance > 0.7 ? 0.0 : 1.0,
                         luminance > 0.7 ? 0.0 : 1.0,
                         0.55);
  cairo_set_line_width (cr, 1.0);
  cairo_rectangle (cr,
                   geometry.strip_x + 0.5,
                   geometry.strip_y + 0.5,
                   geometry.strip_width - 1.0,
                   geometry.strip_height - 1.0);
  cairo_stroke (cr);
  cairo_restore (cr);
}

void
eog_editor_ellipse_icon_paint (cairo_t *cr,
                               int width,
                               int height,
                               const EogEditorIconColor *foreground,
                               unsigned drawing_rgb)
{
  EogEditorLineIconGeometry geometry;
  EogEditorIconColor ink = { 0.05, 0.05, 0.05, 1.0 };
  const int content_width = 20;
  const int content_height = 22;
  double origin_x;
  double origin_y;
  double red = ((drawing_rgb >> 16) & 255) / 255.0;
  double green = ((drawing_rgb >> 8) & 255) / 255.0;
  double blue = (drawing_rgb & 255) / 255.0;
  double luminance = 0.2126 * red + 0.7152 * green + 0.0722 * blue;
  double body_height;
  double diameter;
  double radius;

  if (cr == NULL || width < 1 || height < 1)
    return;
  if (foreground != NULL)
    ink = *foreground;
  ink.alpha = 1.0;

  origin_x = (width - content_width) / 2.0;
  origin_y = (height - content_height) / 2.0;
  eog_editor_line_icon_geometry (content_width, content_height, &geometry);
  body_height = geometry.strip_y - 4.0;
  if (body_height < 8.0)
    body_height = 8.0;
  diameter = 16.0;
  if (body_height < diameter)
    diameter = body_height;
  radius = diameter * 0.5 - 1.0;
  if (radius < 3.0)
    radius = 3.0;

  cairo_save (cr);
  cairo_translate (cr, origin_x, origin_y);
  cairo_rectangle (cr, 0, 0, content_width, content_height);
  cairo_clip (cr);

  cairo_set_source_rgba (cr, ink.red, ink.green, ink.blue, 1.0);
  cairo_set_line_width (cr, 2.0);
  cairo_new_sub_path (cr);
  cairo_arc (cr, 10.0, 2.0 + body_height * 0.5, radius, 0.0, 6.283185307179586);
  cairo_stroke (cr);

  cairo_set_source_rgba (cr, red, green, blue, 1.0);
  cairo_rectangle (cr,
                   geometry.strip_x,
                   geometry.strip_y,
                   geometry.strip_width,
                   geometry.strip_height);
  cairo_fill (cr);
  cairo_set_source_rgba (cr,
                         luminance > 0.7 ? 0.0 : 1.0,
                         luminance > 0.7 ? 0.0 : 1.0,
                         luminance > 0.7 ? 0.0 : 1.0,
                         0.55);
  cairo_set_line_width (cr, 1.0);
  cairo_rectangle (cr,
                   geometry.strip_x + 0.5,
                   geometry.strip_y + 0.5,
                   geometry.strip_width - 1.0,
                   geometry.strip_height - 1.0);
  cairo_stroke (cr);
  cairo_restore (cr);
}

void
eog_editor_pencil_icon_paint (cairo_t *cr,
                              int width,
                              int height,
                              const EogEditorIconColor *foreground,
                              unsigned drawing_rgb)
{
  EogEditorLineIconGeometry geometry;
  EogEditorIconColor ink = { 0.05, 0.05, 0.05, 1.0 };
  const int content_width = 20;
  const int content_height = 22;
  double origin_x;
  double origin_y;
  double red = ((drawing_rgb >> 16) & 255) / 255.0;
  double green = ((drawing_rgb >> 8) & 255) / 255.0;
  double blue = (drawing_rgb & 255) / 255.0;
  double luminance = 0.2126 * red + 0.7152 * green + 0.0722 * blue;
  double body_height;

  if (cr == NULL || width < 1 || height < 1)
    return;
  if (foreground != NULL)
    ink = *foreground;
  ink.alpha = 1.0;

  origin_x = (width - content_width) / 2.0;
  origin_y = (height - content_height) / 2.0;
  eog_editor_line_icon_geometry (content_width, content_height, &geometry);
  body_height = geometry.strip_y - 3.0;
  if (body_height < 10.0)
    body_height = 10.0;

  cairo_save (cr);
  cairo_translate (cr, origin_x, origin_y);
  cairo_rectangle (cr, 0, 0, content_width, content_height);
  cairo_clip (cr);

  cairo_set_source_rgba (cr, ink.red, ink.green, ink.blue, 1.0);
  cairo_set_line_width (cr, 1.8);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
  cairo_move_to (cr, 5.0, body_height - 1.0);
  cairo_line_to (cr, 12.5, 4.0);
  cairo_stroke (cr);
  cairo_move_to (cr, 12.5, 4.0);
  cairo_line_to (cr, 15.5, 2.5);
  cairo_line_to (cr, 14.0, 5.5);
  cairo_close_path (cr);
  cairo_fill (cr);
  cairo_set_line_width (cr, 2.2);
  cairo_move_to (cr, 4.2, body_height - 0.2);
  cairo_line_to (cr, 6.8, body_height - 3.0);
  cairo_stroke (cr);

  cairo_set_source_rgba (cr, red, green, blue, 1.0);
  cairo_rectangle (cr,
                   geometry.strip_x,
                   geometry.strip_y,
                   geometry.strip_width,
                   geometry.strip_height);
  cairo_fill (cr);
  cairo_set_source_rgba (cr,
                         luminance > 0.7 ? 0.0 : 1.0,
                         luminance > 0.7 ? 0.0 : 1.0,
                         luminance > 0.7 ? 0.0 : 1.0,
                         0.55);
  cairo_set_line_width (cr, 1.0);
  cairo_rectangle (cr,
                   geometry.strip_x + 0.5,
                   geometry.strip_y + 0.5,
                   geometry.strip_width - 1.0,
                   geometry.strip_height - 1.0);
  cairo_stroke (cr);
  cairo_restore (cr);
}

void
eog_editor_text_icon_paint (cairo_t *cr,
                            int width,
                            int height,
                            const EogEditorIconColor *foreground,
                            unsigned drawing_rgb)
{
  EogEditorLineIconGeometry geometry;
  EogEditorIconColor ink = { 0.05, 0.05, 0.05, 1.0 };
  const int content_width = 20;
  const int content_height = 22;
  double origin_x;
  double origin_y;
  double red = ((drawing_rgb >> 16) & 255) / 255.0;
  double green = ((drawing_rgb >> 8) & 255) / 255.0;
  double blue = (drawing_rgb & 255) / 255.0;
  double luminance = 0.2126 * red + 0.7152 * green + 0.0722 * blue;
  double body_height;

  if (cr == NULL || width < 1 || height < 1)
    return;
  if (foreground != NULL)
    ink = *foreground;
  ink.alpha = 1.0;

  origin_x = (width - content_width) / 2.0;
  origin_y = (height - content_height) / 2.0;
  eog_editor_line_icon_geometry (content_width, content_height, &geometry);
  body_height = geometry.strip_y - 2.0;
  if (body_height < 12.0)
    body_height = 12.0;

  cairo_save (cr);
  cairo_translate (cr, origin_x, origin_y);
  cairo_rectangle (cr, 0, 0, content_width, content_height);
  cairo_clip (cr);

  cairo_set_source_rgba (cr, ink.red, ink.green, ink.blue, 1.0);
  cairo_set_line_width (cr, 2.0);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_SQUARE);
  cairo_move_to (cr, 4.0, 3.5);
  cairo_line_to (cr, 16.0, 3.5);
  cairo_stroke (cr);
  cairo_move_to (cr, 10.0, 3.5);
  cairo_line_to (cr, 10.0, body_height - 1.5);
  cairo_stroke (cr);

  cairo_set_source_rgba (cr, red, green, blue, 1.0);
  cairo_rectangle (cr,
                   geometry.strip_x,
                   geometry.strip_y,
                   geometry.strip_width,
                   geometry.strip_height);
  cairo_fill (cr);
  cairo_set_source_rgba (cr,
                         luminance > 0.7 ? 0.0 : 1.0,
                         luminance > 0.7 ? 0.0 : 1.0,
                         luminance > 0.7 ? 0.0 : 1.0,
                         0.55);
  cairo_set_line_width (cr, 1.0);
  cairo_rectangle (cr,
                   geometry.strip_x + 0.5,
                   geometry.strip_y + 0.5,
                   geometry.strip_width - 1.0,
                   geometry.strip_height - 1.0);
  cairo_stroke (cr);
  cairo_restore (cr);
}

void
eog_editor_none_swatch_paint (cairo_t *cr, int width, int height, bool selected)
{
  double cx;
  double cy;
  double radius;
  double inset;

  if (cr == NULL || width < 1 || height < 1)
    return;
  cx = width * 0.5;
  cy = height * 0.5;
  radius = (width < height ? width : height) * 0.5 - 1.0;
  if (radius < 3.0)
    radius = 3.0;
  inset = radius * 0.55;

  cairo_save (cr);
  cairo_arc (cr, cx, cy, radius, 0.0, 6.283185307179586);
  cairo_set_source_rgba (cr, 0.92, 0.92, 0.92, 0.35);
  cairo_fill_preserve (cr);
  cairo_set_source_rgba (cr, 0.25, 0.25, 0.25, selected ? 0.95 : 0.55);
  cairo_set_line_width (cr, selected ? 2.0 : 1.0);
  cairo_stroke (cr);

  cairo_set_source_rgba (cr, 0.85, 0.12, 0.1, 0.95);
  cairo_set_line_width (cr, 2.0);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  cairo_move_to (cr, cx - inset, cy - inset);
  cairo_line_to (cr, cx + inset, cy + inset);
  cairo_stroke (cr);
  cairo_restore (cr);
}

void
eog_editor_align_icon_paint (cairo_t *cr,
                             int width,
                             int height,
                             int align,
                             const EogEditorIconColor *foreground,
                             bool selected)
{
  EogEditorIconColor ink = { 0.15, 0.15, 0.15, 1.0 };
  double left = 6.0;
  double right = width - 6.0;
  double mid = width * 0.5;
  double lengths[3];
  int index;

  if (cr == NULL || width < 1 || height < 1)
    return;
  if (foreground != NULL)
    ink = *foreground;
  if (align < 0)
    align = 0;
  if (align > 2)
    align = 2;
  lengths[0] = right - left;
  lengths[1] = (right - left) * 0.72;
  lengths[2] = (right - left) * 0.55;

  cairo_save (cr);
  if (selected) {
    cairo_rectangle (cr, 1.0, 1.0, width - 2.0, height - 2.0);
    cairo_set_source_rgba (cr, 0.2, 0.45, 0.85, 0.18);
    cairo_fill (cr);
  }
  cairo_set_source_rgba (cr, ink.red, ink.green, ink.blue, 1.0);
  cairo_set_line_width (cr, 1.6);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  for (index = 0; index < 3; index++) {
    double x1;
    double x2;
    double y = 7.0 + index * 5.0;
    if (align == 1) {
      x1 = mid - lengths[index] * 0.5;
      x2 = mid + lengths[index] * 0.5;
    } else if (align == 2) {
      x1 = right - lengths[index];
      x2 = right;
    } else {
      x1 = left;
      x2 = left + lengths[index];
    }
    cairo_move_to (cr, x1, y);
    cairo_line_to (cr, x2, y);
    cairo_stroke (cr);
  }
  cairo_restore (cr);
}

void
eog_editor_eyedropper_icon_paint (cairo_t *cr, int width, int height, bool selected)
{
  EogEditorIconColor ink = { 0.15, 0.15, 0.15, 1.0 };
  eog_editor_eyedropper_icon_paint_colored (cr, width, height, &ink, selected);
}

void
eog_editor_eyedropper_icon_paint_colored (cairo_t *cr,
                                          int width,
                                          int height,
                                          const EogEditorIconColor *ink,
                                          bool selected)
{
  double cx;
  double cy;
  double scale;
  EogEditorIconColor color = { 0.15, 0.15, 0.15, 1.0 };

  if (cr == NULL || width < 1 || height < 1)
    return;
  if (ink != NULL)
    color = *ink;
  if (color.alpha < 0.2) {
    color.red = color.green = color.blue = 0.2;
    color.alpha = 1.0;
  }
  cx = width * 0.5;
  cy = height * 0.5;
  scale = MIN (width, height) / 18.0;
  if (scale < 0.75)
    scale = 0.75;

  cairo_save (cr);
  if (selected) {
    cairo_rectangle (cr, 1, 1, width - 2, height - 2);
    cairo_set_source_rgba (cr, 0.2, 0.45, 0.85, 0.18);
    cairo_fill (cr);
  }

  cairo_translate (cr, cx, cy);
  cairo_scale (cr, scale, scale);
  cairo_translate (cr, -cx, -cy);

  /* Simple upright droplet silhouette for the Eyedropper button. */
  cairo_set_source_rgba (cr, color.red, color.green, color.blue, color.alpha);
  cairo_new_path (cr);
  cairo_move_to (cr, cx, cy - 6.5);
  cairo_curve_to (cr, cx + 5.2, cy - 1.8, cx + 5.2, cy + 3.6, cx, cy + 6.2);
  cairo_curve_to (cr, cx - 5.2, cy + 3.6, cx - 5.2, cy - 1.8, cx, cy - 6.5);
  cairo_close_path (cr);
  cairo_fill (cr);
  cairo_restore (cr);
}
