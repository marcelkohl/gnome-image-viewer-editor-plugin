/*
 * Pixel tests for nested crops. They build a GdkPixbuf in memory and do not
 * open a display or Eye of GNOME.
 */

#include "eog-crop-edit.h"

#include <gdk-pixbuf/gdk-pixbuf.h>

#include <stdio.h>
#include <string.h>

static int passed;
static int failed;

static void
expect (int condition, const char *name)
{
  if (condition) {
    passed++;
    return;
  }

  fprintf (stderr, "FAIL %s\n", name);
  failed++;
}

static void
fill_pixels (GdkPixbuf *pixbuf)
{
  int width = gdk_pixbuf_get_width (pixbuf);
  int height = gdk_pixbuf_get_height (pixbuf);
  int stride = gdk_pixbuf_get_rowstride (pixbuf);
  int channels = gdk_pixbuf_get_n_channels (pixbuf);
  guchar *pixels = gdk_pixbuf_get_pixels (pixbuf);
  int x;
  int y;

  for (y = 0; y < height; y++) {
    guchar *row = pixels + y * stride;
    for (x = 0; x < width; x++) {
      guchar *pixel = row + x * channels;
      pixel[0] = (guchar) (x * 3 + 1);
      pixel[1] = (guchar) (y * 5 + 7);
      pixel[2] = (guchar) (255 - x);
      pixel[3] = (guchar) (20 + ((x * 13 + y * 17) % 200));
    }
  }
}

static int
region_matches (GdkPixbuf *original, int x, int y, int width, int height, GdkPixbuf *cropped)
{
  GdkPixbuf *direct;
  int stride;
  int cropped_stride;
  int channels;
  int row;
  int same;

  direct = gdk_pixbuf_new_subpixbuf (original, x, y, width, height);
  if (direct == NULL)
    return 0;

  stride = gdk_pixbuf_get_rowstride (direct);
  cropped_stride = gdk_pixbuf_get_rowstride (cropped);
  channels = gdk_pixbuf_get_n_channels (direct);
  same = gdk_pixbuf_get_width (cropped) == width &&
         gdk_pixbuf_get_height (cropped) == height &&
         gdk_pixbuf_get_n_channels (cropped) == channels &&
         gdk_pixbuf_get_has_alpha (cropped);

  for (row = 0; same && row < height; row++) {
    same = memcmp (gdk_pixbuf_get_pixels (direct) + row * stride,
                   gdk_pixbuf_get_pixels (cropped) + row * cropped_stride,
                   (size_t) width * (size_t) channels) == 0;
  }

  g_object_unref (direct);
  return same;
}

static void
test_nested_pixels (void)
{
  GdkPixbuf *original;
  GdkPixbuf *snapshot;
  GdkPixbuf *working;
  GdkPixbuf *copied;
  EogCropEdit edit;
  EogCropRect absolute;
  guchar saved_alpha;

  original = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8, 32, 24);
  expect (original != NULL, "synthetic pixbuf");
  if (original == NULL)
    return;

  fill_pixels (original);
  snapshot = gdk_pixbuf_copy (original);
  expect (snapshot != NULL, "snapshot of the original");

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 32, 24);
  {
    EogCropRect step = { 4, 2, 20, 16 };
    expect (eog_crop_edit_apply (&edit, &step), "pixel crop 1");
    step = (EogCropRect) { 3, 1, 10, 8 };
    expect (eog_crop_edit_apply (&edit, &step), "pixel crop 2");
    step = (EogCropRect) { 2, 2, 5, 4 };
    expect (eog_crop_edit_apply (&edit, &step), "pixel crop 3");
  }
  absolute = eog_crop_edit_working (&edit);

  working = gdk_pixbuf_new_subpixbuf (original,
                                      absolute.x,
                                      absolute.y,
                                      absolute.width,
                                      absolute.height);
  expect (working != NULL, "working subpixbuf");
  expect (region_matches (original, 9, 5, 5, 4, working), "nested crops match one direct crop");
  expect (gdk_pixbuf_get_pixels (working)[3] != 0, "alpha sample is present");

  copied = gdk_pixbuf_copy (working);
  expect (copied != NULL, "clipboard-style copy");
  if (copied != NULL) {
    saved_alpha = gdk_pixbuf_get_pixels (copied)[3];
    gdk_pixbuf_get_pixels (copied)[3] = (guchar) (saved_alpha ^ 0xff);
    expect (gdk_pixbuf_get_pixels (working)[3] == saved_alpha, "copy does not alias the working image");
    expect (gdk_pixbuf_get_pixels (original)[3] != (guchar) (saved_alpha ^ 0xff) ||
            gdk_pixbuf_get_pixels (original) != gdk_pixbuf_get_pixels (copied),
            "copy is not the original buffer");
    g_object_unref (copied);
  }

  expect (memcmp (gdk_pixbuf_get_pixels (original),
                  gdk_pixbuf_get_pixels (snapshot),
                  (size_t) gdk_pixbuf_get_height (original) * (size_t) gdk_pixbuf_get_rowstride (original)) == 0,
          "original pixels stay unchanged");

  g_clear_object (&working);
  eog_crop_edit_clear (&edit);
  g_object_unref (snapshot);
  g_object_unref (original);
}

int
main (void)
{
  test_nested_pixels ();
  printf ("%d passed, %d failed\n", passed, failed);
  return failed == 0 ? 0 : 1;
}
