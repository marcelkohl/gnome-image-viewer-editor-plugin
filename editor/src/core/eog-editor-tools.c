#include "eog-editor-tools.h"

#include <stddef.h>

void
eog_editor_tools_init (EogEditorTools *tools)
{
  if (tools == NULL)
    return;
  tools->active = EOG_EDITOR_TOOL_SELECT;
  tools->popover_open = false;
}

bool
eog_editor_tool_draws (EogEditorToolId tool)
{
  return tool == EOG_EDITOR_TOOL_LINE ||
         tool == EOG_EDITOR_TOOL_RECTANGLE ||
         tool == EOG_EDITOR_TOOL_ELLIPSE ||
         tool == EOG_EDITOR_TOOL_PENCIL ||
         tool == EOG_EDITOR_TOOL_TEXT;
}

bool
eog_editor_tool_manipulates (EogEditorToolId tool)
{
  return tool == EOG_EDITOR_TOOL_SELECT ||
         tool == EOG_EDITOR_TOOL_LINE ||
         tool == EOG_EDITOR_TOOL_RECTANGLE ||
         tool == EOG_EDITOR_TOOL_ELLIPSE ||
         tool == EOG_EDITOR_TOOL_PENCIL ||
         tool == EOG_EDITOR_TOOL_TEXT;
}

const char *
eog_editor_tool_name (EogEditorToolId tool)
{
  switch (tool) {
  case EOG_EDITOR_TOOL_SELECT:
    return "Select";
  case EOG_EDITOR_TOOL_CROP:
    return "Crop";
  case EOG_EDITOR_TOOL_LINE:
    return "Line";
  case EOG_EDITOR_TOOL_RECTANGLE:
    return "Rectangle";
  case EOG_EDITOR_TOOL_ELLIPSE:
    return "Ellipse";
  case EOG_EDITOR_TOOL_PENCIL:
    return "Pencil";
  case EOG_EDITOR_TOOL_TEXT:
    return "Text";
  }
  return "Unknown";
}

EogEditorEscapeAction
eog_editor_escape_action (bool popover_open,
                         bool unfinished,
                         bool object_selected,
                         bool crop_selection,
                         EogEditorToolId tool)
{
  if (popover_open)
    return EOG_EDITOR_ESCAPE_POPOVER;
  if (unfinished)
    return EOG_EDITOR_ESCAPE_CANCEL;
  if (object_selected)
    return EOG_EDITOR_ESCAPE_CLEAR_OBJECT;
  if (crop_selection && tool == EOG_EDITOR_TOOL_CROP)
    return EOG_EDITOR_ESCAPE_CLEAR_CROP;
  if (tool != EOG_EDITOR_TOOL_SELECT)
    return EOG_EDITOR_ESCAPE_SELECT;
  return EOG_EDITOR_ESCAPE_EXIT;
}

bool
eog_editor_tool_has_properties (EogEditorToolId tool)
{
  return tool == EOG_EDITOR_TOOL_LINE ||
         tool == EOG_EDITOR_TOOL_RECTANGLE ||
         tool == EOG_EDITOR_TOOL_ELLIPSE ||
         tool == EOG_EDITOR_TOOL_PENCIL ||
         tool == EOG_EDITOR_TOOL_TEXT;
}

bool
eog_editor_tools_click (EogEditorTools *tools,
                        EogEditorToolId tool,
                        EogEditorToolClick click)
{
  if (tools == NULL)
    return false;

  if (click == EOG_EDITOR_TOOL_SECONDARY) {
    tools->active = tool;
    tools->popover_open = eog_editor_tool_has_properties (tool);
    return tools->popover_open;
  }

  if (tools->active != tool) {
    tools->active = tool;
    tools->popover_open = false;
    return false;
  }

  if (!eog_editor_tool_has_properties (tool)) {
    tools->popover_open = false;
    return false;
  }

  tools->popover_open = !tools->popover_open;
  return tools->popover_open;
}

bool
eog_editor_tools_escape (EogEditorTools *tools)
{
  if (tools == NULL || !tools->popover_open)
    return false;
  tools->popover_open = false;
  return true;
}

void
eog_editor_tools_close_popover (EogEditorTools *tools)
{
  if (tools != NULL)
    tools->popover_open = false;
}

bool
eog_editor_command_exits (EogEditorCommand command)
{
  return command == EOG_EDITOR_COMMAND_EXPORT;
}

EogEditorSessionAction
eog_editor_export_session_action (EogEditorExportOutcome outcome,
                                 EogEditorExportCause cause)
{
  if (outcome != EOG_EDITOR_EXPORT_SUCCEEDED)
    return EOG_EDITOR_SESSION_STAY;
  if (cause == EOG_EDITOR_EXPORT_INDEPENDENT)
    return EOG_EDITOR_SESSION_LEAVE;
  return EOG_EDITOR_SESSION_COMPLETE_PENDING;
}

void
eog_editor_pending_begin (EogEditorPendingExit *pending, EogEditorExportCause cause)
{
  if (pending == NULL)
    return;
  pending->cause = cause;
  pending->active = true;
  pending->completions = 0;
}

EogEditorSessionAction
eog_editor_pending_resolve (EogEditorPendingExit *pending, EogEditorExportOutcome outcome)
{
  EogEditorSessionAction action;

  if (pending == NULL || !pending->active)
    return EOG_EDITOR_SESSION_STAY;

  action = eog_editor_export_session_action (outcome, pending->cause);
  pending->active = false;
  if (action != EOG_EDITOR_SESSION_COMPLETE_PENDING)
    return action;
  if (pending->completions > 0)
    return EOG_EDITOR_SESSION_STAY;
  pending->completions = 1;
  return action;
}

EogEditorNavKind
eog_editor_export_navigation (EogEditorExportOutcome outcome,
                             EogEditorExportCause cause,
                             bool same_directory,
                             bool already_present)
{
  if (outcome != EOG_EDITOR_EXPORT_SUCCEEDED || cause != EOG_EDITOR_EXPORT_INDEPENDENT)
    return EOG_EDITOR_NAV_NONE;
  if (!same_directory)
    return EOG_EDITOR_NAV_OPEN;
  if (already_present)
    return EOG_EDITOR_NAV_SELECT;
  return EOG_EDITOR_NAV_ADD;
}

void
eog_editor_nav_watch_reset (EogEditorNavWatch *watch, int limit)
{
  if (watch == NULL)
    return;
  watch->active = false;
  watch->cancelled = false;
  watch->attempts = 0;
  watch->limit = limit > 0 ? limit : 1;
}

bool
eog_editor_nav_watch_begin (EogEditorNavWatch *watch)
{
  if (watch == NULL || watch->active)
    return false;
  watch->active = true;
  watch->cancelled = false;
  watch->attempts = 0;
  return true;
}

bool
eog_editor_nav_watch_step (EogEditorNavWatch *watch)
{
  if (watch == NULL || !watch->active || watch->cancelled)
    return false;
  if (watch->attempts >= watch->limit)
    return false;
  watch->attempts++;
  return true;
}

void
eog_editor_nav_watch_cancel (EogEditorNavWatch *watch)
{
  if (watch == NULL)
    return;
  watch->cancelled = true;
  watch->active = false;
}

void
eog_editor_nav_watch_finish (EogEditorNavWatch *watch)
{
  if (watch == NULL)
    return;
  watch->active = false;
  watch->cancelled = false;
}
