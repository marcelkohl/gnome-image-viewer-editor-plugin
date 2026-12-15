/*
 * Editable text boxes in original-image pixels. Content and font family are
 * owned heap strings. Layout uses Pango with absolute font sizes in image
 * pixels so zoom only scales presentation.
 *
 * Ownership:
 * - init/copy allocate content and font_family; clear/unref free them.
 * - init must not read prior pointers (destination may be uninitialized).
 * - Callers zero or clear before init; use assign to replace an owned text.
 * - Sheet history uses item_ref/item_unref to deep-copy string fields.
 * - find_text returns a non-owning view; do not clear it.
 */

#pragma once

#include "eog-editor-rect.h"

#include <cairo.h>
#include <pango/pangocairo.h>
#include <stdbool.h>

#define EOG_EDITOR_TEXT_FONT_DEFAULT "Sans"
#define EOG_EDITOR_TEXT_SIZE_DEFAULT 32
#define EOG_EDITOR_TEXT_SIZE_MIN 1
#define EOG_EDITOR_TEXT_SIZE_MAX 512
#define EOG_EDITOR_TEXT_COLOR_DEFAULT 0x000000u
#define EOG_EDITOR_TEXT_OUTLINE_COLOR_DEFAULT 0xFFFFFFu
#define EOG_EDITOR_TEXT_BACKGROUND_COLOR_DEFAULT 0xFDD835u
#define EOG_EDITOR_TEXT_OUTLINE_WIDTH_DEFAULT 2
#define EOG_EDITOR_TEXT_OUTLINE_WIDTH_MAX 32
/* Text backgrounds are exact rectangles. Unused padding/radius fields may
 * remain in the struct for compatibility and are always treated as zero. */
#define EOG_EDITOR_TEXT_PADDING_DEFAULT 0
#define EOG_EDITOR_TEXT_PADDING_MAX 0
#define EOG_EDITOR_TEXT_RADIUS_DEFAULT 0
#define EOG_EDITOR_TEXT_RADIUS_MAX 0

typedef enum {
  EOG_EDITOR_TEXT_ALIGN_LEFT = 0,
  EOG_EDITOR_TEXT_ALIGN_CENTER,
  EOG_EDITOR_TEXT_ALIGN_RIGHT
} EogEditorTextAlign;

typedef struct {
  unsigned id;
  double x;
  double y;
  double width;
  double height;
  char *content;
  char *font_family;
  int font_size;
  bool bold;
  bool italic;
  bool underline;
  int align;
  unsigned color;
  bool outline_enabled;
  int outline_width;
  unsigned outline_color;
  bool background_enabled;
  unsigned background_color;
  int padding;
  int radius;
} EogEditorText;

void eog_editor_text_defaults (EogEditorText *text);
void eog_editor_text_init (EogEditorText *text,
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
                          unsigned color);
void eog_editor_text_clear (EogEditorText *text);
void eog_editor_text_copy (EogEditorText *destination, const EogEditorText *source);
void eog_editor_text_assign (EogEditorText *destination, const EogEditorText *source);

bool eog_editor_text_set_content (EogEditorText *text, const char *content);
bool eog_editor_text_set_font_family (EogEditorText *text, const char *font_family);

bool eog_editor_text_is_drawable (const EogEditorText *text);
bool eog_editor_text_content_meaningful (const char *content);
bool eog_editor_text_equal (const EogEditorText *first, const EogEditorText *second);

void eog_editor_text_from_corners (double x1,
                                  double y1,
                                  double x2,
                                  double y2,
                                  double *x,
                                  double *y,
                                  double *width,
                                  double *height);

void eog_editor_text_translate (EogEditorText *text,
                               double dx,
                               double dy,
                               double image_width,
                               double image_height);

void eog_editor_text_resize (const EogEditorText *origin,
                            EogEditorRectHit handle,
                            double dx,
                            double dy,
                            bool proportional,
                            double image_width,
                            double image_height,
                            EogEditorText *result);

bool eog_editor_text_contains (const EogEditorText *text,
                              double image_x,
                              double image_y,
                              double tolerance);

void eog_editor_text_layout_box (const EogEditorText *text,
                                double *x,
                                double *y,
                                double *width,
                                double *height);

/* Always zero: Text no longer supports configurable padding. */
int eog_editor_text_effective_padding (const EogEditorText *text);
/* Always zero: Text backgrounds are square rectangles. */
int eog_editor_text_effective_radius (const EogEditorText *text);

/* Creates a layout in image-pixel units. Caller owns the returned layout. */
PangoLayout *eog_editor_text_create_layout (PangoContext *context,
                                           const EogEditorText *text);

/* Height of laid-out text in image pixels for the current wrap width. */
double eog_editor_text_layout_height (PangoContext *context, const EogEditorText *text);

/* Fixed-geometry model: never mutates width/height. Always returns false. */
bool eog_editor_text_fit_height (EogEditorText *text,
                                PangoContext *context,
                                double image_height);

bool eog_editor_text_overflows (PangoContext *context, const EogEditorText *text);

void eog_editor_text_paint (cairo_t *cr,
                           const EogEditorText *text,
                           double offset_x,
                           double offset_y);

/* Background and glyph outline only — used under a transparent GtkTextView. */
void eog_editor_text_paint_chrome (cairo_t *cr,
                                  const EogEditorText *text,
                                  double offset_x,
                                  double offset_y);

/* Subtle bottom-right overflow marker for on-screen editing only. */
void eog_editor_text_paint_overflow (cairo_t *cr,
                                    const EogEditorText *text,
                                    double offset_x,
                                    double offset_y);

/* Two-tone dashed creation guide in the caller's coordinate space.
 * Stroke width is independent of image zoom when drawn in widget pixels. */
void eog_editor_text_paint_creation_guide (cairo_t *cr,
                                          double x,
                                          double y,
                                          double width,
                                          double height);

/* Count non-transparent outline pixels for creation-guide regression tests. */
int eog_editor_text_creation_guide_visible_pixels (int width, int height);

int eog_editor_text_align_from_text (const char *text);
const char *eog_editor_text_align_text (int align);
const char *eog_editor_text_resolve_family (const char *requested);
