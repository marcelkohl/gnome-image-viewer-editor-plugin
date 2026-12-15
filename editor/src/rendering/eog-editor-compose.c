#include "eog-editor-compose.h"

#include "eog-crop-save.h"
#include "eog-editor-ellipse.h"
#include "eog-editor-pencil.h"
#include "eog-editor-rect.h"
#include "eog-editor-text.h"

#include <cairo.h>
#include <math.h>
#include <string.h>

void
eog_editor_compose_stroke (cairo_t *cr,
                           double x1,
                           double y1,
                           double x2,
                           double y2,
                           double width,
                           unsigned rgb)
{
  if (cr == NULL || width <= 0.0)
    return;
  cairo_save (cr);
  cairo_set_source_rgba (cr,
                         ((rgb >> 16) & 255) / 255.0,
                         ((rgb >> 8) & 255) / 255.0,
                         (rgb & 255) / 255.0,
                         1.0);
  cairo_set_line_width (cr, width);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  cairo_set_antialias (cr, CAIRO_ANTIALIAS_DEFAULT);
  cairo_move_to (cr, x1, y1);
  cairo_line_to (cr, x2, y2);
  cairo_stroke (cr);
  cairo_restore (cr);
}

static gboolean
line_visible (const EogEditorLine *line, const EogCropRect *bounds)
{
  double pad = (double) line->stroke * 0.5 + 1.0;
  double min_x = fmin (line->x1, line->x2) - pad;
  double max_x = fmax (line->x1, line->x2) + pad;
  double min_y = fmin (line->y1, line->y2) - pad;
  double max_y = fmax (line->y1, line->y2) + pad;

  return max_x >= bounds->x &&
         min_x <= (double) bounds->x + bounds->width &&
         max_y >= bounds->y &&
         min_y <= (double) bounds->y + bounds->height;
}

static guint32
premultiply (guint8 red, guint8 green, guint8 blue, guint8 alpha)
{
  guint32 pr = alpha == 0 ? 0 : ((guint32) red * alpha + 127) / 255;
  guint32 pg = alpha == 0 ? 0 : ((guint32) green * alpha + 127) / 255;
  guint32 pb = alpha == 0 ? 0 : ((guint32) blue * alpha + 127) / 255;

  return ((guint32) alpha << 24) | (pr << 16) | (pg << 8) | pb;
}

static void
unpremultiply (guint32 pixel, guint8 *red, guint8 *green, guint8 *blue, guint8 *alpha)
{
  guint8 a = (guint8) ((pixel >> 24) & 255);
  guint8 pr = (guint8) ((pixel >> 16) & 255);
  guint8 pg = (guint8) ((pixel >> 8) & 255);
  guint8 pb = (guint8) (pixel & 255);

  *alpha = a;
  if (a == 0 || a == 255) {
    *red = pr;
    *green = pg;
    *blue = pb;
    return;
  }
  *red = (guint8) ((pr * 255 + a / 2) / a);
  *green = (guint8) ((pg * 255 + a / 2) / a);
  *blue = (guint8) ((pb * 255 + a / 2) / a);
}

static void
pixbuf_to_surface (GdkPixbuf *pixbuf, cairo_surface_t *surface)
{
  int width = gdk_pixbuf_get_width (pixbuf);
  int height = gdk_pixbuf_get_height (pixbuf);
  int source_stride = gdk_pixbuf_get_rowstride (pixbuf);
  int channels = gdk_pixbuf_get_n_channels (pixbuf);
  int dest_stride = cairo_image_surface_get_stride (surface);
  const guint8 *source = gdk_pixbuf_read_pixels (pixbuf);
  guint8 *dest = cairo_image_surface_get_data (surface);
  int y;

  for (y = 0; y < height; y++) {
    const guint8 *row = source + (gsize) y * (gsize) source_stride;
    guint32 *out = (guint32 *) (dest + (gsize) y * (gsize) dest_stride);
    int x;

    for (x = 0; x < width; x++) {
      const guint8 *pixel = row + (gsize) x * (gsize) channels;
      guint8 alpha = channels > 3 ? pixel[3] : 255;
      out[x] = premultiply (pixel[0], pixel[1], pixel[2], alpha);
    }
  }
  cairo_surface_mark_dirty (surface);
}

static void
surface_to_pixbuf (cairo_surface_t *surface, GdkPixbuf *pixbuf)
{
  int width = gdk_pixbuf_get_width (pixbuf);
  int height = gdk_pixbuf_get_height (pixbuf);
  int dest_stride = gdk_pixbuf_get_rowstride (pixbuf);
  int channels = gdk_pixbuf_get_n_channels (pixbuf);
  int source_stride = cairo_image_surface_get_stride (surface);
  guint8 *dest = gdk_pixbuf_get_pixels (pixbuf);
  const guint8 *source = cairo_image_surface_get_data (surface);
  int y;

  cairo_surface_flush (surface);
  for (y = 0; y < height; y++) {
    const guint32 *row = (const guint32 *) (source + (gsize) y * (gsize) source_stride);
    guint8 *out = dest + (gsize) y * (gsize) dest_stride;
    int x;

    for (x = 0; x < width; x++) {
      guint8 red, green, blue, alpha;
      guint8 *pixel = out + (gsize) x * (gsize) channels;

      unpremultiply (row[x], &red, &green, &blue, &alpha);
      pixel[0] = red;
      pixel[1] = green;
      pixel[2] = blue;
      if (channels > 3)
        pixel[3] = alpha;
    }
  }
}

static gboolean
rect_visible (const EogEditorRect *rect, const EogCropRect *bounds)
{
  return rect->x + rect->width >= bounds->x &&
         rect->x <= (double) bounds->x + bounds->width &&
         rect->y + rect->height >= bounds->y &&
         rect->y <= (double) bounds->y + bounds->height;
}

static gboolean
ellipse_visible (const EogEditorEllipse *ellipse, const EogCropRect *bounds)
{
  return ellipse->x + ellipse->width >= bounds->x &&
         ellipse->x <= (double) bounds->x + bounds->width &&
         ellipse->y + ellipse->height >= bounds->y &&
         ellipse->y <= (double) bounds->y + bounds->height;
}

static gboolean
pencil_visible (const EogEditorPencil *pencil, const EogCropRect *bounds)
{
  double x;
  double y;
  double width;
  double height;

  eog_editor_pencil_bounds (pencil, &x, &y, &width, &height);
  return x + width >= bounds->x &&
         x <= (double) bounds->x + bounds->width &&
         y + height >= bounds->y &&
         y <= (double) bounds->y + bounds->height;
}

static gboolean
text_visible (const EogEditorText *text, const EogCropRect *bounds)
{
  return text->x + text->width >= bounds->x &&
         text->x <= (double) bounds->x + bounds->width &&
         text->y + text->height >= bounds->y &&
         text->y <= (double) bounds->y + bounds->height;
}

static void
paint_items (cairo_t *cr, const EogCropRect *bounds, const EogEditorItem *items, int count)
{
  int index;

  for (index = 0; index < count; index++) {
    if (items[index].kind == EOG_EDITOR_ITEM_RECT) {
      const EogEditorRect *rect = &items[index].rect;
      eog_editor_rect_paint (cr,
                             rect->x - bounds->x,
                             rect->y - bounds->y,
                             rect->width,
                             rect->height,
                             rect->radius,
                             rect->stroke,
                             rect->mode,
                             rect->border_rgb,
                             rect->fill_rgb);
    } else if (items[index].kind == EOG_EDITOR_ITEM_ELLIPSE) {
      const EogEditorEllipse *ellipse = &items[index].ellipse;
      eog_editor_ellipse_paint (cr,
                                ellipse->x - bounds->x,
                                ellipse->y - bounds->y,
                                ellipse->width,
                                ellipse->height,
                                ellipse->stroke,
                                ellipse->mode,
                                ellipse->border_rgb,
                                ellipse->fill_rgb);
    } else if (items[index].kind == EOG_EDITOR_ITEM_PENCIL) {
      EogEditorPencil local = items[index].pencil;
      local.origin_x -= bounds->x;
      local.origin_y -= bounds->y;
      eog_editor_pencil_paint (cr, &local, local.stroke);
    } else if (items[index].kind == EOG_EDITOR_ITEM_TEXT) {
      eog_editor_text_paint (cr, &items[index].text, bounds->x, bounds->y);
    } else if (items[index].kind == EOG_EDITOR_ITEM_LINE) {
      const EogEditorLine *line = &items[index].line;
      eog_editor_compose_stroke (cr,
                                 line->x1 - bounds->x,
                                 line->y1 - bounds->y,
                                 line->x2 - bounds->x,
                                 line->y2 - bounds->y,
                                 line->stroke,
                                 line->rgb);
    }
  }
}

GdkPixbuf *
eog_editor_compose_items (GdkPixbuf *original,
                          const EogCropRect *bounds,
                          const EogEditorItem *items,
                          int count)
{
  GdkPixbuf *base;
  cairo_surface_t *surface;
  cairo_t *cr;
  int index;
  gboolean any = FALSE;

  if (original == NULL || bounds == NULL)
    return NULL;
  for (index = 0; index < count; index++) {
    if (items[index].kind == EOG_EDITOR_ITEM_RECT) {
      if (rect_visible (&items[index].rect, bounds))
        any = TRUE;
    } else if (items[index].kind == EOG_EDITOR_ITEM_ELLIPSE) {
      if (ellipse_visible (&items[index].ellipse, bounds))
        any = TRUE;
    } else if (items[index].kind == EOG_EDITOR_ITEM_PENCIL) {
      if (pencil_visible (&items[index].pencil, bounds))
        any = TRUE;
    } else if (items[index].kind == EOG_EDITOR_ITEM_TEXT) {
      if (text_visible (&items[index].text, bounds))
        any = TRUE;
    } else if (items[index].kind == EOG_EDITOR_ITEM_LINE &&
               line_visible (&items[index].line, bounds)) {
      any = TRUE;
    }
  }
  base = eog_crop_save_extract (original, bounds);
  if (base == NULL || !any)
    return base;

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                        gdk_pixbuf_get_width (base),
                                        gdk_pixbuf_get_height (base));
  if (cairo_surface_status (surface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy (surface);
    return base;
  }

  pixbuf_to_surface (base, surface);
  cr = cairo_create (surface);
  cairo_rectangle (cr, 0, 0, gdk_pixbuf_get_width (base), gdk_pixbuf_get_height (base));
  cairo_clip (cr);
  paint_items (cr, bounds, items, count);
  cairo_destroy (cr);
  surface_to_pixbuf (surface, base);
  cairo_surface_destroy (surface);
  return base;
}

GdkPixbuf *
eog_editor_compose (GdkPixbuf *original,
                    const EogCropRect *bounds,
                    const EogEditorLine *lines,
                    int count)
{
  GdkPixbuf *base;
  cairo_surface_t *surface;
  cairo_t *cr;
  int index;
  gboolean any = FALSE;

  if (original == NULL || bounds == NULL)
    return NULL;
  for (index = 0; index < count; index++) {
    if (line_visible (&lines[index], bounds)) {
      any = TRUE;
      break;
    }
  }
  base = eog_crop_save_extract (original, bounds);
  if (base == NULL || !any)
    return base;

  surface = cairo_image_surface_create (CAIRO_FORMAT_ARGB32,
                                        gdk_pixbuf_get_width (base),
                                        gdk_pixbuf_get_height (base));
  if (cairo_surface_status (surface) != CAIRO_STATUS_SUCCESS) {
    cairo_surface_destroy (surface);
    return base;
  }

  pixbuf_to_surface (base, surface);
  cr = cairo_create (surface);
  cairo_rectangle (cr, 0, 0, gdk_pixbuf_get_width (base), gdk_pixbuf_get_height (base));
  cairo_clip (cr);
  for (index = 0; index < count; index++) {
    eog_editor_compose_stroke (cr,
                               lines[index].x1 - bounds->x,
                               lines[index].y1 - bounds->y,
                               lines[index].x2 - bounds->x,
                               lines[index].y2 - bounds->y,
                               lines[index].stroke,
                               lines[index].rgb);
  }
  cairo_destroy (cr);
  surface_to_pixbuf (surface, base);
  cairo_surface_destroy (surface);
  return base;
}
