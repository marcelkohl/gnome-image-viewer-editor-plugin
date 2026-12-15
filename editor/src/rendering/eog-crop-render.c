#include "eog-crop-render.h"

#include <math.h>

static double
channel_mix (double channel, double toward, double amount)
{
  double mixed = channel + (toward - channel) * amount;
  if (mixed < 0.0)
    return 0.0;
  if (mixed > 1.0)
    return 1.0;
  return mixed;
}

static void
outside_background (const EogCropPalette *palette, GdkRGBA *color)
{
  double luminance = 0.2126 * palette->background.red +
                     0.7152 * palette->background.green +
                     0.0722 * palette->background.blue;
  double toward = luminance < 0.45 ? 1.0 : 0.0;
  double amount = luminance < 0.45 ? 0.16 : 0.08;

  color->red = channel_mix (palette->background.red, toward, amount);
  color->green = channel_mix (palette->background.green, toward, amount);
  color->blue = channel_mix (palette->background.blue, toward, amount);
  color->alpha = 1.0;
}

void
eog_crop_palette_from_style (GtkStyleContext *context, EogCropPalette *palette)
{
  palette->background.red = 0.95;
  palette->background.green = 0.95;
  palette->background.blue = 0.95;
  palette->background.alpha = 1.0;
  palette->foreground.red = 0.1;
  palette->foreground.green = 0.1;
  palette->foreground.blue = 0.1;
  palette->foreground.alpha = 1.0;
  palette->accent.red = 0.21;
  palette->accent.green = 0.52;
  palette->accent.blue = 0.89;
  palette->accent.alpha = 1.0;

  if (context == NULL)
    return;

  gtk_style_context_lookup_color (context, "theme_bg_color", &palette->background);
  gtk_style_context_lookup_color (context, "theme_fg_color", &palette->foreground);
  gtk_style_context_lookup_color (context, "theme_selected_bg_color", &palette->accent);

  if (palette->background.alpha < 0.5) {
    double luminance = 0.2126 * palette->foreground.red +
                       0.7152 * palette->foreground.green +
                       0.0722 * palette->foreground.blue;
    double shade = luminance > 0.5 ? 0.16 : 0.94;
    palette->background.red = shade;
    palette->background.green = shade;
    palette->background.blue = shade;
    palette->background.alpha = 1.0;
  }
}

static void
snap_stroke_rect (double *x, double *y, double *width, double *height)
{
  double x2, y2;

  if (*width < 1.0 || *height < 1.0)
    return;

  x2 = *x + *width;
  y2 = *y + *height;
  *x = floor (*x) + 0.5;
  *y = floor (*y) + 0.5;
  x2 = floor (x2) + 0.5;
  y2 = floor (y2) + 0.5;
  if (x2 < *x + 1.0)
    x2 = *x + 1.0;
  if (y2 < *y + 1.0)
    y2 = *y + 1.0;
  *width = x2 - *x;
  *height = y2 - *y;
}

static void
draw_handle (cairo_t *cr, double cx, double cy)
{
  double left = floor (cx) - 3.5;
  double top = floor (cy) - 3.5;

  cairo_rectangle (cr, left, top, 7.0, 7.0);
  cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 1.0);
  cairo_fill_preserve (cr);
  cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.85);
  cairo_set_line_width (cr, 1.0);
  cairo_stroke (cr);
}

static void
draw_dimensions_label (cairo_t *cr,
                       PangoLayout *label,
                       const EogCropBox *selection,
                       double viewport_width,
                       double viewport_height)
{
  int text_width = 0;
  int text_height = 0;
  double box_w, box_h, x, y;
  const double pad_x = 6.0;
  const double pad_y = 3.0;
  const double gap = EOG_CROP_HANDLE_SIZE * 0.5 + 6.0;

  if (label == NULL)
    return;

  pango_layout_get_pixel_size (label, &text_width, &text_height);
  if (text_width < 1 || text_height < 1)
    return;

  box_w = text_width + pad_x * 2.0;
  box_h = text_height + pad_y * 2.0;
  x = selection->x + (selection->width - box_w) * 0.5;
  y = selection->y - box_h - gap;
  if (y < 4.0)
    y = selection->y + selection->height + gap;
  if (y + box_h > viewport_height - 4.0)
    y = selection->y + gap;
  if (y + box_h > viewport_height - 4.0)
    y = 4.0;

  if (x < 4.0)
    x = 4.0;
  if (x + box_w > viewport_width - 4.0)
    x = viewport_width - box_w - 4.0;
  if (x < 4.0)
    x = 4.0;

  cairo_save (cr);
  cairo_new_path (cr);
  cairo_rectangle (cr, floor (x), floor (y), box_w, box_h);
  cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.75);
  cairo_fill (cr);
  cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 1.0);
  cairo_move_to (cr, floor (x) + pad_x, floor (y) + pad_y);
  pango_cairo_show_layout (cr, label);
  cairo_restore (cr);
}

static void
paint_checker (cairo_t *cr, const EogCropFrame *frame, const GdkRGBA *matte)
{
  double luminance = 0.2126 * matte->red + 0.7152 * matte->green + 0.0722 * matte->blue;
  double dark = luminance < 0.45 ? 0.20 : 0.78;
  double light = luminance < 0.45 ? 0.28 : 0.88;
  const double cell = 16.0;
  double x;
  double y;

  for (y = frame->origin_y; y < frame->origin_y + frame->scaled_height; y += cell) {
    for (x = frame->origin_x; x < frame->origin_x + frame->scaled_width; x += cell) {
      int column = (int) floor ((x - frame->origin_x) / cell);
      int row = (int) floor ((y - frame->origin_y) / cell);
      double shade = ((column + row) & 1) == 0 ? light : dark;
      double w = cell;
      double h = cell;

      if (x + w > frame->origin_x + frame->scaled_width)
        w = frame->origin_x + frame->scaled_width - x;
      if (y + h > frame->origin_y + frame->scaled_height)
        h = frame->origin_y + frame->scaled_height - y;
      cairo_rectangle (cr, x, y, w, h);
      cairo_set_source_rgb (cr, shade, shade, shade);
      cairo_fill (cr);
    }
  }
}

void
eog_crop_render_working_image (cairo_t *cr,
                               GdkPixbuf *pixbuf,
                               const EogCropFrame *frame,
                               double viewport_width,
                               double viewport_height,
                               const GdkRGBA *backdrop,
                               gboolean checkerboard,
                               const GdkRGBA *matte)
{
  cairo_save (cr);
  cairo_set_source_rgba (cr, backdrop->red, backdrop->green, backdrop->blue, 1.0);
  cairo_paint (cr);

  if (frame->scaled_width > 0.0 && frame->scaled_height > 0.0) {
    cairo_save (cr);
    cairo_rectangle (cr, frame->origin_x, frame->origin_y, frame->scaled_width, frame->scaled_height);
    cairo_clip (cr);
    if (checkerboard)
      paint_checker (cr, frame, matte);
    else {
      cairo_set_source_rgba (cr, matte->red, matte->green, matte->blue, 1.0);
      cairo_paint (cr);
    }

    if (pixbuf != NULL && gdk_pixbuf_get_width (pixbuf) > 0 && gdk_pixbuf_get_height (pixbuf) > 0) {
      cairo_save (cr);
      cairo_translate (cr, frame->origin_x, frame->origin_y);
      cairo_scale (cr,
                   frame->scaled_width / (double) gdk_pixbuf_get_width (pixbuf),
                   frame->scaled_height / (double) gdk_pixbuf_get_height (pixbuf));
      gdk_cairo_set_source_pixbuf (cr, pixbuf, 0.0, 0.0);
      cairo_pattern_set_filter (cairo_get_source (cr), CAIRO_FILTER_BILINEAR);
      cairo_paint (cr);
      cairo_restore (cr);
    }
    cairo_restore (cr);
  }

  cairo_restore (cr);
  (void) viewport_width;
  (void) viewport_height;
}

void
eog_crop_render_notice (cairo_t *cr,
                        PangoLayout *layout,
                        double viewport_width,
                        double viewport_height)
{
  int text_width = 0;
  int text_height = 0;
  double box_w, box_h, x, y;
  const double pad_x = 8.0;
  const double pad_y = 4.0;

  if (layout == NULL)
    return;

  pango_layout_get_pixel_size (layout, &text_width, &text_height);
  if (text_width < 1 || text_height < 1)
    return;

  box_w = text_width + pad_x * 2.0;
  box_h = text_height + pad_y * 2.0;
  x = (viewport_width - box_w) * 0.5;
  y = viewport_height - box_h - 12.0;
  if (x < 4.0)
    x = 4.0;
  if (y < 4.0)
    y = 4.0;

  cairo_save (cr);
  cairo_rectangle (cr, floor (x), floor (y), box_w, box_h);
  cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.75);
  cairo_fill (cr);
  cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 1.0);
  cairo_move_to (cr, floor (x) + pad_x, floor (y) + pad_y);
  pango_cairo_show_layout (cr, layout);
  cairo_restore (cr);
}

void
eog_crop_render_selection (cairo_t *cr,
                           const EogCropFrame *frame,
                           const EogCropBox *selection,
                           const EogCropHandles *handles,
                           PangoLayout *label,
                           double viewport_width,
                           double viewport_height)
{
  double stroke_x, stroke_y, stroke_w, stroke_h;

  cairo_save (cr);
  cairo_rectangle (cr, frame->origin_x, frame->origin_y, frame->scaled_width, frame->scaled_height);
  cairo_clip (cr);

  cairo_set_fill_rule (cr, CAIRO_FILL_RULE_EVEN_ODD);
  cairo_rectangle (cr, frame->origin_x, frame->origin_y, frame->scaled_width, frame->scaled_height);
  cairo_rectangle (cr, selection->x, selection->y, selection->width, selection->height);
  cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.50);
  cairo_fill (cr);
  cairo_restore (cr);

  stroke_x = selection->x;
  stroke_y = selection->y;
  stroke_w = selection->width;
  stroke_h = selection->height;
  snap_stroke_rect (&stroke_x, &stroke_y, &stroke_w, &stroke_h);

  cairo_save (cr);
  cairo_set_line_width (cr, 1.0);
  cairo_set_source_rgba (cr, 0.0, 0.0, 0.0, 0.70);
  cairo_rectangle (cr, stroke_x - 1.0, stroke_y - 1.0, stroke_w + 2.0, stroke_h + 2.0);
  cairo_stroke (cr);
  cairo_set_source_rgba (cr, 1.0, 1.0, 1.0, 0.95);
  cairo_rectangle (cr, stroke_x, stroke_y, stroke_w, stroke_h);
  cairo_stroke (cr);
  cairo_restore (cr);

  if (handles->nw.visible)
    draw_handle (cr, handles->nw.x, handles->nw.y);
  if (handles->ne.visible)
    draw_handle (cr, handles->ne.x, handles->ne.y);
  if (handles->se.visible)
    draw_handle (cr, handles->se.x, handles->se.y);
  if (handles->sw.visible)
    draw_handle (cr, handles->sw.x, handles->sw.y);
  if (handles->show_n && handles->n.visible)
    draw_handle (cr, handles->n.x, handles->n.y);
  if (handles->show_s && handles->s.visible)
    draw_handle (cr, handles->s.x, handles->s.y);
  if (handles->show_e && handles->e.visible)
    draw_handle (cr, handles->e.x, handles->e.y);
  if (handles->show_w && handles->w.visible)
    draw_handle (cr, handles->w.x, handles->w.y);

  draw_dimensions_label (cr, label, selection, viewport_width, viewport_height);
}

static void
set_rgba (cairo_t *cr, const GdkRGBA *color, double alpha)
{
  cairo_set_source_rgba (cr, color->red, color->green, color->blue, alpha);
}

static bool
label_fits (PangoLayout *layout,
            const char *text,
            double center,
            double span,
            double *last_right)
{
  int text_width = 0;
  int text_height = 0;
  double left, right;

  pango_layout_set_text (layout, text, -1);
  pango_layout_get_pixel_size (layout, &text_width, &text_height);
  left = center - text_width * 0.5;
  right = center + text_width * 0.5;
  if (right < -2.0 || left > span + 2.0)
    return false;
  if (left < *last_right + 4.0)
    return false;

  *last_right = right;
  return true;
}

static void
draw_horizontal_contents (cairo_t *cr,
                          double width,
                          double height,
                          const EogCropFrame *frame,
                          int image_width,
                          int image_height,
                          bool has_selection,
                          const EogCropRect *selection,
                          bool pointer_valid,
                          double pointer_image_x,
                          const EogCropPalette *palette,
                          PangoLayout *layout)
{
  GdkRGBA outside;
  double scale;
  double image_x0, image_x1;
  int major, minor, value;
  double last_label_right = -1.0e9;

  outside_background (palette, &outside);
  cairo_set_source_rgba (cr, outside.red, outside.green, outside.blue, 1.0);
  cairo_rectangle (cr, 0.0, 0.0, width, height);
  cairo_fill (cr);

  image_x0 = frame->origin_x;
  image_x1 = frame->origin_x + frame->scaled_width;
  if (image_x1 > 0.0 && image_x0 < width && frame->scaled_width > 0.0) {
    double fill_x = image_x0 < 0.0 ? 0.0 : image_x0;
    double fill_w = (image_x1 > width ? width : image_x1) - fill_x;
    set_rgba (cr, &palette->background, 1.0);
    cairo_rectangle (cr, fill_x, 0.0, fill_w, height);
    cairo_fill (cr);
  }

  if (has_selection && image_width > 0 && frame->scaled_width > 0.0) {
    double start, end, marker;
    eog_crop_image_to_widget (frame, image_width, image_height, selection->x, 0.0, &start, &marker);
    eog_crop_image_to_widget (frame,
                              image_width,
                              image_height,
                              selection->x + selection->width,
                              0.0,
                              &end,
                              &marker);
    set_rgba (cr, &palette->accent, 0.35);
    cairo_rectangle (cr, start, 0.0, end - start, height);
    cairo_fill (cr);
    set_rgba (cr, &palette->accent, 0.95);
    cairo_rectangle (cr, floor (start), 0.0, 2.0, height);
    cairo_rectangle (cr, floor (end) - 1.0, 0.0, 2.0, height);
    cairo_fill (cr);
  }

  scale = image_width > 0 ? frame->scaled_width / (double) image_width : 0.0;
  major = eog_crop_major_step (scale);
  minor = eog_crop_minor_step (major, scale);
  set_rgba (cr, &palette->foreground, 0.55);
  cairo_set_line_width (cr, 1.0);
  if (minor > 0) {
    for (value = minor; value < image_width; value += minor) {
      double tick_x, unused;
      if (major > 0 && value % major == 0)
        continue;
      eog_crop_image_to_widget (frame, image_width, image_height, value, 0.0, &tick_x, &unused);
      if (tick_x < 0.0 || tick_x >= width)
        continue;
      cairo_move_to (cr, floor (tick_x) + 0.5, 1.0);
      cairo_line_to (cr, floor (tick_x) + 0.5, 5.0);
    }
    cairo_stroke (cr);
  }

  set_rgba (cr, &palette->foreground, 0.9);
  for (value = 0;; value += major) {
    double tick_x, unused;

    eog_crop_image_to_widget (frame, image_width, image_height, value, 0.0, &tick_x, &unused);
    if (tick_x >= -1.0 && tick_x <= width + 1.0) {
      cairo_move_to (cr, floor (tick_x) + 0.5, 1.0);
      cairo_line_to (cr, floor (tick_x) + 0.5, 8.0);
    }
    if (major < 1 || value >= image_width)
      break;
  }
  cairo_stroke (cr);

  if (layout != NULL) {
    set_rgba (cr, &palette->foreground, 0.9);
    for (value = 0;; value += major) {
      double tick_x, unused;
      char text[32];

      eog_crop_image_to_widget (frame, image_width, image_height, value, 0.0, &tick_x, &unused);
      if (tick_x > -20.0 && tick_x < width + 20.0) {
        g_snprintf (text, sizeof text, "%d", value);
        if (label_fits (layout, text, tick_x, width, &last_label_right)) {
          int text_width = 0;
          int text_height = 0;
          pango_layout_get_pixel_size (layout, &text_width, &text_height);
          cairo_move_to (cr, floor (tick_x - text_width * 0.5), height - text_height - 2.0);
          pango_cairo_show_layout (cr, layout);
        }
      }
      if (major < 1 || value >= image_width)
        break;
    }
  }

  if (pointer_valid && image_width > 0) {
    double pointer_x, unused;
    eog_crop_image_to_widget (frame, image_width, image_height, pointer_image_x, 0.0, &pointer_x, &unused);
    if (pointer_x >= 0.0 && pointer_x < width) {
      set_rgba (cr, &palette->foreground, 0.9);
      cairo_move_to (cr, floor (pointer_x) + 0.5, 0.0);
      cairo_line_to (cr, floor (pointer_x) + 0.5, height);
      cairo_stroke (cr);
    }
  }

  set_rgba (cr, &palette->foreground, 0.25);
  cairo_move_to (cr, 0.0, 0.5);
  cairo_line_to (cr, width, 0.5);
  cairo_stroke (cr);
}

static void
draw_vertical_contents (cairo_t *cr,
                        double width,
                        double height,
                        const EogCropFrame *frame,
                        int image_width,
                        int image_height,
                        bool has_selection,
                        const EogCropRect *selection,
                        bool pointer_valid,
                        double pointer_image_y,
                        const EogCropPalette *palette,
                        PangoLayout *layout)
{
  GdkRGBA outside;
  double scale;
  double image_y0, image_y1;
  int major, minor, value;
  double last_label_bottom = -1.0e9;

  outside_background (palette, &outside);
  cairo_set_source_rgba (cr, outside.red, outside.green, outside.blue, 1.0);
  cairo_rectangle (cr, 0.0, 0.0, width, height);
  cairo_fill (cr);

  image_y0 = frame->origin_y;
  image_y1 = frame->origin_y + frame->scaled_height;
  if (image_y1 > 0.0 && image_y0 < height && frame->scaled_height > 0.0) {
    double fill_y = image_y0 < 0.0 ? 0.0 : image_y0;
    double fill_h = (image_y1 > height ? height : image_y1) - fill_y;
    set_rgba (cr, &palette->background, 1.0);
    cairo_rectangle (cr, 0.0, fill_y, width, fill_h);
    cairo_fill (cr);
  }

  if (has_selection && image_height > 0 && frame->scaled_height > 0.0) {
    double start, end, marker;
    eog_crop_image_to_widget (frame, image_width, image_height, 0.0, selection->y, &marker, &start);
    eog_crop_image_to_widget (frame,
                              image_width,
                              image_height,
                              0.0,
                              selection->y + selection->height,
                              &marker,
                              &end);
    set_rgba (cr, &palette->accent, 0.35);
    cairo_rectangle (cr, 0.0, start, width, end - start);
    cairo_fill (cr);
    set_rgba (cr, &palette->accent, 0.95);
    cairo_rectangle (cr, 0.0, floor (start), width, 2.0);
    cairo_rectangle (cr, 0.0, floor (end) - 1.0, width, 2.0);
    cairo_fill (cr);
  }

  scale = image_height > 0 ? frame->scaled_height / (double) image_height : 0.0;
  major = eog_crop_major_step (scale);
  minor = eog_crop_minor_step (major, scale);
  set_rgba (cr, &palette->foreground, 0.55);
  cairo_set_line_width (cr, 1.0);
  if (minor > 0) {
    for (value = minor; value < image_height; value += minor) {
      double tick_y, unused;
      if (major > 0 && value % major == 0)
        continue;
      eog_crop_image_to_widget (frame, image_width, image_height, 0.0, value, &unused, &tick_y);
      if (tick_y < 0.0 || tick_y >= height)
        continue;
      cairo_move_to (cr, 1.0, floor (tick_y) + 0.5);
      cairo_line_to (cr, 5.0, floor (tick_y) + 0.5);
    }
    cairo_stroke (cr);
  }

  set_rgba (cr, &palette->foreground, 0.9);
  for (value = 0;; value += major) {
    double tick_y, unused;

    eog_crop_image_to_widget (frame, image_width, image_height, 0.0, value, &unused, &tick_y);
    if (tick_y >= -1.0 && tick_y <= height + 1.0) {
      cairo_move_to (cr, 1.0, floor (tick_y) + 0.5);
      cairo_line_to (cr, 8.0, floor (tick_y) + 0.5);
    }
    if (major < 1 || value >= image_height)
      break;
  }
  cairo_stroke (cr);

  if (layout != NULL) {
    set_rgba (cr, &palette->foreground, 0.9);
    for (value = 0;; value += major) {
      double tick_y, unused;
      char text[32];
      int text_width = 0;
      int text_height = 0;

      eog_crop_image_to_widget (frame, image_width, image_height, 0.0, value, &unused, &tick_y);
      if (tick_y > -20.0 && tick_y < height + 20.0) {
        g_snprintf (text, sizeof text, "%d", value);
        /* After a -90 degree rotation the text width runs along the ruler. */
        if (label_fits (layout, text, tick_y, height, &last_label_bottom)) {
          pango_layout_get_pixel_size (layout, &text_width, &text_height);
          cairo_save (cr);
          cairo_translate (cr, width - 2.0, floor (tick_y + text_width * 0.5));
          cairo_rotate (cr, -G_PI / 2.0);
          cairo_move_to (cr, 0.0, -text_height);
          pango_cairo_show_layout (cr, layout);
          cairo_restore (cr);
        }
      }
      if (major < 1 || value >= image_height)
        break;
    }
  }

  if (pointer_valid && image_height > 0) {
    double pointer_y, unused;
    eog_crop_image_to_widget (frame, image_width, image_height, 0.0, pointer_image_y, &unused, &pointer_y);
    if (pointer_y >= 0.0 && pointer_y < height) {
      set_rgba (cr, &palette->foreground, 0.9);
      cairo_move_to (cr, 0.0, floor (pointer_y) + 0.5);
      cairo_line_to (cr, width, floor (pointer_y) + 0.5);
      cairo_stroke (cr);
    }
  }

  set_rgba (cr, &palette->foreground, 0.25);
  cairo_move_to (cr, 0.5, 0.0);
  cairo_line_to (cr, 0.5, height);
  cairo_stroke (cr);
}

static void
paint_strip (cairo_t *cr, const EogCropRulerStrip *strip)
{
  cairo_save (cr);
  cairo_rectangle (cr, strip->x, strip->y, strip->width, strip->height);
  cairo_clip (cr);
  cairo_translate (cr, strip->x, strip->y);
}

void
eog_crop_render_rulers (cairo_t *cr,
                        const EogCropRulerStrip *horizontal,
                        const EogCropRulerStrip *vertical,
                        const EogCropRulerStrip *corner,
                        const EogCropFrame *frame,
                        int image_width,
                        int image_height,
                        bool has_selection,
                        const EogCropRect *selection,
                        bool pointer_valid,
                        double pointer_image_x,
                        double pointer_image_y,
                        const EogCropPalette *palette,
                        PangoLayout *layout)
{
  GdkRGBA outside;

  if (corner->width > 0.0 && corner->height > 0.0) {
    outside_background (palette, &outside);
    cairo_save (cr);
    cairo_rectangle (cr, corner->x, corner->y, corner->width, corner->height);
    cairo_set_source_rgba (cr, outside.red, outside.green, outside.blue, 1.0);
    cairo_fill (cr);
    set_rgba (cr, &palette->foreground, 0.25);
    cairo_set_line_width (cr, 1.0);
    cairo_move_to (cr, corner->x + 0.5, corner->y);
    cairo_line_to (cr, corner->x + 0.5, corner->y + corner->height);
    cairo_move_to (cr, corner->x, corner->y + 0.5);
    cairo_line_to (cr, corner->x + corner->width, corner->y + 0.5);
    cairo_stroke (cr);
    cairo_restore (cr);
  }

  if (horizontal->width > 1.0 && horizontal->height > 1.0) {
    paint_strip (cr, horizontal);
    draw_horizontal_contents (cr,
                              horizontal->width,
                              horizontal->height,
                              frame,
                              image_width,
                              image_height,
                              has_selection,
                              selection,
                              pointer_valid,
                              pointer_image_x,
                              palette,
                              layout);
    cairo_restore (cr);
  }

  if (vertical->width > 1.0 && vertical->height > 1.0) {
    paint_strip (cr, vertical);
    draw_vertical_contents (cr,
                            vertical->width,
                            vertical->height,
                            frame,
                            image_width,
                            image_height,
                            has_selection,
                            selection,
                            pointer_valid,
                            pointer_image_y,
                            palette,
                            layout);
    cairo_restore (cr);
  }
}
