/*
 * Cairo drawing for the Line toolbar icon. The GTK button only shows the
 * widget passed to gtk_button_set_image, so this paints the diagonal and
 * the color strip on one surface.
 */

#pragma once

#include <cairo.h>
#include <stdbool.h>

typedef struct {
  double red;
  double green;
  double blue;
  double alpha;
} EogEditorIconColor;

typedef struct {
  double x1;
  double y1;
  double x2;
  double y2;
  double strip_x;
  double strip_y;
  double strip_width;
  double strip_height;
} EogEditorLineIconGeometry;

/* Geometry of the 20 by 22 logical icon, in the surface's local pixels. */
void eog_editor_line_icon_geometry (int width, int height, EogEditorLineIconGeometry *geometry);

/* Makes the foreground opaque and readable on the background. Returns false
 * when the supplied foreground was transparent or too close to the background. */
bool eog_editor_icon_foreground (EogEditorIconColor *color, const EogEditorIconColor *background);

void eog_editor_line_icon_paint (cairo_t *cr,
                                 int width,
                                 int height,
                                 const EogEditorIconColor *foreground,
                                 unsigned drawing_rgb);

/* Outlined rectangle plus the same color strip used by the Line icon. */
void eog_editor_rect_icon_paint (cairo_t *cr,
                                 int width,
                                 int height,
                                 const EogEditorIconColor *foreground,
                                 unsigned drawing_rgb);

/* Outlined circle plus the same color strip used by the Line icon. */
void eog_editor_ellipse_icon_paint (cairo_t *cr,
                                    int width,
                                    int height,
                                    const EogEditorIconColor *foreground,
                                    unsigned drawing_rgb);

/* Pencil glyph plus the same color strip used by the Line icon. */
void eog_editor_pencil_icon_paint (cairo_t *cr,
                                   int width,
                                   int height,
                                   const EogEditorIconColor *foreground,
                                   unsigned drawing_rgb);

/* Capital T glyph plus the same color strip used by the Line icon. */
void eog_editor_text_icon_paint (cairo_t *cr,
                                 int width,
                                 int height,
                                 const EogEditorIconColor *foreground,
                                 unsigned drawing_rgb);

/* Circular None swatch with a red diagonal X. Reusable by future tools. */
void eog_editor_none_swatch_paint (cairo_t *cr,
                                   int width,
                                   int height,
                                   bool selected);

/* Compact alignment glyphs for Text toolbar buttons. */
void eog_editor_align_icon_paint (cairo_t *cr,
                                  int width,
                                  int height,
                                  int align,
                                  const EogEditorIconColor *foreground,
                                  bool selected);

/* Droplet silhouette for the shared color Eyedropper button. */
void eog_editor_eyedropper_icon_paint (cairo_t *cr,
                                       int width,
                                       int height,
                                       bool selected);

void eog_editor_eyedropper_icon_paint_colored (cairo_t *cr,
                                               int width,
                                               int height,
                                               const EogEditorIconColor *ink,
                                               bool selected);
