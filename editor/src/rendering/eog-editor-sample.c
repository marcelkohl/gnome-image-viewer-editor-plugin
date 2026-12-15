#include "eog-editor-sample.h"

#include "eog-crop-save.h"
#include "eog-editor-compose.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static void
read_pixbuf_pixel (const GdkPixbuf *pixbuf, int x, int y, EogEditorSample *out)
{
  int width;
  int height;
  int stride;
  int channels;
  const guint8 *pixels;
  const guint8 *pixel;

  memset (out, 0, sizeof *out);
  if (pixbuf == NULL) {
    out->outside_image = true;
    return;
  }
  width = gdk_pixbuf_get_width (pixbuf);
  height = gdk_pixbuf_get_height (pixbuf);
  if (x < 0 || y < 0 || x >= width || y >= height) {
    out->outside_image = true;
    return;
  }
  stride = gdk_pixbuf_get_rowstride (pixbuf);
  channels = gdk_pixbuf_get_n_channels (pixbuf);
  pixels = gdk_pixbuf_read_pixels (pixbuf);
  pixel = pixels + (gsize) y * (gsize) stride + (gsize) x * (gsize) channels;
  out->rgb = ((guint32) pixel[0] << 16) | ((guint32) pixel[1] << 8) | (guint32) pixel[2];
  out->alpha = channels > 3 ? pixel[3] : 255;
  out->fully_transparent = out->alpha == 0;
}

static bool
clamp_tile (const GdkPixbuf *original,
            const EogCropRect *working,
            double image_x,
            double image_y,
            int radius,
            EogCropRect *tile,
            int *center_x,
            int *center_y)
{
  int ox;
  int oy;
  int left;
  int top;
  int size = radius * 2 + 1;
  int max_x;
  int max_y;

  if (original == NULL || working == NULL || tile == NULL)
    return false;
  ox = (int) floor (image_x);
  oy = (int) floor (image_y);
  if (ox < working->x || oy < working->y ||
      ox >= working->x + working->width ||
      oy >= working->y + working->height)
    return false;

  left = ox - radius;
  top = oy - radius;
  if (left < working->x)
    left = working->x;
  if (top < working->y)
    top = working->y;
  max_x = working->x + working->width;
  max_y = working->y + working->height;
  if (left + size > max_x)
    left = max_x - size;
  if (top + size > max_y)
    top = max_y - size;
  if (left < working->x)
    left = working->x;
  if (top < working->y)
    top = working->y;

  tile->x = left;
  tile->y = top;
  tile->width = size;
  tile->height = size;
  if (tile->x + tile->width > max_x)
    tile->width = max_x - tile->x;
  if (tile->y + tile->height > max_y)
    tile->height = max_y - tile->y;
  if (tile->width < 1 || tile->height < 1)
    return false;

  *center_x = ox - tile->x;
  *center_y = oy - tile->y;
  if (*center_x < 0)
    *center_x = 0;
  if (*center_y < 0)
    *center_y = 0;
  if (*center_x >= tile->width)
    *center_x = tile->width - 1;
  if (*center_y >= tile->height)
    *center_y = tile->height - 1;
  return true;
}

bool
eog_editor_sample_pixel (GdkPixbuf *original,
                        const EogCropRect *working,
                        const EogEditorItem *items,
                        int count,
                        double image_x,
                        double image_y,
                        EogEditorSample *out)
{
  EogCropRect tile;
  int cx = 0;
  int cy = 0;
  GdkPixbuf *composed;

  if (out == NULL)
    return false;
  memset (out, 0, sizeof *out);
  if (!clamp_tile (original, working, image_x, image_y, 0, &tile, &cx, &cy)) {
    out->outside_image = true;
    return true;
  }
  composed = eog_editor_compose_items (original, &tile, items, count);
  if (composed == NULL) {
    out->outside_image = true;
    return false;
  }
  read_pixbuf_pixel (composed, cx, cy, out);
  g_object_unref (composed);
  return true;
}

GdkPixbuf *
eog_editor_sample_neighborhood (GdkPixbuf *original,
                               const EogCropRect *working,
                               const EogEditorItem *items,
                               int count,
                               double image_x,
                               double image_y,
                               int size)
{
  EogCropRect tile;
  int cx = 0;
  int cy = 0;
  int radius;
  GdkPixbuf *composed;
  GdkPixbuf *out;
  int x;
  int y;
  EogEditorSample sample;

  if (size < 3)
    size = 3;
  if ((size % 2) == 0)
    size += 1;
  radius = size / 2;
  if (!clamp_tile (original, working, image_x, image_y, radius, &tile, &cx, &cy))
    return NULL;
  composed = eog_editor_compose_items (original, &tile, items, count);
  if (composed == NULL)
    return NULL;

  out = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8, size, size);
  if (out == NULL) {
    g_object_unref (composed);
    return NULL;
  }
  gdk_pixbuf_fill (out, 0x00000000);

  for (y = 0; y < size; y++) {
    for (x = 0; x < size; x++) {
      int src_x = cx - radius + x;
      int src_y = cy - radius + y;
      guint8 *pixel;

      read_pixbuf_pixel (composed, src_x, src_y, &sample);
      pixel = gdk_pixbuf_get_pixels (out) +
              (gsize) y * (gsize) gdk_pixbuf_get_rowstride (out) +
              (gsize) x * 4;
      if (sample.outside_image) {
        pixel[0] = 0;
        pixel[1] = 0;
        pixel[2] = 0;
        pixel[3] = 0;
      } else {
        pixel[0] = (sample.rgb >> 16) & 255;
        pixel[1] = (sample.rgb >> 8) & 255;
        pixel[2] = sample.rgb & 255;
        pixel[3] = sample.alpha;
      }
    }
  }
  g_object_unref (composed);
  return out;
}
