/*
 * Annotations and the shared undo stack. Crop bounds stay in EogCropEdit.
 * Line coordinates are original-image pixels.
 */

#pragma once

#include "eog-crop-edit.h"
#include "eog-editor-ellipse.h"
#include "eog-editor-line.h"
#include "eog-editor-pencil.h"
#include "eog-editor-rect.h"
#include "eog-editor-text.h"

#include <stdbool.h>

typedef enum {
  EOG_EDITOR_ITEM_LINE = 1,
  EOG_EDITOR_ITEM_RECT = 2,
  EOG_EDITOR_ITEM_ELLIPSE = 3,
  EOG_EDITOR_ITEM_PENCIL = 4,
  EOG_EDITOR_ITEM_TEXT = 5
} EogEditorItemKind;

/* One annotation in visual stacking order. Earlier items are underneath. */
typedef struct {
  EogEditorItemKind kind;
  EogEditorLine line;
  EogEditorRect rect;
  EogEditorEllipse ellipse;
  EogEditorPencil pencil;
  EogEditorText text;
} EogEditorItem;

typedef struct EogEditorSheet EogEditorSheet;

EogEditorSheet *eog_editor_sheet_new (void);
void eog_editor_sheet_free (EogEditorSheet *sheet);

void eog_editor_sheet_reset (EogEditorSheet *sheet);

bool eog_editor_sheet_apply_crop (EogEditorSheet *sheet,
                                 EogCropEdit *edit,
                                 const EogCropRect *local);
bool eog_editor_sheet_add_line (EogEditorSheet *sheet,
                               EogCropEdit *edit,
                               double x1,
                               double y1,
                               double x2,
                               double y2,
                               unsigned rgb,
                               int stroke,
                               unsigned *id);
bool eog_editor_sheet_delete_line (EogEditorSheet *sheet, EogCropEdit *edit, unsigned id);

/* Updates the stored line immediately. record writes one history entry. */
bool eog_editor_sheet_set_line (EogEditorSheet *sheet,
                               EogCropEdit *edit,
                               const EogEditorLine *line,
                               bool record);
bool eog_editor_sheet_record_line (EogEditorSheet *sheet,
                                  EogCropEdit *edit,
                                  const EogEditorLine *before);

bool eog_editor_sheet_can_undo (const EogEditorSheet *sheet);
bool eog_editor_sheet_can_redo (const EogEditorSheet *sheet);
bool eog_editor_sheet_undo (EogEditorSheet *sheet, EogCropEdit *edit);
bool eog_editor_sheet_redo (EogEditorSheet *sheet, EogCropEdit *edit);

const EogEditorLine *eog_editor_sheet_lines (const EogEditorSheet *sheet, int *count);
const EogEditorItem *eog_editor_sheet_items (const EogEditorSheet *sheet, int *count);
bool eog_editor_sheet_find (const EogEditorSheet *sheet, unsigned id, EogEditorLine *line);
bool eog_editor_sheet_has_annotations (const EogEditorSheet *sheet);

bool eog_editor_sheet_add_rect (EogEditorSheet *sheet,
                               EogCropEdit *edit,
                               const EogEditorRect *rect,
                               unsigned *id);
bool eog_editor_sheet_delete_rect (EogEditorSheet *sheet, EogCropEdit *edit, unsigned id);
bool eog_editor_sheet_set_rect (EogEditorSheet *sheet,
                               EogCropEdit *edit,
                               const EogEditorRect *rect,
                               bool record);
bool eog_editor_sheet_record_rect (EogEditorSheet *sheet,
                                  EogCropEdit *edit,
                                  const EogEditorRect *before);
bool eog_editor_sheet_find_rect (const EogEditorSheet *sheet, unsigned id, EogEditorRect *rect);

bool eog_editor_sheet_add_ellipse (EogEditorSheet *sheet,
                                  EogCropEdit *edit,
                                  const EogEditorEllipse *ellipse,
                                  unsigned *id);
bool eog_editor_sheet_delete_ellipse (EogEditorSheet *sheet, EogCropEdit *edit, unsigned id);
bool eog_editor_sheet_set_ellipse (EogEditorSheet *sheet,
                                  EogCropEdit *edit,
                                  const EogEditorEllipse *ellipse,
                                  bool record);
bool eog_editor_sheet_record_ellipse (EogEditorSheet *sheet,
                                     EogCropEdit *edit,
                                     const EogEditorEllipse *before);
bool eog_editor_sheet_find_ellipse (const EogEditorSheet *sheet, unsigned id, EogEditorEllipse *ellipse);

bool eog_editor_sheet_add_pencil (EogEditorSheet *sheet,
                                 EogCropEdit *edit,
                                 const EogEditorPencil *pencil,
                                 unsigned *id);
bool eog_editor_sheet_delete_pencil (EogEditorSheet *sheet, EogCropEdit *edit, unsigned id);
bool eog_editor_sheet_set_pencil (EogEditorSheet *sheet,
                                 EogCropEdit *edit,
                                 const EogEditorPencil *pencil,
                                 bool record);
bool eog_editor_sheet_record_pencil (EogEditorSheet *sheet,
                                    EogCropEdit *edit,
                                    const EogEditorPencil *before);
bool eog_editor_sheet_find_pencil (const EogEditorSheet *sheet, unsigned id, EogEditorPencil *pencil);

bool eog_editor_sheet_add_text (EogEditorSheet *sheet,
                               EogCropEdit *edit,
                               const EogEditorText *text,
                               unsigned *id);
bool eog_editor_sheet_delete_text (EogEditorSheet *sheet, EogCropEdit *edit, unsigned id);
bool eog_editor_sheet_set_text (EogEditorSheet *sheet,
                               EogCropEdit *edit,
                               const EogEditorText *text,
                               bool record);
bool eog_editor_sheet_record_text (EogEditorSheet *sheet,
                                  EogCropEdit *edit,
                                  const EogEditorText *before);
bool eog_editor_sheet_find_text (const EogEditorSheet *sheet, unsigned id, EogEditorText *text);

void eog_editor_sheet_mark_saved (EogEditorSheet *sheet);
bool eog_editor_sheet_annotations_dirty (const EogEditorSheet *sheet);
