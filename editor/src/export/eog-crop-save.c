#include "eog-crop-save.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

#define EOG_CROP_JPEG_QUALITY "95"

GQuark
eog_crop_save_error_quark (void)
{
  return g_quark_from_static_string ("eog-crop-save-error");
}

static void
clear_pointer (char **slot)
{
  g_free (*slot);
  *slot = NULL;
}

void
eog_crop_file_stamp_clear (EogCropFileStamp *stamp)
{
  clear_pointer (&stamp->etag);
  stamp->valid = FALSE;
  stamp->size = 0;
  stamp->mtime_sec = 0;
  stamp->mtime_usec = 0;
}

void
eog_crop_document_init (EogCropDocument *document)
{
  memset (document, 0, sizeof *document);
}

void
eog_crop_document_clear (EogCropDocument *document)
{
  clear_pointer (&document->original_path);
  document->has_saved_result = FALSE;
  memset (&document->saved_bounds, 0, sizeof document->saved_bounds);
}

void
eog_crop_document_set_original (EogCropDocument *document,
                                const EogCropRect *full,
                                const char *path)
{
  eog_crop_document_clear (document);
  if (full != NULL)
    document->saved_bounds = *full;
  document->has_saved_result = TRUE;
  document->original_path = g_strdup (path);
}

void
eog_crop_document_note_pixels_replaced (EogCropDocument *document)
{
  document->has_saved_result = FALSE;
}

void
eog_crop_document_commit_export (EogCropDocument *document, const EogCropRect *bounds)
{
  document->has_saved_result = TRUE;
  if (bounds != NULL)
    document->saved_bounds = *bounds;
}

const char *
eog_crop_document_automatic_destination (const EogCropDocument *document)
{
  (void) document;
  return NULL;
}

static gboolean
same_rect (const EogCropRect *first, const EogCropRect *second)
{
  return first->x == second->x &&
         first->y == second->y &&
         first->width == second->width &&
         first->height == second->height;
}

gboolean
eog_crop_document_output (const EogCropEdit *edit,
                          const EogCropRect *selection,
                          gboolean has_selection,
                          EogCropRect *absolute,
                          gboolean *apply_selection)
{
  EogCropRect working = eog_crop_edit_working (edit);

  if (working.width < 1 || working.height < 1)
    return FALSE;

  if (has_selection &&
      selection != NULL &&
      !eog_crop_edit_selection_is_entire (edit, selection)) {
    if (!eog_crop_edit_to_original (edit, selection, absolute))
      return FALSE;
    *apply_selection = TRUE;
    return TRUE;
  }

  *absolute = working;
  *apply_selection = FALSE;
  return TRUE;
}

gboolean
eog_crop_document_is_dirty (const EogCropDocument *document,
                            const EogCropEdit *edit,
                            const EogCropRect *selection,
                            gboolean has_selection)
{
  EogCropRect output;
  gboolean apply_selection = FALSE;

  /* A temporary selection is not an unsaved change. Only an applied crop
   * that differs from the last successful export is dirty. */
  (void) selection;
  (void) has_selection;
  if (!eog_crop_document_output (edit, NULL, FALSE, &output, &apply_selection))
    return FALSE;
  if (!document->has_saved_result)
    return TRUE;
  return !same_rect (&output, &document->saved_bounds);
}

static gboolean
known_image_extension (const char *extension)
{
  return g_ascii_strcasecmp (extension, ".png") == 0 ||
         g_ascii_strcasecmp (extension, ".jpg") == 0 ||
         g_ascii_strcasecmp (extension, ".jpeg") == 0 ||
         g_ascii_strcasecmp (extension, ".gif") == 0 ||
         g_ascii_strcasecmp (extension, ".webp") == 0 ||
         g_ascii_strcasecmp (extension, ".tif") == 0 ||
         g_ascii_strcasecmp (extension, ".tiff") == 0 ||
         g_ascii_strcasecmp (extension, ".bmp") == 0;
}

static const char *
extension_pointer (const char *filename)
{
  const char *base = filename;
  const char *dot;
  const char *slash;

  if (filename == NULL)
    return NULL;

  slash = strrchr (filename, '/');
  if (slash != NULL)
    base = slash + 1;
  dot = strrchr (base, '.');
  if (dot == NULL || dot == base)
    return NULL;
  return dot;
}

static char *
crop_stem (const char *original_basename)
{
  const char *extension;
  char *stem;

  if (original_basename == NULL || original_basename[0] == '\0')
    return g_strdup ("image");

  extension = extension_pointer (original_basename);
  if (extension != NULL && known_image_extension (extension))
    stem = g_strndup (original_basename, (gsize) (extension - original_basename));
  else
    stem = g_strdup (original_basename);

  if (stem[0] == '\0') {
    g_free (stem);
    return g_strdup ("image");
  }
  return stem;
}

char *
eog_crop_save_default_filename (const char *original_basename)
{
  char *stem = crop_stem (original_basename);
  char *series;
  char *name;

  if (g_str_has_suffix (stem, "-crop"))
    series = g_strdup (stem);
  else
    series = g_strconcat (stem, "-crop", NULL);

  name = g_strconcat (series, ".png", NULL);
  g_free (series);
  g_free (stem);
  return name;
}

static char *
candidate_name (const char *series, int sequence, const char *extension)
{
  if (sequence < 2)
    return g_strconcat (series, extension, NULL);
  return g_strdup_printf ("%s-%d%s", series, sequence, extension);
}

char *
eog_crop_save_suggest_filename (const char *original_basename,
                                const char *directory,
                                const char *original_path,
                                EogCropFormat format)
{
  return eog_crop_save_suggest_marked (original_basename, directory, original_path, format, "crop");
}

char *
eog_crop_save_suggest_marked (const char *original_basename,
                              const char *directory,
                              const char *original_path,
                              EogCropFormat format,
                              const char *marker)
{
  char *stem = crop_stem (original_basename);
  char *series;
  char *suffix;
  const char *extension = format == EOG_CROP_FORMAT_JPEG ? ".jpg" : ".png";
  int sequence;

  if (marker == NULL || marker[0] == '\0')
    marker = "crop";
  suffix = g_strconcat ("-", marker, NULL);
  if (g_str_has_suffix (stem, suffix))
    series = g_strdup (stem);
  else
    series = g_strconcat (stem, suffix, NULL);
  g_free (suffix);
  g_free (stem);

  for (sequence = 0; sequence < 10000; sequence++) {
    char *name;
    char *full = NULL;
    gboolean blocked = FALSE;

    if (sequence == 1)
      continue;

    name = candidate_name (series, sequence, extension);
    if (original_basename != NULL && g_strcmp0 (name, original_basename) == 0)
      blocked = TRUE;
    if (!blocked && directory != NULL && directory[0] != '\0') {
      full = g_build_filename (directory, name, NULL);
      if (g_file_test (full, G_FILE_TEST_EXISTS) ||
          eog_crop_save_identifies_original (full, original_path))
        blocked = TRUE;
    } else if (!blocked && eog_crop_save_identifies_original (name, original_path)) {
      blocked = TRUE;
    }

    if (!blocked) {
      g_free (full);
      g_free (series);
      return name;
    }
    g_free (full);
    g_free (name);
  }

  g_free (series);
  return g_strdup (format == EOG_CROP_FORMAT_JPEG ? "image-crop.jpg" : "image-crop.png");
}

gboolean
eog_crop_save_identifies_original (const char *selected, const char *original)
{
  char *selected_full;
  char *original_full;
  struct stat selected_status;
  struct stat original_status;
  gboolean same = FALSE;

  if (selected == NULL || selected[0] == '\0' || original == NULL || original[0] == '\0')
    return FALSE;

  selected_full = g_canonicalize_filename (selected, NULL);
  original_full = g_canonicalize_filename (original, NULL);
  if (g_strcmp0 (selected_full, original_full) == 0)
    same = TRUE;
  else if (stat (selected_full, &selected_status) == 0 &&
           stat (original_full, &original_status) == 0 &&
           S_ISREG (selected_status.st_mode) &&
           S_ISREG (original_status.st_mode) &&
           selected_status.st_dev == original_status.st_dev &&
           selected_status.st_ino == original_status.st_ino)
    same = TRUE;

  g_free (selected_full);
  g_free (original_full);
  return same;
}

EogCropExtension
eog_crop_save_extension_kind (const char *filename)
{
  const char *extension = extension_pointer (filename);

  if (extension == NULL)
    return EOG_CROP_EXT_NONE;
  if (g_ascii_strcasecmp (extension, ".png") == 0)
    return EOG_CROP_EXT_PNG;
  if (g_ascii_strcasecmp (extension, ".jpg") == 0 ||
      g_ascii_strcasecmp (extension, ".jpeg") == 0)
    return EOG_CROP_EXT_JPEG;
  return EOG_CROP_EXT_OTHER;
}

gboolean
eog_crop_save_extension_matches (EogCropFormat format, EogCropExtension kind)
{
  if (kind == EOG_CROP_EXT_NONE)
    return TRUE;
  if (format == EOG_CROP_FORMAT_PNG)
    return kind == EOG_CROP_EXT_PNG;
  return kind == EOG_CROP_EXT_JPEG;
}

char *
eog_crop_save_filename_with_format (const char *filename, EogCropFormat format)
{
  const char *extension;
  const char *suffix = format == EOG_CROP_FORMAT_PNG ? ".png" : ".jpg";
  EogCropExtension kind;
  char *stem;

  if (filename == NULL || filename[0] == '\0')
    return g_strdup (format == EOG_CROP_FORMAT_PNG ? "image.png" : "image.jpg");

  kind = eog_crop_save_extension_kind (filename);
  if (eog_crop_save_extension_matches (format, kind) && kind != EOG_CROP_EXT_NONE)
    return g_strdup (filename);

  extension = extension_pointer (filename);
  if (extension != NULL && kind != EOG_CROP_EXT_NONE)
    stem = g_strndup (filename, (gsize) (extension - filename));
  else
    stem = g_strdup (filename);

  {
    char *result = g_strconcat (stem, suffix, NULL);
    g_free (stem);
    return result;
  }
}

gboolean
eog_crop_file_stamp (const char *path, EogCropFileStamp *stamp)
{
  GFile *file;
  GFileInfo *info;
  GError *error = NULL;

  eog_crop_file_stamp_clear (stamp);
  if (path == NULL)
    return FALSE;

  file = g_file_new_for_path (path);
  info = g_file_query_info (file,
                            G_FILE_ATTRIBUTE_STANDARD_SIZE ","
                            G_FILE_ATTRIBUTE_TIME_MODIFIED ","
                            G_FILE_ATTRIBUTE_TIME_MODIFIED_USEC ","
                            G_FILE_ATTRIBUTE_ETAG_VALUE,
                            G_FILE_QUERY_INFO_NONE,
                            NULL,
                            &error);
  g_object_unref (file);
  if (info == NULL) {
    g_clear_error (&error);
    return FALSE;
  }

  stamp->valid = TRUE;
  stamp->size = (gint64) g_file_info_get_size (info);
  stamp->mtime_sec = (gint64) g_file_info_get_attribute_uint64 (info, G_FILE_ATTRIBUTE_TIME_MODIFIED);
  stamp->mtime_usec = (gint32) g_file_info_get_attribute_uint32 (info, G_FILE_ATTRIBUTE_TIME_MODIFIED_USEC);
  stamp->etag = g_strdup (g_file_info_get_etag (info));
  g_object_unref (info);
  return TRUE;
}

gboolean
eog_crop_file_stamp_equal (const EogCropFileStamp *first, const EogCropFileStamp *second)
{
  if (first == NULL || second == NULL || !first->valid || !second->valid)
    return FALSE;
  if (first->size != second->size ||
      first->mtime_sec != second->mtime_sec ||
      first->mtime_usec != second->mtime_usec)
    return FALSE;
  if (first->etag != NULL && second->etag != NULL && g_strcmp0 (first->etag, second->etag) != 0)
    return FALSE;
  return TRUE;
}

gboolean
eog_crop_save_has_transparency (GdkPixbuf *pixbuf)
{
  int width;
  int height;
  int stride;
  int row;
  int column;
  const guchar *pixels;

  if (pixbuf == NULL || !gdk_pixbuf_get_has_alpha (pixbuf))
    return FALSE;

  width = gdk_pixbuf_get_width (pixbuf);
  height = gdk_pixbuf_get_height (pixbuf);
  stride = gdk_pixbuf_get_rowstride (pixbuf);
  pixels = gdk_pixbuf_get_pixels (pixbuf);
  for (row = 0; row < height; row++) {
    const guchar *line = pixels + row * stride;
    for (column = 0; column < width; column++) {
      if (line[column * 4 + 3] != 255)
        return TRUE;
    }
  }
  return FALSE;
}

GdkPixbuf *
eog_crop_save_extract (GdkPixbuf *original, const EogCropRect *absolute)
{
  GdkPixbuf *view;
  GdkPixbuf *owned;
  int width;
  int height;

  if (original == NULL || absolute == NULL)
    return NULL;

  width = gdk_pixbuf_get_width (original);
  height = gdk_pixbuf_get_height (original);
  if (!eog_crop_rect_is_valid (absolute, width, height))
    return NULL;

  view = gdk_pixbuf_new_subpixbuf (original,
                                   absolute->x,
                                   absolute->y,
                                   absolute->width,
                                   absolute->height);
  if (view == NULL)
    return NULL;

  owned = gdk_pixbuf_copy (view);
  g_object_unref (view);
  return owned;
}

GdkPixbuf *
eog_crop_save_flatten_white (GdkPixbuf *source)
{
  GdkPixbuf *flat;
  int width;
  int height;
  int source_stride;
  int flat_stride;
  int row;
  int column;
  const guchar *source_pixels;
  guchar *flat_pixels;

  if (source == NULL)
    return NULL;
  if (!gdk_pixbuf_get_has_alpha (source))
    return gdk_pixbuf_copy (source);

  width = gdk_pixbuf_get_width (source);
  height = gdk_pixbuf_get_height (source);
  flat = gdk_pixbuf_new (GDK_COLORSPACE_RGB, FALSE, 8, width, height);
  if (flat == NULL)
    return NULL;

  source_stride = gdk_pixbuf_get_rowstride (source);
  flat_stride = gdk_pixbuf_get_rowstride (flat);
  source_pixels = gdk_pixbuf_get_pixels (source);
  flat_pixels = gdk_pixbuf_get_pixels (flat);
  for (row = 0; row < height; row++) {
    const guchar *source_line = source_pixels + row * source_stride;
    guchar *flat_line = flat_pixels + row * flat_stride;
    for (column = 0; column < width; column++) {
      const guchar *pixel = source_line + column * 4;
      guchar *destination = flat_line + column * 3;
      int alpha = pixel[3];
      int channel;

      for (channel = 0; channel < 3; channel++)
        destination[channel] = (guchar) ((pixel[channel] * alpha + 255 * (255 - alpha) + 127) / 255);
    }
  }
  return flat;
}

gboolean
eog_crop_save_encode_buffer (GdkPixbuf *pixbuf,
                             EogCropFormat format,
                             gchar **buffer,
                             gsize *length,
                             GError **error)
{
  GdkPixbuf *encoded = pixbuf;
  gboolean ok;

  if (pixbuf == NULL) {
    g_set_error_literal (error, EOG_CROP_SAVE_ERROR, EOG_CROP_SAVE_ERROR_IO, "There is no image to save.");
    return FALSE;
  }

  if (format == EOG_CROP_FORMAT_JPEG) {
    encoded = eog_crop_save_flatten_white (pixbuf);
    if (encoded == NULL) {
      g_set_error_literal (error, EOG_CROP_SAVE_ERROR, EOG_CROP_SAVE_ERROR_IO, "Could not prepare the JPEG image.");
      return FALSE;
    }
    ok = gdk_pixbuf_save_to_buffer (encoded, buffer, length, "jpeg", error, "quality", EOG_CROP_JPEG_QUALITY, NULL);
    g_object_unref (encoded);
    return ok;
  }

  return gdk_pixbuf_save_to_buffer (encoded, buffer, length, "png", error, NULL);
}

static gboolean
write_all (int fd, const guint8 *data, gsize length, GError **error)
{
  gsize offset = 0;

  while (offset < length) {
    ssize_t written = write (fd, data + offset, length - offset);
    if (written < 0) {
      if (errno == EINTR)
        continue;
      g_set_error (error, EOG_CROP_SAVE_ERROR, EOG_CROP_SAVE_ERROR_IO, "Could not write the image data: %s", g_strerror (errno));
      return FALSE;
    }
    offset += (gsize) written;
  }
  return TRUE;
}

static gboolean
refuse_original (const char *path, const char *protected_original, GError **error)
{
  if (!eog_crop_save_identifies_original (path, protected_original))
    return FALSE;
  g_set_error_literal (error,
                       EOG_CROP_SAVE_ERROR,
                       EOG_CROP_SAVE_ERROR_TYPE,
                       "The original image cannot be replaced. Please choose a different file name.");
  return TRUE;
}

gboolean
eog_crop_save_write_bytes (const char *path,
                           const guint8 *data,
                           gsize length,
                           const EogCropFileStamp *expected,
                           const char *protected_original,
                           GError **error)
{
  struct stat status;
  char *final_path = NULL;
  char *directory = NULL;
  char *temporary = NULL;
  int descriptor = -1;
  mode_t mode = 0666;
  gboolean preserve_mode = FALSE;
  gboolean ok = FALSE;

  if (path == NULL || path[0] != '/') {
    g_set_error_literal (error,
                         EOG_CROP_SAVE_ERROR,
                         EOG_CROP_SAVE_ERROR_UNSUPPORTED,
                         "Only a local file can be replaced. Choose Save As and pick a file on this computer.");
    return FALSE;
  }

  if (lstat (path, &status) == 0) {
    if (S_ISLNK (status.st_mode)) {
      char resolved[PATH_MAX];
      if (realpath (path, resolved) == NULL || lstat (resolved, &status) != 0 || !S_ISREG (status.st_mode)) {
        g_set_error_literal (error,
                             EOG_CROP_SAVE_ERROR,
                             EOG_CROP_SAVE_ERROR_TYPE,
                             "The symbolic link does not point at a regular file.");
        return FALSE;
      }
      final_path = g_strdup (resolved);
      mode = status.st_mode & 0777;
      preserve_mode = TRUE;
    } else if (!S_ISREG (status.st_mode)) {
      g_set_error_literal (error,
                           EOG_CROP_SAVE_ERROR,
                           EOG_CROP_SAVE_ERROR_TYPE,
                           "The destination is not a regular file.");
      return FALSE;
    } else {
      final_path = g_strdup (path);
      mode = status.st_mode & 0777;
      preserve_mode = TRUE;
    }
  } else if (errno != ENOENT) {
    g_set_error (error, EOG_CROP_SAVE_ERROR, EOG_CROP_SAVE_ERROR_IO, "Could not inspect the destination: %s", g_strerror (errno));
    return FALSE;
  } else {
    final_path = g_strdup (path);
  }

  if (expected != NULL && expected->valid) {
    EogCropFileStamp current = { 0 };
    if (!eog_crop_file_stamp (final_path, &current) || !eog_crop_file_stamp_equal (expected, &current)) {
      eog_crop_file_stamp_clear (&current);
      g_set_error_literal (error,
                           EOG_CROP_SAVE_ERROR,
                           EOG_CROP_SAVE_ERROR_CHANGED,
                           "The file changed on disk.");
      goto out;
    }
    eog_crop_file_stamp_clear (&current);
  }

  if (refuse_original (final_path, protected_original, error))
    goto out;

  directory = g_path_get_dirname (final_path);
  temporary = g_strdup_printf ("%s/.eog-crop-save-XXXXXX", directory);
  descriptor = g_mkstemp (temporary);
  if (descriptor < 0) {
    g_set_error (error,
                 EOG_CROP_SAVE_ERROR,
                 EOG_CROP_SAVE_ERROR_IO,
                 "Could not create a temporary file in the destination folder: %s",
                 g_strerror (errno));
    goto out;
  }

  if (!write_all (descriptor, data, length, error))
    goto out;
  if (fsync (descriptor) != 0) {
    g_set_error (error, EOG_CROP_SAVE_ERROR, EOG_CROP_SAVE_ERROR_IO, "Could not finish writing the image: %s", g_strerror (errno));
    goto out;
  }
  if (preserve_mode && fchmod (descriptor, mode) != 0) {
    g_set_error (error, EOG_CROP_SAVE_ERROR, EOG_CROP_SAVE_ERROR_IO, "Could not preserve the file permissions: %s", g_strerror (errno));
    goto out;
  }
  if (close (descriptor) != 0) {
    descriptor = -1;
    g_set_error (error, EOG_CROP_SAVE_ERROR, EOG_CROP_SAVE_ERROR_IO, "Could not close the temporary file: %s", g_strerror (errno));
    goto out;
  }
  descriptor = -1;

  if (refuse_original (final_path, protected_original, error))
    goto out;

  if (rename (temporary, final_path) != 0) {
    g_set_error (error, EOG_CROP_SAVE_ERROR, EOG_CROP_SAVE_ERROR_IO, "Could not replace the destination file: %s", g_strerror (errno));
    goto out;
  }

  clear_pointer (&temporary);
  ok = TRUE;

out:
  if (descriptor >= 0)
    close (descriptor);
  if (temporary != NULL)
    unlink (temporary);
  g_free (temporary);
  g_free (directory);
  g_free (final_path);
  return ok;
}
