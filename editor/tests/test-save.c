/*
 * Save-state and file tests. They use synthetic images under crop/build and
 * do not open Eye of GNOME or touch pictures outside that directory.
 */

#include "eog-crop-memory.h"
#include "eog-crop-save.h"

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <glib.h>

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static int passed;
static int failed;
static char *fixture_dir;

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
expect_text (const char *name, const char *value, const char *expected)
{
  if (g_strcmp0 (value, expected) == 0) {
    passed++;
    return;
  }

  fprintf (stderr, "FAIL %s: got %s expected %s\n", name, value != NULL ? value : "(null)", expected);
  failed++;
}

static char *
fixture_path (const char *name)
{
  return g_build_filename (fixture_dir, name, NULL);
}

static void
remove_tree (const char *path)
{
  GDir *directory;
  const char *name;

  directory = g_dir_open (path, 0, NULL);
  if (directory == NULL) {
    unlink (path);
    return;
  }

  while ((name = g_dir_read_name (directory)) != NULL) {
    char *child = g_build_filename (path, name, NULL);
    remove_tree (child);
    g_free (child);
  }
  g_dir_close (directory);
  rmdir (path);
}

static int
pixels_equal (GdkPixbuf *first, GdkPixbuf *second)
{
  int row;
  int width;
  int height;
  int channels;

  if (first == NULL || second == NULL)
    return 0;
  width = gdk_pixbuf_get_width (first);
  height = gdk_pixbuf_get_height (first);
  channels = gdk_pixbuf_get_n_channels (first);
  if (width != gdk_pixbuf_get_width (second) ||
      height != gdk_pixbuf_get_height (second) ||
      channels != gdk_pixbuf_get_n_channels (second) ||
      gdk_pixbuf_get_has_alpha (first) != gdk_pixbuf_get_has_alpha (second))
    return 0;

  for (row = 0; row < height; row++) {
    if (memcmp (gdk_pixbuf_get_pixels (first) + row * gdk_pixbuf_get_rowstride (first),
                gdk_pixbuf_get_pixels (second) + row * gdk_pixbuf_get_rowstride (second),
                (size_t) width * (size_t) channels) != 0)
      return 0;
  }
  return 1;
}

static GdkPixbuf *
solid (int width, int height, gboolean alpha, guchar red, guchar green, guchar blue, guchar opacity)
{
  GdkPixbuf *pixbuf = gdk_pixbuf_new (GDK_COLORSPACE_RGB, alpha, 8, width, height);
  int stride = gdk_pixbuf_get_rowstride (pixbuf);
  int channels = gdk_pixbuf_get_n_channels (pixbuf);
  int row;
  int column;

  for (row = 0; row < height; row++) {
    guchar *line = gdk_pixbuf_get_pixels (pixbuf) + row * stride;
    for (column = 0; column < width; column++) {
      guchar *pixel = line + column * channels;
      pixel[0] = red;
      pixel[1] = green;
      pixel[2] = blue;
      if (alpha)
        pixel[3] = opacity;
    }
  }
  return pixbuf;
}

static void
paint (GdkPixbuf *pixbuf, int x, int y, guchar red, guchar green, guchar blue, guchar opacity)
{
  int channels = gdk_pixbuf_get_n_channels (pixbuf);
  guchar *pixel = gdk_pixbuf_get_pixels (pixbuf) +
                  y * gdk_pixbuf_get_rowstride (pixbuf) +
                  x * channels;
  pixel[0] = red;
  pixel[1] = green;
  pixel[2] = blue;
  if (channels == 4)
    pixel[3] = opacity;
}

static int
write_image (GdkPixbuf *pixbuf, const char *path, EogCropFormat format)
{
  gchar *buffer = NULL;
  gsize length = 0;
  GError *error = NULL;
  int ok;

  ok = eog_crop_save_encode_buffer (pixbuf, format, &buffer, &length, &error) &&
       eog_crop_save_write_bytes (path, (const guint8 *) buffer, length, NULL, NULL, &error);
  if (!ok)
    fprintf (stderr, "FAIL write %s: %s\n", path, error != NULL ? error->message : "unknown");
  g_clear_error (&error);
  g_free (buffer);
  return ok;
}

static void
test_names (void)
{
  char *name;

  name = eog_crop_save_default_filename ("photo.jpg");
  expect_text ("jpg default", name, "photo-crop.png");
  g_free (name);
  name = eog_crop_save_default_filename ("characters.png");
  expect_text ("png default", name, "characters-crop.png");
  g_free (name);
  name = eog_crop_save_default_filename ("photo-crop.png");
  expect_text ("suffix is not repeated", name, "photo-crop.png");
  g_free (name);
  name = eog_crop_save_default_filename ("photo-crop.jpg");
  expect_text ("existing crop stem stays", name, "photo-crop.png");
  g_free (name);

  expect (eog_crop_save_extension_kind ("photo.JPEG") == EOG_CROP_EXT_JPEG, "jpeg extension");
  expect (eog_crop_save_extension_kind ("photo.jpg") == EOG_CROP_EXT_JPEG, "jpg extension");
  expect (eog_crop_save_extension_kind ("photo.png") == EOG_CROP_EXT_PNG, "png extension");
  expect (eog_crop_save_extension_kind ("photo") == EOG_CROP_EXT_NONE, "missing extension");
  expect (!eog_crop_save_extension_matches (EOG_CROP_FORMAT_JPEG, EOG_CROP_EXT_PNG), "png name conflicts with jpeg");

  name = eog_crop_save_filename_with_format ("photo", EOG_CROP_FORMAT_PNG);
  expect_text ("add png", name, "photo.png");
  g_free (name);
  name = eog_crop_save_filename_with_format ("photo.png", EOG_CROP_FORMAT_JPEG);
  expect_text ("png name becomes jpg", name, "photo.jpg");
  g_free (name);
  name = eog_crop_save_filename_with_format ("photo.jpeg", EOG_CROP_FORMAT_JPEG);
  expect_text ("jpeg spelling stays", name, "photo.jpeg");
  g_free (name);
}

static void
test_dirty_state (void)
{
  EogCropEdit edit;
  EogCropDocument document;
  EogCropRect full = { 0, 0, 100, 80 };
  EogCropRect first = { 10, 5, 40, 30 };
  EogCropRect second = { 4, 2, 10, 8 };
  EogCropRect selection;

  memset (&edit, 0, sizeof edit);
  eog_crop_document_init (&document);
  eog_crop_edit_init (&edit, 100, 80);
  eog_crop_document_set_original (&document, &full, "/tmp/original.png");
  expect (!eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "fresh image is clean");
  expect (eog_crop_document_automatic_destination (&document) == NULL, "no automatic save destination");

  expect (eog_crop_edit_apply (&edit, &first), "apply first crop");
  expect (eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "crop is dirty");
  {
    EogCropRect saved = eog_crop_edit_working (&edit);
    eog_crop_document_commit_export (&document, &saved);
  }
  expect (!eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "exported crop is clean");
  expect_text ("export keeps the original path", document.original_path, "/tmp/original.png");
  expect (eog_crop_document_automatic_destination (&document) == NULL, "export does not become the next target");

  expect (eog_crop_edit_apply (&edit, &second), "apply second crop");
  expect (eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "second crop is dirty");
  expect (eog_crop_edit_undo (&edit), "undo second crop");
  expect (!eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "undo back to the export is clean");
  expect (eog_crop_edit_undo (&edit), "undo first crop");
  expect (eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "original differs from the exported crop");
  expect (eog_crop_edit_redo (&edit), "redo exported crop");
  expect (!eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "redo restores the clean export");

  selection = (EogCropRect) { 1, 1, 4, 4 };
  expect (!eog_crop_document_is_dirty (&document, &edit, &selection, TRUE), "a temporary selection is not an unsaved change");
  selection = eog_crop_edit_working (&edit);
  selection.x = 0;
  selection.y = 0;
  expect (!eog_crop_document_is_dirty (&document, &edit, &selection, TRUE), "full selection is not a new crop");

  eog_crop_document_note_pixels_replaced (&document);
  expect (eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "replaced pixels are dirty");

  eog_crop_edit_clear (&edit);
  eog_crop_document_clear (&document);
}

static void
test_pixels_and_files (void)
{
  GdkPixbuf *source;
  GdkPixbuf *extracted;
  GdkPixbuf *reloaded;
  GdkPixbuf *flat;
  EogCropEdit edit;
  EogCropRect step;
  EogCropRect absolute;
  gboolean apply = FALSE;
  char *png_path;
  char *jpeg_path;
  char *sibling;
  char *link_path;
  char *target_path;
  char *directory;
  gchar *bytes = NULL;
  gsize length = 0;
  GError *error = NULL;
  EogCropFileStamp before = { 0 };
  EogCropFileStamp after = { 0 };
  struct stat status;
  int row;

  source = gdk_pixbuf_new (GDK_COLORSPACE_RGB, TRUE, 8, 32, 24);
  for (row = 0; row < 24; row++) {
    int column;
    for (column = 0; column < 32; column++)
      paint (source, column, row, (guchar) (column * 3), (guchar) (row * 5), 40, (guchar) (20 + column));
  }
  paint (source, 0, 0, 1, 2, 3, 0);

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 32, 24);
  step = (EogCropRect) { 4, 2, 20, 16 };
  eog_crop_edit_apply (&edit, &step);
  step = (EogCropRect) { 3, 1, 10, 8 };
  eog_crop_edit_apply (&edit, &step);
  absolute = eog_crop_edit_working (&edit);
  extracted = eog_crop_save_extract (source, &absolute);
  expect (extracted != NULL &&
          gdk_pixbuf_get_width (extracted) == 10 &&
          gdk_pixbuf_get_height (extracted) == 8,
          "nested export dimensions");
  {
    GdkPixbuf *direct = gdk_pixbuf_new_subpixbuf (source, absolute.x, absolute.y, absolute.width, absolute.height);
    GdkPixbuf *direct_copy = gdk_pixbuf_copy (direct);
    expect (pixels_equal (extracted, direct_copy), "nested export matches one direct crop");
    g_object_unref (direct_copy);
    g_object_unref (direct);
  }
  expect (gdk_pixbuf_get_pixels (source)[3] == 0, "original alpha stays unchanged");

  png_path = fixture_path ("nested.png");
  expect (write_image (extracted, png_path, EOG_CROP_FORMAT_PNG), "write nested png");
  reloaded = gdk_pixbuf_new_from_file (png_path, &error);
  expect (error == NULL && reloaded != NULL, "reload nested png");
  g_clear_error (&error);
  expect (pixels_equal (extracted, reloaded), "png round trip keeps pixels and alpha");
  g_clear_object (&reloaded);
  g_clear_object (&extracted);

  step = (EogCropRect) { 1, 1, 1, 1 };
  expect (eog_crop_document_output (&edit, &step, TRUE, &absolute, &apply), "unapplied output");
  expect (apply && absolute.x == eog_crop_edit_working (&edit).x + 1, "unapplied selection is composed");
  extracted = eog_crop_save_extract (source, &absolute);
  expect (gdk_pixbuf_get_width (extracted) == 1 && gdk_pixbuf_get_height (extracted) == 1, "one pixel export");
  g_clear_object (&extracted);

  absolute = (EogCropRect) { 0, 0, 32, 24 };
  extracted = eog_crop_save_extract (source, &absolute);
  expect (gdk_pixbuf_get_width (extracted) == 32 && gdk_pixbuf_get_height (extracted) == 24, "full image export");
  g_clear_object (&extracted);

  flat = eog_crop_save_flatten_white (source);
  expect (flat != NULL && !gdk_pixbuf_get_has_alpha (flat), "jpeg preparation removes alpha");
  expect (gdk_pixbuf_get_pixels (flat)[0] == 255 &&
          gdk_pixbuf_get_pixels (flat)[1] == 255 &&
          gdk_pixbuf_get_pixels (flat)[2] == 255,
          "transparent pixel flattens onto white");
  g_object_unref (flat);

  jpeg_path = fixture_path ("flat.jpg");
  {
    GdkPixbuf *red = solid (8, 6, TRUE, 255, 0, 0, 255);
    GdkPixbuf *clear = solid (4, 4, TRUE, 0, 0, 0, 0);
    expect (write_image (red, jpeg_path, EOG_CROP_FORMAT_JPEG), "write jpeg");
    reloaded = gdk_pixbuf_new_from_file (jpeg_path, &error);
    expect (error == NULL &&
            reloaded != NULL &&
            gdk_pixbuf_get_width (reloaded) == 8 &&
            gdk_pixbuf_get_height (reloaded) == 6,
            "jpeg dimensions");
    g_clear_error (&error);
    expect (reloaded != NULL && gdk_pixbuf_get_pixels (reloaded)[0] > 240, "jpeg keeps a strong red");
    g_clear_object (&reloaded);
    g_object_unref (red);

    expect (write_image (clear, jpeg_path, EOG_CROP_FORMAT_JPEG), "write transparent jpeg");
    reloaded = gdk_pixbuf_new_from_file (jpeg_path, &error);
    expect (error == NULL && reloaded != NULL && gdk_pixbuf_get_pixels (reloaded)[0] > 240, "jpeg transparency becomes white");
    g_clear_error (&error);
    g_clear_object (&reloaded);
    g_object_unref (clear);
  }

  sibling = fixture_path ("keep.txt");
  g_file_set_contents (sibling, "ORIGINAL", -1, NULL);
  directory = fixture_path ("not-a-file");
  g_mkdir_with_parents (directory, 0755);
  expect (!eog_crop_save_write_bytes (directory, (const guint8 *) "nope", 4, NULL, NULL, &error), "directory replacement fails");
  expect (error != NULL, "directory replacement reports an error");
  g_clear_error (&error);
  {
    char *kept = NULL;
    g_file_get_contents (sibling, &kept, NULL, NULL);
    expect_text ("failed replacement keeps the original", kept, "ORIGINAL");
    g_free (kept);
  }

  expect (eog_crop_save_encode_buffer (source, EOG_CROP_FORMAT_PNG, &bytes, &length, &error), "encode before replace");
  g_clear_error (&error);
  expect (eog_crop_file_stamp (sibling, &before), "stamp before replace");
  g_file_set_contents (sibling, "CHANGED", -1, NULL);
  expect (!eog_crop_save_write_bytes (sibling, (const guint8 *) bytes, length, &before, NULL, &error), "external change blocks replacement");
  g_clear_error (&error);
  {
    char *kept = NULL;
    g_file_get_contents (sibling, &kept, NULL, NULL);
    expect_text ("blocked replacement keeps the new disk contents", kept, "CHANGED");
    g_free (kept);
  }
  expect (eog_crop_save_write_bytes (sibling, (const guint8 *) bytes, length, NULL, NULL, &error), "forced replacement writes");
  g_clear_error (&error);
  expect (eog_crop_file_stamp (sibling, &after), "stamp after our save");
  expect (!eog_crop_file_stamp_equal (&before, &after), "our save gets a new stamp");
  eog_crop_file_stamp_clear (&before);
  before = after;
  before.etag = g_strdup (after.etag);
  expect (eog_crop_file_stamp_equal (&before, &after), "a fresh stamp matches the save");

  target_path = fixture_path ("link-target.bin");
  link_path = fixture_path ("link.bin");
  g_file_set_contents (target_path, "OLD", -1, NULL);
  unlink (link_path);
  expect (symlink (target_path, link_path) == 0, "create symlink");
  expect (eog_crop_save_write_bytes (link_path, (const guint8 *) "NEW", 3, NULL, NULL, &error), "write through symlink");
  g_clear_error (&error);
  {
    char *kept = NULL;
    g_file_get_contents (target_path, &kept, NULL, NULL);
    expect_text ("symlink target is replaced", kept, "NEW");
    g_free (kept);
  }
  expect (lstat (link_path, &status) == 0 && S_ISLNK (status.st_mode), "symlink itself remains a link");

  {
    GDir *scan = g_dir_open (fixture_dir, 0, NULL);
    const char *name;
    int leftover = 0;
    while (scan != NULL && (name = g_dir_read_name (scan)) != NULL) {
      if (g_str_has_prefix (name, ".eog-crop-save-"))
        leftover++;
    }
    if (scan != NULL)
      g_dir_close (scan);
    expect (leftover == 0, "temporary files are removed");
  }

  g_free (bytes);
  g_free (png_path);
  g_free (jpeg_path);
  g_free (sibling);
  g_free (directory);
  g_free (target_path);
  g_free (link_path);
  eog_crop_file_stamp_clear (&before);
  eog_crop_file_stamp_clear (&after);
  g_clear_object (&extracted);
  g_object_unref (source);
  eog_crop_edit_clear (&edit);
}

static void
test_failed_save_keeps_state (void)
{
  EogCropEdit edit;
  EogCropDocument document;
  EogCropRect full = { 0, 0, 8, 8 };
  EogCropRect crop = { 1, 1, 4, 4 };
  EogCropFileStamp stamp = { 0 };
  char *directory;
  char *path;
  GError *error = NULL;
  int position;

  directory = fixture_path ("readonly");
  path = g_build_filename (directory, "image.png", NULL);
  g_mkdir_with_parents (directory, 0755);
  g_file_set_contents (path, "ORIGINAL", -1, NULL);
  expect (eog_crop_file_stamp (path, &stamp), "stamp the protected file");

  memset (&edit, 0, sizeof edit);
  eog_crop_document_init (&document);
  eog_crop_edit_init (&edit, 8, 8);
  eog_crop_document_set_original (&document, &full, path);
  expect (eog_crop_edit_apply (&edit, &crop), "crop before a failed save");
  position = edit.position;
  expect (chmod (directory, 0555) == 0, "make the destination directory read-only");
  expect (!eog_crop_save_write_bytes (path, (const guint8 *) "PNGDATA", 7, &stamp, NULL, &error),
          "read-only directory blocks replacement");
  g_clear_error (&error);
  expect (chmod (directory, 0755) == 0, "restore the destination directory");
  {
    char *kept = NULL;
    g_file_get_contents (path, &kept, NULL, NULL);
    expect_text ("read-only failure keeps the original bytes", kept, "ORIGINAL");
    g_free (kept);
  }
  expect (edit.position == position, "failed save does not change history");
  expect (eog_crop_document_is_dirty (&document, &edit, NULL, FALSE), "failed save stays dirty");
  expect_text ("failed export keeps the original path", document.original_path, path);
  expect (eog_crop_document_automatic_destination (&document) == NULL, "a cancelled export has no write target");

  eog_crop_edit_clear (&edit);
  eog_crop_document_clear (&document);
  eog_crop_file_stamp_clear (&stamp);
  g_free (path);
  g_free (directory);
}

static void
test_save_as_names_and_identity (void)
{
  char *original;
  char *sibling;
  char *link_path;
  char *hard_path;
  char *suggested;
  char *kept = NULL;
  char *cwd;
  char *crop_one;
  char *crop_two;

  original = fixture_path ("characters.png");
  sibling = fixture_path ("other.png");
  g_file_set_contents (original, "PNG-ORIGINAL", -1, NULL);
  g_file_set_contents (sibling, "OTHER", -1, NULL);

  expect (eog_crop_document_automatic_destination (NULL) == NULL, "direct save is not available");
  expect (eog_crop_save_identifies_original (original, original), "the same path is the original");
  cwd = g_get_current_dir ();
  expect (chdir (fixture_dir) == 0, "use the fixture as the working directory");
  expect (eog_crop_save_identifies_original ("characters.png", original), "a relative path matches the original");
  expect (eog_crop_save_identifies_original ("./characters.png", original), "a dotted path matches the original");
  expect (chdir (cwd) == 0, "restore the working directory");
  g_free (cwd);

  link_path = fixture_path ("characters-link.png");
  hard_path = fixture_path ("characters-hard.png");
  unlink (link_path);
  unlink (hard_path);
  expect (symlink (original, link_path) == 0, "create a symlink alias");
  expect (eog_crop_save_identifies_original (link_path, original), "a symlink identifies the original");
  expect (link (original, hard_path) == 0, "create a hard-link alias");
  expect (eog_crop_save_identifies_original (hard_path, original), "a hard link identifies the original");
  expect (!eog_crop_save_identifies_original (sibling, original), "another file is not the original");
  g_file_get_contents (original, &kept, NULL, NULL);
  expect_text ("rejecting the original leaves its bytes", kept, "PNG-ORIGINAL");
  g_free (kept);
  expect (!eog_crop_save_write_bytes (original, (const guint8 *) "NEW", 3, NULL, original, NULL), "the writer refuses the original path");
  expect (!eog_crop_save_write_bytes (link_path, (const guint8 *) "NEW", 3, NULL, original, NULL), "the writer refuses a symlink to the original");
  expect (!eog_crop_save_write_bytes (hard_path, (const guint8 *) "NEW", 3, NULL, original, NULL), "the writer refuses a hard link to the original");
  expect (eog_crop_save_write_bytes (sibling, (const guint8 *) "NEW", 3, NULL, original, NULL), "an unrelated file can still be replaced");
  g_file_get_contents (sibling, &kept, NULL, NULL);
  expect_text ("the unrelated replacement is explicit", kept, "NEW");
  g_free (kept);
  g_file_get_contents (original, &kept, NULL, NULL);
  expect_text ("replacing another file leaves the original", kept, "PNG-ORIGINAL");
  g_free (kept);

  suggested = eog_crop_save_suggest_filename ("photo.jpg", NULL, NULL, EOG_CROP_FORMAT_PNG);
  expect_text ("jpg becomes png crop", suggested, "photo-crop.png");
  g_free (suggested);
  suggested = eog_crop_save_suggest_filename ("photo.v2.jpg", NULL, NULL, EOG_CROP_FORMAT_PNG);
  expect_text ("multiple dots keep the stem", suggested, "photo.v2-crop.png");
  g_free (suggested);
  suggested = eog_crop_save_suggest_filename ("фото.png", NULL, NULL, EOG_CROP_FORMAT_PNG);
  expect_text ("unicode name", suggested, "фото-crop.png");
  g_free (suggested);
  suggested = eog_crop_save_suggest_filename ("characters.png", NULL, NULL, EOG_CROP_FORMAT_JPEG);
  expect_text ("jpeg suggestion", suggested, "characters-crop.jpg");
  g_free (suggested);
  suggested = eog_crop_save_suggest_filename ("photo-crop.png", NULL, NULL, EOG_CROP_FORMAT_PNG);
  expect_text ("existing crop suffix advances", suggested, "photo-crop-2.png");
  g_free (suggested);

  suggested = eog_crop_save_suggest_filename ("characters.png", fixture_dir, original, EOG_CROP_FORMAT_PNG);
  expect_text ("first free name", suggested, "characters-crop.png");
  g_free (suggested);
  crop_one = fixture_path ("characters-crop.png");
  crop_two = fixture_path ("characters-crop-2.png");
  g_file_set_contents (crop_one, "one", -1, NULL);
  suggested = eog_crop_save_suggest_filename ("characters.png", fixture_dir, original, EOG_CROP_FORMAT_PNG);
  expect_text ("second free name", suggested, "characters-crop-2.png");
  g_free (suggested);
  g_file_set_contents (crop_two, "two", -1, NULL);
  suggested = eog_crop_save_suggest_filename ("characters.png", fixture_dir, original, EOG_CROP_FORMAT_PNG);
  expect_text ("third free name", suggested, "characters-crop-3.png");
  g_free (suggested);

  g_free (original);
  g_free (sibling);
  g_free (link_path);
  g_free (hard_path);
  g_free (crop_one);
  g_free (crop_two);
}

static void
test_selection_memory (void)
{
  char *directory;
  char *path;
  char *blocked;
  EogCropRect sample = { 276, 563, 270, 277 };
  EogCropRect exact = { 0, 0, 600, 900 };
  EogCropRect pixel = { 0, 0, 1, 1 };
  EogCropRect negative = { -1, 0, 10, 10 };
  EogCropRect empty = { 0, 0, 0, 10 };
  EogCropRect overflow = { 1, 0, G_MAXINT, 1 };
  EogCropRect local = { 10, 20, 30, 40 };
  EogCropRect nudged = { 11, 20, 30, 40 };
  EogCropRect loaded = { 0, 0, 0, 0 };
  EogCropRect older = { 1, 1, 2, 2 };
  EogCropRect newer = { 4, 5, 6, 7 };
  GKeyFile *file;
  struct stat status;
  struct timespec times[2];

  directory = fixture_path ("config-root");
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  path = eog_crop_memory_config_path ();
  expect (g_str_has_prefix (path, directory), "tests do not use the home config");
  expect (g_str_has_suffix (path, "/image-viewer-plugins/editor.ini"), "config file name");
  expect (!eog_crop_memory_get (&loaded), "a missing file leaves no selection");

  expect (eog_crop_selection_fits (&sample, 1920, 1080), "1920 image can restore the sample");
  expect (eog_crop_selection_fits (&sample, 600, 900), "600 image can restore the sample");
  expect (!eog_crop_selection_fits (&sample, 500, 500), "500 image cannot restore the sample");
  expect (!eog_crop_selection_fits (&sample, 300, 1200), "300 image cannot restore the sample");
  expect (eog_crop_selection_fits (&exact, 600, 900), "an exact boundary fits");
  expect (eog_crop_selection_fits (&pixel, 1, 1), "a one pixel selection fits");
  expect (!eog_crop_selection_fits (&negative, 100, 100), "negative coordinates are rejected");
  expect (!eog_crop_selection_fits (&empty, 100, 100), "zero dimensions are rejected");
  expect (!eog_crop_selection_fits (&overflow, G_MAXINT, 10), "an overflowing rectangle is rejected");
  expect (eog_crop_selection_fits (&sample, 1920, 1080), "fit does not depend on zoom");

  expect (eog_crop_memory_should_restore (EOG_CROP_RESTORE_ENTER), "restore when entering crop mode");
  expect (!eog_crop_memory_should_restore (EOG_CROP_RESTORE_APPLY), "do not restore after apply");
  expect (!eog_crop_memory_should_restore (EOG_CROP_RESTORE_UNDO), "do not restore after undo");
  expect (!eog_crop_memory_should_restore (EOG_CROP_RESTORE_REDO), "do not restore after redo");
  expect (!eog_crop_memory_should_restore (EOG_CROP_RESTORE_EXPORT), "do not restore after export");
  expect (!eog_crop_memory_should_restore (EOG_CROP_RESTORE_ESCAPE), "do not restore after escape");
  expect (!eog_crop_memory_should_restore (EOG_CROP_RESTORE_ZOOM), "do not restore after zoom");
  expect (!eog_crop_memory_should_restore (EOG_CROP_RESTORE_WINDOW), "do not restore after a window resize");

  expect (eog_crop_memory_should_store (EOG_CROP_REMEMBER_NUDGE, &sample, 1920, 1080), "keyboard movement is remembered");
  expect (eog_crop_memory_should_store (EOG_CROP_REMEMBER_MOVE, &sample, 1920, 1080), "a move is remembered");
  expect (eog_crop_memory_should_store (EOG_CROP_REMEMBER_RESIZE, &sample, 1920, 1080), "a resize is remembered");
  expect (!eog_crop_memory_should_store (EOG_CROP_REMEMBER_SELECT_ALL, &sample, 1920, 1080), "select all is not remembered");
  expect (!eog_crop_memory_should_store (EOG_CROP_REMEMBER_NUDGE, &exact, 600, 900), "a full-image selection is not remembered");
  expect (!eog_crop_memory_should_store (EOG_CROP_REMEMBER_UNDO, &sample, 1920, 1080), "undo does not replace memory");
  expect (!eog_crop_memory_should_store (EOG_CROP_REMEMBER_REDO, &sample, 1920, 1080), "redo does not replace memory");
  expect (!eog_crop_memory_should_store (EOG_CROP_REMEMBER_ZOOM, &sample, 1920, 1080), "zoom does not replace memory");
  expect (!eog_crop_memory_should_store (EOG_CROP_REMEMBER_RESTORE, &sample, 1920, 1080), "restoration does not rewrite memory");
  expect (!eog_crop_memory_should_store (EOG_CROP_REMEMBER_ESCAPE, &sample, 1920, 1080), "escape does not replace memory");
  expect (!eog_crop_memory_should_store (EOG_CROP_REMEMBER_INCOMPATIBLE, &sample, 100, 100), "an incompatible image does not erase memory");

  eog_crop_memory_remember (&local);
  expect (eog_crop_memory_get (&loaded) && loaded.x == 10 && loaded.y == 20, "nested coordinates stay as shown");
  expect (!g_file_test (path, G_FILE_TEST_EXISTS), "pointer motion is not written immediately");
  eog_crop_memory_remember (&nudged);
  eog_crop_memory_flush ();
  expect (g_file_test (path, G_FILE_TEST_EXISTS), "a completed change is written");
  expect (stat (path, &status) == 0 && (status.st_mode & 0777) == 0600, "the config file is private");
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  expect (eog_crop_memory_get (&loaded) && loaded.x == 11 && loaded.width == 30 && loaded.height == 40,
          "the saved rectangle reloads");

  file = g_key_file_new ();
  g_key_file_load_from_file (file, path, G_KEY_FILE_NONE, NULL);
  g_key_file_set_string (file, "Future", "Keep", "yes");
  g_key_file_save_to_file (file, path, NULL);
  g_key_file_free (file);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  eog_crop_memory_remember (&sample);
  eog_crop_memory_flush ();
  file = g_key_file_new ();
  g_key_file_load_from_file (file, path, G_KEY_FILE_NONE, NULL);
  {
    char *kept_value = g_key_file_get_string (file, "Future", "Keep", NULL);
    expect_text ("unrelated config keys stay", kept_value, "yes");
    g_free (kept_value);
  }
  g_key_file_free (file);
  expect (eog_crop_selection_fits (&sample, 500, 500) == FALSE, "an incompatible image does not clear the stored rectangle");
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  expect (eog_crop_memory_get (&loaded) && loaded.x == 276, "the stored rectangle survives an incompatible image");

  g_file_set_contents (path, "[LastSelection]\nX=1\n", -1, NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  expect (!eog_crop_memory_get (&loaded), "missing keys are ignored");

  g_file_set_contents (path, "[LastSelection]\nX=-4\nY=0\nWidth=1\nHeight=1\n", -1, NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  expect (!eog_crop_memory_get (&loaded), "a negative stored value is ignored");

  g_file_set_contents (path, "[LastSelection]\nX=0\nY=0\nWidth=999999999999999999999\nHeight=1\n", -1, NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  expect (!eog_crop_memory_get (&loaded), "an overflowing stored value is ignored");

  g_file_set_contents (path, "this is not a key file", -1, NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  expect (!eog_crop_memory_get (&loaded), "a corrupt file is ignored");
  eog_crop_memory_remember (&pixel);
  eog_crop_memory_flush ();
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  expect (eog_crop_memory_get (&loaded) && loaded.width == 1 && loaded.height == 1, "a later selection replaces a corrupt file");

  blocked = fixture_path ("not-a-directory");
  g_file_set_contents (blocked, "blocked", -1, NULL);
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (blocked);
  eog_crop_memory_remember (&local);
  eog_crop_memory_flush ();
  expect (eog_crop_memory_get (&loaded) && loaded.x == 10, "memory still works when the directory cannot be created");

  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  g_file_set_contents (path,
                       "[LastSelection]\nX=4\nY=5\nWidth=6\nHeight=7\n",
                       -1,
                       NULL);
  times[0].tv_sec = 100;
  times[0].tv_nsec = 0;
  times[1] = times[0];
  expect (utimensat (AT_FDCWD, path, times, 0) == 0, "set the other window's file time");
  eog_crop_memory_set_pending_for_test (&older, 50 * G_USEC_PER_SEC);
  eog_crop_memory_flush ();
  eog_crop_memory_reset_for_tests ();
  eog_crop_memory_set_directory (directory);
  expect (eog_crop_memory_get (&loaded) && loaded.x == newer.x && loaded.width == newer.width,
          "a stale window does not overwrite a newer selection");

  eog_crop_memory_reset_for_tests ();
  g_free (blocked);
  g_free (path);
  g_free (directory);
}

int
main (void)
{
  char *root;

  root = g_get_current_dir ();
  fixture_dir = g_build_filename (root, "build", "save-fixtures", NULL);
  g_free (root);
  remove_tree (fixture_dir);
  g_mkdir_with_parents (fixture_dir, 0755);

  test_names ();
  test_dirty_state ();
  test_pixels_and_files ();
  test_failed_save_keeps_state ();
  test_save_as_names_and_identity ();
  test_selection_memory ();

  remove_tree (fixture_dir);
  g_free (fixture_dir);
  printf ("%d passed, %d failed\n", passed, failed);
  return failed == 0 ? 0 : 1;
}
