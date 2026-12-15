/*
 * Tool selection state. The popover opens on a second primary click or on
 * a secondary click. Crop has no properties popover.
 */

#pragma once

#include <stdbool.h>

typedef enum {
  EOG_EDITOR_TOOL_SELECT = 0,
  EOG_EDITOR_TOOL_CROP,
  EOG_EDITOR_TOOL_LINE,
  EOG_EDITOR_TOOL_RECTANGLE,
  EOG_EDITOR_TOOL_ELLIPSE,
  EOG_EDITOR_TOOL_PENCIL,
  EOG_EDITOR_TOOL_TEXT
} EogEditorToolId;

typedef enum {
  EOG_EDITOR_ESCAPE_POPOVER = 1,
  EOG_EDITOR_ESCAPE_CANCEL,
  EOG_EDITOR_ESCAPE_CLEAR_OBJECT,
  EOG_EDITOR_ESCAPE_CLEAR_CROP,
  EOG_EDITOR_ESCAPE_SELECT,
  EOG_EDITOR_ESCAPE_EXIT
} EogEditorEscapeAction;

typedef enum {
  EOG_EDITOR_TOOL_PRIMARY = 1,
  EOG_EDITOR_TOOL_SECONDARY
} EogEditorToolClick;

typedef struct {
  EogEditorToolId active;
  bool popover_open;
} EogEditorTools;

void eog_editor_tools_init (EogEditorTools *tools);
bool eog_editor_tool_has_properties (EogEditorToolId tool);
bool eog_editor_tool_draws (EogEditorToolId tool);
bool eog_editor_tool_manipulates (EogEditorToolId tool);
const char *eog_editor_tool_name (EogEditorToolId tool);

/* Highest applicable Escape action. Crop selection is only relevant
 * while the Crop tool is active. */
EogEditorEscapeAction eog_editor_escape_action (bool popover_open,
                                               bool unfinished,
                                               bool object_selected,
                                               bool crop_selection,
                                               EogEditorToolId tool);

/* Returns whether the properties popover should be visible afterwards. */
bool eog_editor_tools_click (EogEditorTools *tools,
                            EogEditorToolId tool,
                            EogEditorToolClick click);

/* Closes an open popover and reports that Escape was consumed. */
bool eog_editor_tools_escape (EogEditorTools *tools);
void eog_editor_tools_close_popover (EogEditorTools *tools);

typedef enum {
  EOG_EDITOR_EXPORT_INDEPENDENT = 0,
  EOG_EDITOR_EXPORT_PENDING_LEAVE,
  EOG_EDITOR_EXPORT_PENDING_NAVIGATION,
  EOG_EDITOR_EXPORT_PENDING_CLOSE
} EogEditorExportCause;

typedef enum {
  EOG_EDITOR_EXPORT_SUCCEEDED = 0,
  EOG_EDITOR_EXPORT_CANCELLED,
  EOG_EDITOR_EXPORT_FAILED
} EogEditorExportOutcome;

typedef enum {
  EOG_EDITOR_SESSION_STAY = 0,
  EOG_EDITOR_SESSION_LEAVE,
  EOG_EDITOR_SESSION_COMPLETE_PENDING
} EogEditorSessionAction;

typedef enum {
  EOG_EDITOR_COMMAND_EXPORT = 0,
  EOG_EDITOR_COMMAND_COPY,
  EOG_EDITOR_COMMAND_APPLY_CROP,
  EOG_EDITOR_COMMAND_DRAW,
  EOG_EDITOR_COMMAND_EDIT,
  EOG_EDITOR_COMMAND_UNDO,
  EOG_EDITOR_COMMAND_REDO,
  EOG_EDITOR_COMMAND_SELECT_TOOL,
  EOG_EDITOR_COMMAND_CHANGE_STYLE
} EogEditorCommand;

typedef struct {
  EogEditorExportCause cause;
  int completions;
  bool active;
} EogEditorPendingExit;

/* Only a successful file export leaves the Editor. */
bool eog_editor_command_exits (EogEditorCommand command);

/* Independent success leaves the Editor. A success that was requested by
 * another action lets that action finish once. Cancellation and failure stay. */
EogEditorSessionAction eog_editor_export_session_action (EogEditorExportOutcome outcome,
                                                        EogEditorExportCause cause);

void eog_editor_pending_begin (EogEditorPendingExit *pending, EogEditorExportCause cause);

/* Resolves one pending request. A second call does not complete it again. */
EogEditorSessionAction eog_editor_pending_resolve (EogEditorPendingExit *pending,
                                                  EogEditorExportOutcome outcome);

typedef enum {
  EOG_EDITOR_NAV_NONE = 0,
  EOG_EDITOR_NAV_SELECT,
  EOG_EDITOR_NAV_ADD,
  EOG_EDITOR_NAV_OPEN
} EogEditorNavKind;

/* Independent success in the same directory selects an existing collection
 * entry or adds one. A different directory opens that location. Pending
 * navigation and window close do not start a second navigation. */
EogEditorNavKind eog_editor_export_navigation (EogEditorExportOutcome outcome,
                                              EogEditorExportCause cause,
                                              bool same_directory,
                                              bool already_present);

typedef struct {
  bool active;
  bool cancelled;
  int attempts;
  int limit;
} EogEditorNavWatch;

void eog_editor_nav_watch_reset (EogEditorNavWatch *watch, int limit);

/* Starts one watch. A second call while it is active does nothing. */
bool eog_editor_nav_watch_begin (EogEditorNavWatch *watch);

/* Allows one more attempt. Cancelled and exhausted watches stop. */
bool eog_editor_nav_watch_step (EogEditorNavWatch *watch);
void eog_editor_nav_watch_cancel (EogEditorNavWatch *watch);
void eog_editor_nav_watch_finish (EogEditorNavWatch *watch);
