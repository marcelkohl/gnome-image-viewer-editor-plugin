#include "eog-editor-sheet.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
  EOG_EDITOR_OP_CROP = 1,
  EOG_EDITOR_OP_CREATE,
  EOG_EDITOR_OP_MOVE,
  EOG_EDITOR_OP_RESIZE,
  EOG_EDITOR_OP_STYLE,
  EOG_EDITOR_OP_DELETE
} EogEditorOpKind;

typedef struct {
  EogEditorOpKind kind;
  EogCropRect crop_before;
  EogCropRect crop_after;
  EogEditorItem before;
  EogEditorItem after;
  int index;
} EogEditorOp;

struct EogEditorSheet {
  EogEditorItem *items;
  int count;
  int capacity;
  EogEditorLine *line_view;
  unsigned next_id;
  EogEditorOp *undo;
  int undo_count;
  int undo_capacity;
  EogEditorOp *redo;
  int redo_count;
  int redo_capacity;
  EogEditorItem *saved;
  int saved_count;
  bool saved_known;
};

static bool
same_value (double first, double second)
{
  return fabs (first - second) < 0.001;
}

static bool
same_line (const EogEditorLine *first, const EogEditorLine *second)
{
  return first->id == second->id &&
         same_value (first->x1, second->x1) &&
         same_value (first->y1, second->y1) &&
         same_value (first->x2, second->x2) &&
         same_value (first->y2, second->y2) &&
         first->rgb == second->rgb &&
         first->stroke == second->stroke;
}

static bool
same_rect (const EogEditorRect *first, const EogEditorRect *second)
{
  return first->id == second->id &&
         same_value (first->x, second->x) &&
         same_value (first->y, second->y) &&
         same_value (first->width, second->width) &&
         same_value (first->height, second->height) &&
         first->border_rgb == second->border_rgb &&
         first->fill_rgb == second->fill_rgb &&
         first->stroke == second->stroke &&
         first->mode == second->mode &&
         same_value (first->radius, second->radius);
}

static bool
same_ellipse (const EogEditorEllipse *first, const EogEditorEllipse *second)
{
  return first->id == second->id &&
         same_value (first->x, second->x) &&
         same_value (first->y, second->y) &&
         same_value (first->width, second->width) &&
         same_value (first->height, second->height) &&
         first->border_rgb == second->border_rgb &&
         first->fill_rgb == second->fill_rgb &&
         first->stroke == second->stroke &&
         first->mode == second->mode;
}

static bool
same_pencil (const EogEditorPencil *first, const EogEditorPencil *second)
{
  return first->id == second->id &&
         same_value (first->origin_x, second->origin_x) &&
         same_value (first->origin_y, second->origin_y) &&
         same_value (first->scale_x, second->scale_x) &&
         same_value (first->scale_y, second->scale_y) &&
         same_value (first->sample_min_x, second->sample_min_x) &&
         same_value (first->sample_min_y, second->sample_min_y) &&
         same_value (first->sample_max_x, second->sample_max_x) &&
         same_value (first->sample_max_y, second->sample_max_y) &&
         first->rgb == second->rgb &&
         first->stroke == second->stroke &&
         first->smoothing == second->smoothing &&
         (first->points == second->points ||
          eog_editor_pencil_points_equal (first->points, second->points));
}

static bool
same_item (const EogEditorItem *first, const EogEditorItem *second)
{
  if (first->kind != second->kind)
    return false;
  if (first->kind == EOG_EDITOR_ITEM_RECT)
    return same_rect (&first->rect, &second->rect);
  if (first->kind == EOG_EDITOR_ITEM_ELLIPSE)
    return same_ellipse (&first->ellipse, &second->ellipse);
  if (first->kind == EOG_EDITOR_ITEM_PENCIL)
    return same_pencil (&first->pencil, &second->pencil);
  if (first->kind == EOG_EDITOR_ITEM_TEXT)
    return eog_editor_text_equal (&first->text, &second->text);
  return same_line (&first->line, &second->line);
}

static unsigned
item_id (const EogEditorItem *item)
{
  if (item->kind == EOG_EDITOR_ITEM_RECT)
    return item->rect.id;
  if (item->kind == EOG_EDITOR_ITEM_ELLIPSE)
    return item->ellipse.id;
  if (item->kind == EOG_EDITOR_ITEM_PENCIL)
    return item->pencil.id;
  if (item->kind == EOG_EDITOR_ITEM_TEXT)
    return item->text.id;
  return item->line.id;
}

static void
item_ref (EogEditorItem *item)
{
  if (item == NULL)
    return;
  if (item->kind == EOG_EDITOR_ITEM_PENCIL) {
    eog_editor_pencil_points_ref (item->pencil.points);
    return;
  }
  if (item->kind == EOG_EDITOR_ITEM_TEXT) {
    char *content = item->text.content != NULL ? strdup (item->text.content) : strdup ("");
    char *family = item->text.font_family != NULL ? strdup (item->text.font_family)
                                                  : strdup (EOG_EDITOR_TEXT_FONT_DEFAULT);
    item->text.content = content;
    item->text.font_family = family;
  }
}

static void
item_unref (EogEditorItem *item)
{
  if (item == NULL)
    return;
  if (item->kind == EOG_EDITOR_ITEM_PENCIL) {
    eog_editor_pencil_points_unref (item->pencil.points);
    return;
  }
  if (item->kind == EOG_EDITOR_ITEM_TEXT) {
    free (item->text.content);
    free (item->text.font_family);
    item->text.content = NULL;
    item->text.font_family = NULL;
  }
}

static void
op_ref (EogEditorOp *op)
{
  if (op == NULL)
    return;
  item_ref (&op->before);
  item_ref (&op->after);
}

static void
op_unref (EogEditorOp *op)
{
  if (op == NULL)
    return;
  item_unref (&op->before);
  item_unref (&op->after);
}

static void
clear_ops (EogEditorOp **ops, int *count, int *capacity)
{
  int index;

  if (*ops != NULL) {
    for (index = 0; index < *count; index++)
      op_unref (&(*ops)[index]);
  }
  free (*ops);
  *ops = NULL;
  *count = 0;
  *capacity = 0;
}

EogEditorSheet *
eog_editor_sheet_new (void)
{
  EogEditorSheet *sheet = calloc (1, sizeof (EogEditorSheet));

  if (sheet != NULL)
    sheet->next_id = 1;
  return sheet;
}

void
eog_editor_sheet_free (EogEditorSheet *sheet)
{
  if (sheet == NULL)
    return;
  eog_editor_sheet_reset (sheet);
  free (sheet);
}

void
eog_editor_sheet_reset (EogEditorSheet *sheet)
{
  int index;

  if (sheet == NULL)
    return;
  for (index = 0; index < sheet->count; index++)
    item_unref (&sheet->items[index]);
  for (index = 0; index < sheet->saved_count; index++)
    item_unref (&sheet->saved[index]);
  free (sheet->items);
  free (sheet->line_view);
  free (sheet->saved);
  clear_ops (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity);
  clear_ops (&sheet->redo, &sheet->redo_count, &sheet->redo_capacity);
  sheet->items = NULL;
  sheet->line_view = NULL;
  sheet->saved = NULL;
  sheet->count = 0;
  sheet->capacity = 0;
  sheet->saved_count = 0;
  sheet->saved_known = false;
  sheet->next_id = 1;
}

static bool
store_op (EogEditorOp **ops, int *count, int *capacity, const EogEditorOp *op, bool retain)
{
  EogEditorOp stored;

  if (*count == *capacity) {
    int next = *capacity < 1 ? 8 : *capacity * 2;
    EogEditorOp *grown = realloc (*ops, (size_t) next * sizeof (EogEditorOp));
    if (grown == NULL)
      return false;
    *ops = grown;
    *capacity = next;
  }
  stored = *op;
  if (retain)
    op_ref (&stored);
  (*ops)[*count] = stored;
  (*count)++;
  return true;
}

static bool
push_op (EogEditorOp **ops, int *count, int *capacity, const EogEditorOp *op)
{
  return store_op (ops, count, capacity, op, true);
}

static void
drop_redo (EogEditorSheet *sheet, EogCropEdit *edit)
{
  int index;

  for (index = 0; index < sheet->redo_count; index++)
    op_unref (&sheet->redo[index]);
  sheet->redo_count = 0;
  if (edit != NULL)
    eog_crop_edit_discard_redo (edit);
}

static int
index_of_kind (const EogEditorSheet *sheet, unsigned id, EogEditorItemKind kind)
{
  int index;

  for (index = 0; index < sheet->count; index++) {
    if (sheet->items[index].kind == kind && item_id (&sheet->items[index]) == id)
      return index;
  }
  return -1;
}

static bool
insert_item (EogEditorSheet *sheet, int index, const EogEditorItem *item)
{
  EogEditorItem *grown;
  int slot = index;

  if (sheet->count == sheet->capacity) {
    int next = sheet->capacity < 1 ? 4 : sheet->capacity * 2;
    grown = realloc (sheet->items, (size_t) next * sizeof (EogEditorItem));
    if (grown == NULL)
      return false;
    sheet->items = grown;
    sheet->capacity = next;
  }
  if (slot < 0 || slot > sheet->count)
    slot = sheet->count;
  memmove (&sheet->items[slot + 1],
           &sheet->items[slot],
           (size_t) (sheet->count - slot) * sizeof (EogEditorItem));
  sheet->items[slot] = *item;
  item_ref (&sheet->items[slot]);
  sheet->count++;
  return true;
}

static void
remove_at (EogEditorSheet *sheet, int index)
{
  if (index < 0 || index >= sheet->count)
    return;
  item_unref (&sheet->items[index]);
  memmove (&sheet->items[index],
           &sheet->items[index + 1],
           (size_t) (sheet->count - index - 1) * sizeof (EogEditorItem));
  sheet->count--;
}

bool
eog_editor_sheet_apply_crop (EogEditorSheet *sheet,
                             EogCropEdit *edit,
                             const EogCropRect *local)
{
  EogEditorOp op;

  if (sheet == NULL || edit == NULL || local == NULL)
    return false;
  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_CROP;
  op.crop_before = eog_crop_edit_working (edit);
  if (!eog_crop_edit_apply (edit, local))
    return false;
  op.crop_after = eog_crop_edit_working (edit);
  {
    int index;
    for (index = 0; index < sheet->redo_count; index++)
      op_unref (&sheet->redo[index]);
  }
  sheet->redo_count = 0;
  return push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
}

bool
eog_editor_sheet_add_line (EogEditorSheet *sheet,
                           EogCropEdit *edit,
                           double x1,
                           double y1,
                           double x2,
                           double y2,
                           unsigned rgb,
                           int stroke,
                           unsigned *id)
{
  EogEditorItem item;
  EogEditorOp op;

  if (sheet == NULL || !eog_editor_line_is_drawable (x1, y1, x2, y2) || stroke < 1)
    return false;

  memset (&item, 0, sizeof item);
  item.kind = EOG_EDITOR_ITEM_LINE;
  item.line.id = sheet->next_id++;
  item.line.x1 = x1;
  item.line.y1 = y1;
  item.line.x2 = x2;
  item.line.y2 = y2;
  item.line.rgb = rgb;
  item.line.stroke = stroke;
  if (!insert_item (sheet, sheet->count, &item))
    return false;

  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_CREATE;
  op.after = item;
  op.index = sheet->count - 1;
  drop_redo (sheet, edit);
  if (!push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op))
    return false;
  if (id != NULL)
    *id = item.line.id;
  return true;
}

bool
eog_editor_sheet_delete_line (EogEditorSheet *sheet, EogCropEdit *edit, unsigned id)
{
  int index;
  EogEditorOp op;

  if (sheet == NULL)
    return false;
  index = index_of_kind (sheet, id, EOG_EDITOR_ITEM_LINE);
  if (index < 0)
    return false;

  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_DELETE;
  op.before = sheet->items[index];
  op.index = index;
  remove_at (sheet, index);
  drop_redo (sheet, edit);
  return push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
}

static EogEditorOpKind
line_change_kind (const EogEditorLine *previous, const EogEditorLine *line)
{
  bool geometry = !same_value (previous->x1, line->x1) ||
                  !same_value (previous->y1, line->y1) ||
                  !same_value (previous->x2, line->x2) ||
                  !same_value (previous->y2, line->y2);
  bool style = previous->rgb != line->rgb || previous->stroke != line->stroke;
  bool moved = geometry &&
               same_value (line->x1 - previous->x1, line->x2 - previous->x2) &&
               same_value (line->y1 - previous->y1, line->y2 - previous->y2);

  if (style && !geometry)
    return EOG_EDITOR_OP_STYLE;
  if (moved)
    return EOG_EDITOR_OP_MOVE;
  return EOG_EDITOR_OP_RESIZE;
}

static EogEditorOpKind
rect_change_kind (const EogEditorRect *previous, const EogEditorRect *rect)
{
  bool geometry = !same_value (previous->x, rect->x) ||
                  !same_value (previous->y, rect->y) ||
                  !same_value (previous->width, rect->width) ||
                  !same_value (previous->height, rect->height);
  bool style = previous->border_rgb != rect->border_rgb ||
               previous->fill_rgb != rect->fill_rgb ||
               previous->stroke != rect->stroke ||
               previous->mode != rect->mode ||
               !same_value (previous->radius, rect->radius);
  bool moved = geometry &&
               same_value (previous->width, rect->width) &&
               same_value (previous->height, rect->height);

  if (style && !geometry)
    return EOG_EDITOR_OP_STYLE;
  if (moved)
    return EOG_EDITOR_OP_MOVE;
  return EOG_EDITOR_OP_RESIZE;
}

bool
eog_editor_sheet_set_line (EogEditorSheet *sheet,
                           EogCropEdit *edit,
                           const EogEditorLine *line,
                           bool record)
{
  int index;
  EogEditorItem previous;
  EogEditorOp op;

  if (sheet == NULL || line == NULL)
    return false;
  index = index_of_kind (sheet, line->id, EOG_EDITOR_ITEM_LINE);
  if (index < 0)
    return false;
  previous = sheet->items[index];
  if (same_line (&previous.line, line))
    return false;
  sheet->items[index].line = *line;
  if (!record)
    return true;

  memset (&op, 0, sizeof op);
  op.kind = line_change_kind (&previous.line, line);
  op.before = previous;
  op.after = sheet->items[index];
  op.index = index;
  drop_redo (sheet, edit);
  return push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
}

bool
eog_editor_sheet_record_line (EogEditorSheet *sheet,
                              EogCropEdit *edit,
                              const EogEditorLine *before)
{
  EogEditorLine current;
  EogEditorItem before_item;
  EogEditorOp op;
  int index;

  if (sheet == NULL || before == NULL || !eog_editor_sheet_find (sheet, before->id, &current))
    return false;
  if (same_line (before, &current))
    return false;
  index = index_of_kind (sheet, before->id, EOG_EDITOR_ITEM_LINE);
  memset (&before_item, 0, sizeof before_item);
  before_item.kind = EOG_EDITOR_ITEM_LINE;
  before_item.line = *before;
  memset (&op, 0, sizeof op);
  op.kind = line_change_kind (before, &current);
  op.before = before_item;
  op.after = sheet->items[index];
  op.index = index;
  drop_redo (sheet, edit);
  return push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
}

bool
eog_editor_sheet_add_rect (EogEditorSheet *sheet,
                           EogCropEdit *edit,
                           const EogEditorRect *rect,
                           unsigned *id)
{
  EogEditorItem item;
  EogEditorOp op;

  if (sheet == NULL || rect == NULL ||
      !eog_editor_rect_is_drawable (rect->width, rect->height) ||
      rect->stroke < 1)
    return false;

  memset (&item, 0, sizeof item);
  item.kind = EOG_EDITOR_ITEM_RECT;
  item.rect = *rect;
  item.rect.id = sheet->next_id++;
  if (item.rect.radius < 0.0)
    item.rect.radius = 0.0;
  if (!insert_item (sheet, sheet->count, &item))
    return false;

  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_CREATE;
  op.after = item;
  op.index = sheet->count - 1;
  drop_redo (sheet, edit);
  if (!push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op))
    return false;
  if (id != NULL)
    *id = item.rect.id;
  return true;
}

bool
eog_editor_sheet_delete_rect (EogEditorSheet *sheet, EogCropEdit *edit, unsigned id)
{
  int index;
  EogEditorOp op;

  if (sheet == NULL)
    return false;
  index = index_of_kind (sheet, id, EOG_EDITOR_ITEM_RECT);
  if (index < 0)
    return false;

  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_DELETE;
  op.before = sheet->items[index];
  op.index = index;
  remove_at (sheet, index);
  drop_redo (sheet, edit);
  return push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
}

bool
eog_editor_sheet_set_rect (EogEditorSheet *sheet,
                           EogCropEdit *edit,
                           const EogEditorRect *rect,
                           bool record)
{
  int index;
  EogEditorItem previous;
  EogEditorOp op;

  if (sheet == NULL || rect == NULL)
    return false;
  index = index_of_kind (sheet, rect->id, EOG_EDITOR_ITEM_RECT);
  if (index < 0)
    return false;
  previous = sheet->items[index];
  if (same_rect (&previous.rect, rect))
    return false;
  sheet->items[index].rect = *rect;
  if (!record)
    return true;

  memset (&op, 0, sizeof op);
  op.kind = rect_change_kind (&previous.rect, rect);
  op.before = previous;
  op.after = sheet->items[index];
  op.index = index;
  drop_redo (sheet, edit);
  return push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
}

bool
eog_editor_sheet_record_rect (EogEditorSheet *sheet,
                              EogCropEdit *edit,
                              const EogEditorRect *before)
{
  EogEditorRect current;
  EogEditorItem before_item;
  EogEditorOp op;
  int index;

  if (sheet == NULL || before == NULL || !eog_editor_sheet_find_rect (sheet, before->id, &current))
    return false;
  if (same_rect (before, &current))
    return false;
  index = index_of_kind (sheet, before->id, EOG_EDITOR_ITEM_RECT);
  memset (&before_item, 0, sizeof before_item);
  before_item.kind = EOG_EDITOR_ITEM_RECT;
  before_item.rect = *before;
  memset (&op, 0, sizeof op);
  op.kind = rect_change_kind (before, &current);
  op.before = before_item;
  op.after = sheet->items[index];
  op.index = index;
  drop_redo (sheet, edit);
  return push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
}

bool
eog_editor_sheet_can_undo (const EogEditorSheet *sheet)
{
  return sheet != NULL && sheet->undo_count > 0;
}

bool
eog_editor_sheet_can_redo (const EogEditorSheet *sheet)
{
  return sheet != NULL && sheet->redo_count > 0;
}

static bool
apply_item (EogEditorSheet *sheet, const EogEditorItem *item)
{
  if (item->kind == EOG_EDITOR_ITEM_RECT)
    return eog_editor_sheet_set_rect (sheet, NULL, &item->rect, false);
  if (item->kind == EOG_EDITOR_ITEM_ELLIPSE)
    return eog_editor_sheet_set_ellipse (sheet, NULL, &item->ellipse, false);
  if (item->kind == EOG_EDITOR_ITEM_PENCIL)
    return eog_editor_sheet_set_pencil (sheet, NULL, &item->pencil, false);
  if (item->kind == EOG_EDITOR_ITEM_TEXT)
    return eog_editor_sheet_set_text (sheet, NULL, &item->text, false);
  return eog_editor_sheet_set_line (sheet, NULL, &item->line, false);
}

static bool
apply_op (EogEditorSheet *sheet, EogCropEdit *edit, const EogEditorOp *op, bool redo)
{
  if (op->kind == EOG_EDITOR_OP_CROP) {
    if (redo)
      return eog_crop_edit_redo (edit);
    return eog_crop_edit_undo (edit);
  }
  if (op->kind == EOG_EDITOR_OP_CREATE) {
    if (redo)
      return insert_item (sheet, op->index, &op->after);
    remove_at (sheet, index_of_kind (sheet, item_id (&op->after), op->after.kind));
    return true;
  }
  if (op->kind == EOG_EDITOR_OP_DELETE) {
    if (redo) {
      remove_at (sheet, index_of_kind (sheet, item_id (&op->before), op->before.kind));
      return true;
    }
    return insert_item (sheet, op->index, &op->before);
  }
  return apply_item (sheet, redo ? &op->after : &op->before);
}

bool
eog_editor_sheet_undo (EogEditorSheet *sheet, EogCropEdit *edit)
{
  EogEditorOp op;

  if (!eog_editor_sheet_can_undo (sheet))
    return false;
  op = sheet->undo[sheet->undo_count - 1];
  sheet->undo_count--;
  if (!apply_op (sheet, edit, &op, false)) {
    sheet->undo_count++;
    return false;
  }
  return store_op (&sheet->redo, &sheet->redo_count, &sheet->redo_capacity, &op, false);
}

bool
eog_editor_sheet_redo (EogEditorSheet *sheet, EogCropEdit *edit)
{
  EogEditorOp op;

  if (!eog_editor_sheet_can_redo (sheet))
    return false;
  op = sheet->redo[sheet->redo_count - 1];
  sheet->redo_count--;
  if (!apply_op (sheet, edit, &op, true)) {
    sheet->redo_count++;
    return false;
  }
  return store_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op, false);
}

const EogEditorLine *
eog_editor_sheet_lines (const EogEditorSheet *sheet, int *count)
{
  EogEditorSheet *writable;
  int lines = 0;
  int index;
  int slot = 0;

  if (sheet == NULL) {
    if (count != NULL)
      *count = 0;
    return NULL;
  }
  for (index = 0; index < sheet->count; index++) {
    if (sheet->items[index].kind == EOG_EDITOR_ITEM_LINE)
      lines++;
  }
  if (count != NULL)
    *count = lines;
  writable = (EogEditorSheet *) sheet;
  free (writable->line_view);
  writable->line_view = NULL;
  if (lines == 0)
    return NULL;
  writable->line_view = malloc ((size_t) lines * sizeof (EogEditorLine));
  if (writable->line_view == NULL) {
    if (count != NULL)
      *count = 0;
    return NULL;
  }
  for (index = 0; index < sheet->count; index++) {
    if (sheet->items[index].kind == EOG_EDITOR_ITEM_LINE)
      writable->line_view[slot++] = sheet->items[index].line;
  }
  return writable->line_view;
}

const EogEditorItem *
eog_editor_sheet_items (const EogEditorSheet *sheet, int *count)
{
  if (count != NULL)
    *count = sheet != NULL ? sheet->count : 0;
  if (sheet == NULL || sheet->count == 0)
    return NULL;
  return sheet->items;
}

bool
eog_editor_sheet_find (const EogEditorSheet *sheet, unsigned id, EogEditorLine *line)
{
  int index;

  if (sheet == NULL)
    return false;
  index = index_of_kind (sheet, id, EOG_EDITOR_ITEM_LINE);
  if (index < 0)
    return false;
  if (line != NULL)
    *line = sheet->items[index].line;
  return true;
}

bool
eog_editor_sheet_find_rect (const EogEditorSheet *sheet, unsigned id, EogEditorRect *rect)
{
  int index;

  if (sheet == NULL)
    return false;
  index = index_of_kind (sheet, id, EOG_EDITOR_ITEM_RECT);
  if (index < 0)
    return false;
  if (rect != NULL)
    *rect = sheet->items[index].rect;
  return true;
}

static EogEditorOpKind
ellipse_change_kind (const EogEditorEllipse *previous, const EogEditorEllipse *ellipse)
{
  bool geometry = !same_value (previous->x, ellipse->x) ||
                  !same_value (previous->y, ellipse->y) ||
                  !same_value (previous->width, ellipse->width) ||
                  !same_value (previous->height, ellipse->height);
  bool style = previous->border_rgb != ellipse->border_rgb ||
               previous->fill_rgb != ellipse->fill_rgb ||
               previous->stroke != ellipse->stroke ||
               previous->mode != ellipse->mode;
  bool moved = geometry &&
               same_value (previous->width, ellipse->width) &&
               same_value (previous->height, ellipse->height);

  if (style && !geometry)
    return EOG_EDITOR_OP_STYLE;
  if (moved)
    return EOG_EDITOR_OP_MOVE;
  return EOG_EDITOR_OP_RESIZE;
}

bool
eog_editor_sheet_add_ellipse (EogEditorSheet *sheet,
                             EogCropEdit *edit,
                             const EogEditorEllipse *ellipse,
                             unsigned *id)
{
  EogEditorItem item;
  EogEditorOp op;

  if (sheet == NULL || ellipse == NULL ||
      !eog_editor_ellipse_is_drawable (ellipse->width, ellipse->height) ||
      ellipse->stroke < 1)
    return false;

  memset (&item, 0, sizeof item);
  item.kind = EOG_EDITOR_ITEM_ELLIPSE;
  item.ellipse = *ellipse;
  item.ellipse.id = sheet->next_id++;
  if (!insert_item (sheet, sheet->count, &item))
    return false;

  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_CREATE;
  op.after = item;
  op.index = sheet->count - 1;
  drop_redo (sheet, edit);
  if (!push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op))
    return false;
  if (id != NULL)
    *id = item.ellipse.id;
  return true;
}

bool
eog_editor_sheet_delete_ellipse (EogEditorSheet *sheet, EogCropEdit *edit, unsigned id)
{
  int index;
  EogEditorOp op;

  if (sheet == NULL)
    return false;
  index = index_of_kind (sheet, id, EOG_EDITOR_ITEM_ELLIPSE);
  if (index < 0)
    return false;

  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_DELETE;
  op.before = sheet->items[index];
  op.index = index;
  remove_at (sheet, index);
  drop_redo (sheet, edit);
  return push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
}

bool
eog_editor_sheet_set_ellipse (EogEditorSheet *sheet,
                             EogCropEdit *edit,
                             const EogEditorEllipse *ellipse,
                             bool record)
{
  int index;
  EogEditorItem previous;
  EogEditorOp op;

  if (sheet == NULL || ellipse == NULL)
    return false;
  index = index_of_kind (sheet, ellipse->id, EOG_EDITOR_ITEM_ELLIPSE);
  if (index < 0)
    return false;
  previous = sheet->items[index];
  if (same_ellipse (&previous.ellipse, ellipse))
    return false;
  sheet->items[index].ellipse = *ellipse;
  if (!record)
    return true;

  memset (&op, 0, sizeof op);
  op.kind = ellipse_change_kind (&previous.ellipse, ellipse);
  op.before = previous;
  op.after = sheet->items[index];
  op.index = index;
  drop_redo (sheet, edit);
  return push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
}

bool
eog_editor_sheet_record_ellipse (EogEditorSheet *sheet,
                                EogCropEdit *edit,
                                const EogEditorEllipse *before)
{
  EogEditorEllipse current;
  EogEditorItem before_item;
  EogEditorOp op;
  int index;

  if (sheet == NULL || before == NULL || !eog_editor_sheet_find_ellipse (sheet, before->id, &current))
    return false;
  if (same_ellipse (before, &current))
    return false;
  index = index_of_kind (sheet, before->id, EOG_EDITOR_ITEM_ELLIPSE);
  memset (&before_item, 0, sizeof before_item);
  before_item.kind = EOG_EDITOR_ITEM_ELLIPSE;
  before_item.ellipse = *before;
  memset (&op, 0, sizeof op);
  op.kind = ellipse_change_kind (before, &current);
  op.before = before_item;
  op.after = sheet->items[index];
  op.index = index;
  drop_redo (sheet, edit);
  return push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
}

bool
eog_editor_sheet_find_ellipse (const EogEditorSheet *sheet, unsigned id, EogEditorEllipse *ellipse)
{
  int index;

  if (sheet == NULL)
    return false;
  index = index_of_kind (sheet, id, EOG_EDITOR_ITEM_ELLIPSE);
  if (index < 0)
    return false;
  if (ellipse != NULL)
    *ellipse = sheet->items[index].ellipse;
  return true;
}

static EogEditorOpKind
pencil_change_kind (const EogEditorPencil *previous, const EogEditorPencil *pencil)
{
  bool geometry = !same_value (previous->origin_x, pencil->origin_x) ||
                  !same_value (previous->origin_y, pencil->origin_y) ||
                  !same_value (previous->scale_x, pencil->scale_x) ||
                  !same_value (previous->scale_y, pencil->scale_y);
  bool style = previous->rgb != pencil->rgb ||
               previous->stroke != pencil->stroke ||
               previous->smoothing != pencil->smoothing;
  bool moved = geometry &&
               same_value (previous->scale_x, pencil->scale_x) &&
               same_value (previous->scale_y, pencil->scale_y);

  if (style && !geometry)
    return EOG_EDITOR_OP_STYLE;
  if (moved)
    return EOG_EDITOR_OP_MOVE;
  return EOG_EDITOR_OP_RESIZE;
}

bool
eog_editor_sheet_add_pencil (EogEditorSheet *sheet,
                            EogCropEdit *edit,
                            const EogEditorPencil *pencil,
                            unsigned *id)
{
  EogEditorItem item;
  EogEditorOp op;

  if (sheet == NULL || !eog_editor_pencil_is_drawable (pencil))
    return false;

  memset (&item, 0, sizeof item);
  item.kind = EOG_EDITOR_ITEM_PENCIL;
  eog_editor_pencil_copy (&item.pencil, pencil);
  item.pencil.id = sheet->next_id++;
  if (!insert_item (sheet, sheet->count, &item)) {
    eog_editor_pencil_clear (&item.pencil);
    return false;
  }

  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_CREATE;
  op.after = item;
  op.index = sheet->count - 1;
  drop_redo (sheet, edit);
  if (!push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op)) {
    remove_at (sheet, sheet->count - 1);
    eog_editor_pencil_clear (&item.pencil);
    return false;
  }
  eog_editor_pencil_clear (&item.pencil);
  if (id != NULL)
    *id = sheet->items[sheet->count - 1].pencil.id;
  return true;
}

bool
eog_editor_sheet_delete_pencil (EogEditorSheet *sheet, EogCropEdit *edit, unsigned id)
{
  int index;
  EogEditorOp op;
  bool ok;

  if (sheet == NULL)
    return false;
  index = index_of_kind (sheet, id, EOG_EDITOR_ITEM_PENCIL);
  if (index < 0)
    return false;

  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_DELETE;
  op.before = sheet->items[index];
  item_ref (&op.before);
  op.index = index;
  remove_at (sheet, index);
  drop_redo (sheet, edit);
  ok = push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
  item_unref (&op.before);
  return ok;
}

bool
eog_editor_sheet_set_pencil (EogEditorSheet *sheet,
                            EogCropEdit *edit,
                            const EogEditorPencil *pencil,
                            bool record)
{
  int index;
  EogEditorItem previous;
  EogEditorOp op;
  bool ok;

  if (sheet == NULL || pencil == NULL)
    return false;
  index = index_of_kind (sheet, pencil->id, EOG_EDITOR_ITEM_PENCIL);
  if (index < 0)
    return false;
  previous = sheet->items[index];
  if (same_pencil (&previous.pencil, pencil))
    return false;
  item_ref (&previous);
  eog_editor_pencil_assign (&sheet->items[index].pencil, pencil);
  if (!record) {
    item_unref (&previous);
    return true;
  }

  memset (&op, 0, sizeof op);
  op.kind = pencil_change_kind (&previous.pencil, pencil);
  op.before = previous;
  op.after = sheet->items[index];
  op.index = index;
  drop_redo (sheet, edit);
  ok = push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
  item_unref (&previous);
  return ok;
}

bool
eog_editor_sheet_record_pencil (EogEditorSheet *sheet,
                               EogCropEdit *edit,
                               const EogEditorPencil *before)
{
  EogEditorPencil current;
  EogEditorItem before_item;
  EogEditorOp op;
  int index;
  bool ok;

  if (sheet == NULL || before == NULL || !eog_editor_sheet_find_pencil (sheet, before->id, &current))
    return false;
  if (same_pencil (before, &current))
    return false;
  index = index_of_kind (sheet, before->id, EOG_EDITOR_ITEM_PENCIL);
  memset (&before_item, 0, sizeof before_item);
  before_item.kind = EOG_EDITOR_ITEM_PENCIL;
  eog_editor_pencil_copy (&before_item.pencil, before);
  memset (&op, 0, sizeof op);
  op.kind = pencil_change_kind (before, &current);
  op.before = before_item;
  op.after = sheet->items[index];
  op.index = index;
  drop_redo (sheet, edit);
  ok = push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
  eog_editor_pencil_clear (&before_item.pencil);
  return ok;
}

bool
eog_editor_sheet_find_pencil (const EogEditorSheet *sheet, unsigned id, EogEditorPencil *pencil)
{
  int index;

  if (sheet == NULL)
    return false;
  index = index_of_kind (sheet, id, EOG_EDITOR_ITEM_PENCIL);
  if (index < 0)
    return false;
  if (pencil != NULL)
    *pencil = sheet->items[index].pencil;
  return true;
}

static EogEditorOpKind
text_change_kind (const EogEditorText *previous, const EogEditorText *text)
{
  bool geometry = fabs (previous->x - text->x) > 0.001 ||
                  fabs (previous->y - text->y) > 0.001 ||
                  fabs (previous->width - text->width) > 0.001 ||
                  fabs (previous->height - text->height) > 0.001;
  bool moved = geometry &&
               fabs (previous->width - text->width) < 0.001 &&
               fabs (previous->height - text->height) < 0.001;
  bool style = previous->font_size != text->font_size ||
               previous->bold != text->bold ||
               previous->italic != text->italic ||
               previous->underline != text->underline ||
               previous->align != text->align ||
               previous->color != text->color ||
               previous->outline_enabled != text->outline_enabled ||
               previous->outline_width != text->outline_width ||
               previous->outline_color != text->outline_color ||
               previous->background_enabled != text->background_enabled ||
               previous->background_color != text->background_color ||
               previous->padding != text->padding ||
               previous->radius != text->radius ||
               strcmp (previous->font_family != NULL ? previous->font_family : "",
                       text->font_family != NULL ? text->font_family : "") != 0 ||
               strcmp (previous->content != NULL ? previous->content : "",
                       text->content != NULL ? text->content : "") != 0;

  if (style && !geometry)
    return EOG_EDITOR_OP_STYLE;
  if (moved)
    return EOG_EDITOR_OP_MOVE;
  return EOG_EDITOR_OP_RESIZE;
}

bool
eog_editor_sheet_add_text (EogEditorSheet *sheet,
                          EogCropEdit *edit,
                          const EogEditorText *text,
                          unsigned *id)
{
  EogEditorItem item;
  EogEditorOp op;

  if (sheet == NULL || !eog_editor_text_is_drawable (text) ||
      !eog_editor_text_content_meaningful (text->content))
    return false;

  memset (&item, 0, sizeof item);
  item.kind = EOG_EDITOR_ITEM_TEXT;
  eog_editor_text_copy (&item.text, text);
  item.text.id = sheet->next_id++;
  if (!insert_item (sheet, sheet->count, &item)) {
    eog_editor_text_clear (&item.text);
    return false;
  }

  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_CREATE;
  op.after = item;
  op.index = sheet->count - 1;
  drop_redo (sheet, edit);
  if (!push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op)) {
    remove_at (sheet, sheet->count - 1);
    eog_editor_text_clear (&item.text);
    return false;
  }
  eog_editor_text_clear (&item.text);
  if (id != NULL)
    *id = sheet->items[sheet->count - 1].text.id;
  return true;
}

bool
eog_editor_sheet_delete_text (EogEditorSheet *sheet, EogCropEdit *edit, unsigned id)
{
  int index;
  EogEditorOp op;
  bool ok;

  if (sheet == NULL)
    return false;
  index = index_of_kind (sheet, id, EOG_EDITOR_ITEM_TEXT);
  if (index < 0)
    return false;

  memset (&op, 0, sizeof op);
  op.kind = EOG_EDITOR_OP_DELETE;
  op.before = sheet->items[index];
  item_ref (&op.before);
  op.index = index;
  remove_at (sheet, index);
  drop_redo (sheet, edit);
  ok = push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
  item_unref (&op.before);
  return ok;
}

bool
eog_editor_sheet_set_text (EogEditorSheet *sheet,
                          EogCropEdit *edit,
                          const EogEditorText *text,
                          bool record)
{
  int index;
  EogEditorItem previous;
  EogEditorOp op;
  bool ok;

  if (sheet == NULL || text == NULL)
    return false;
  index = index_of_kind (sheet, text->id, EOG_EDITOR_ITEM_TEXT);
  if (index < 0)
    return false;
  previous = sheet->items[index];
  if (eog_editor_text_equal (&previous.text, text))
    return false;
  /* Copy first: callers often pass a shallow find_text view that aliases
   * the sheet item. Assigning would free those shared strings. */
  {
    EogEditorText owned;
    EogEditorOpKind kind = text_change_kind (&previous.text, text);

    memset (&owned, 0, sizeof owned);
    eog_editor_text_copy (&owned, text);
    item_ref (&previous);
    eog_editor_text_assign (&sheet->items[index].text, &owned);
    eog_editor_text_clear (&owned);
    if (!record) {
      item_unref (&previous);
      return true;
    }

    memset (&op, 0, sizeof op);
    op.kind = kind;
    op.before = previous;
    op.after = sheet->items[index];
    op.index = index;
    drop_redo (sheet, edit);
    ok = push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
    item_unref (&previous);
    return ok;
  }
}

bool
eog_editor_sheet_record_text (EogEditorSheet *sheet,
                             EogCropEdit *edit,
                             const EogEditorText *before)
{
  EogEditorText current;
  EogEditorItem before_item;
  EogEditorOp op;
  int index;
  bool ok;

  if (sheet == NULL || before == NULL || !eog_editor_sheet_find_text (sheet, before->id, &current))
    return false;
  if (eog_editor_text_equal (before, &current))
    return false;
  index = index_of_kind (sheet, before->id, EOG_EDITOR_ITEM_TEXT);
  memset (&before_item, 0, sizeof before_item);
  before_item.kind = EOG_EDITOR_ITEM_TEXT;
  eog_editor_text_copy (&before_item.text, before);
  memset (&op, 0, sizeof op);
  op.kind = text_change_kind (before, &current);
  op.before = before_item;
  op.after = sheet->items[index];
  op.index = index;
  drop_redo (sheet, edit);
  ok = push_op (&sheet->undo, &sheet->undo_count, &sheet->undo_capacity, &op);
  eog_editor_text_clear (&before_item.text);
  return ok;
}

bool
eog_editor_sheet_find_text (const EogEditorSheet *sheet, unsigned id, EogEditorText *text)
{
  int index;

  if (sheet == NULL)
    return false;
  index = index_of_kind (sheet, id, EOG_EDITOR_ITEM_TEXT);
  if (index < 0)
    return false;
  if (text != NULL)
    *text = sheet->items[index].text;
  return true;
}

bool
eog_editor_sheet_has_annotations (const EogEditorSheet *sheet)
{
  return sheet != NULL && sheet->count > 0;
}

void
eog_editor_sheet_mark_saved (EogEditorSheet *sheet)
{
  EogEditorItem *copy = NULL;
  int index;

  if (sheet == NULL)
    return;
  if (sheet->count > 0) {
    copy = malloc ((size_t) sheet->count * sizeof (EogEditorItem));
    if (copy == NULL)
      return;
    memcpy (copy, sheet->items, (size_t) sheet->count * sizeof (EogEditorItem));
    for (index = 0; index < sheet->count; index++)
      item_ref (&copy[index]);
  }
  for (index = 0; index < sheet->saved_count; index++)
    item_unref (&sheet->saved[index]);
  free (sheet->saved);
  sheet->saved = copy;
  sheet->saved_count = sheet->count;
  sheet->saved_known = true;
}

bool
eog_editor_sheet_annotations_dirty (const EogEditorSheet *sheet)
{
  int index;

  if (sheet == NULL || !sheet->saved_known)
    return false;
  if (sheet->count != sheet->saved_count)
    return true;
  for (index = 0; index < sheet->count; index++) {
    if (!same_item (&sheet->items[index], &sheet->saved[index]))
      return true;
  }
  return false;
}
