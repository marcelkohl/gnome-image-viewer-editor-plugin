/*
 * Cairo drawing for the crop overlay and the two pixel rulers.
 * Rulers are 24 logical pixels thick and are painted in a margin outside
 * the image viewport so they do not cover image pixels.
 */

#pragma once

#include "eog-crop-coords.h"

#include <gtk/gtk.h>

#define EOG_CROP_RULER_THICKNESS 24

typedef struct {
  GdkRGBA background;
  GdkRGBA foreground;
  GdkRGBA accent;
} EogCropPalette;

typedef struct {
  double x;
  double y;
  double width;
  double height;
} EogCropRulerStrip;

void eog_crop_palette_from_style (GtkStyleContext *context, EogCropPalette *palette);

/* Opaque presentation of the current working image. The backdrop covers the
 * whole viewport so pixels outside the crop stay hidden. Scaling is visual. */
void eog_crop_render_working_image (cairo_t *cr,
                                   GdkPixbuf *pixbuf,
                                   const EogCropFrame *frame,
                                   double viewport_width,
                                   double viewport_height,
                                   const GdkRGBA *backdrop,
                                   gboolean checkerboard,
                                   const GdkRGBA *matte);

void eog_crop_render_notice (cairo_t *cr,
                            PangoLayout *layout,
                            double viewport_width,
                            double viewport_height);

void eog_crop_render_selection (cairo_t *cr,
                               const EogCropFrame *frame,
                               const EogCropBox *selection,
                               const EogCropHandles *handles,
                               PangoLayout *label,
                               double viewport_width,
                               double viewport_height);

void eog_crop_render_rulers (cairo_t *cr,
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
                            PangoLayout *layout);
