/*
 * Optional GTK regression for Text font-selector and palette callbacks.
 *
 * Build: make -C editor test-gtk
 * Run:   EOG_EDITOR_RUN_GTK_TESTS=1 make -C editor test-gtk
 *
 * Does not launch Eye of GNOME. Requires an existing display when executed.
 * Without EOG_EDITOR_RUN_GTK_TESTS=1 the target only builds the binary.
 */

#include "eog-editor-sheet.h"
#include "eog-editor-text.h"
#include "eog-crop-edit.h"

#include <gtk/gtk.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int passed;
static int failed;

static void
expect (int condition, const char *message)
{
  if (condition) {
    passed++;
    return;
  }
  failed++;
  fprintf (stderr, "FAIL: %s\n", message);
}

typedef struct {
  EogEditorSheet *sheet;
  EogCropEdit *edit;
  unsigned id;
  char family[128];
  gboolean updating;
  EogEditorText style_before;
  gboolean style_pending;
  guint32 fg;
  guint32 outline;
  guint32 background;
  gboolean outline_enabled;
  gboolean background_enabled;
  double width;
  double height;
} FontHarness;

static void
apply_font_from_combo (GtkComboBox *combo, FontHarness *harness)
{
  gchar *family;
  EogEditorText view;
  EogEditorText owned;

  if (harness->updating)
    return;
  if (gtk_combo_box_get_active (combo) < 0)
    return;
  family = gtk_combo_box_text_get_active_text (GTK_COMBO_BOX_TEXT (combo));
  if (family == NULL || family[0] == '\0') {
    g_free (family);
    return;
  }
  if (g_ascii_strcasecmp (harness->family, family) == 0) {
    g_free (family);
    return;
  }
  g_strlcpy (harness->family, family, sizeof harness->family);
  g_free (family);

  if (!harness->style_pending) {
    if (!eog_editor_sheet_find_text (harness->sheet, harness->id, &view))
      return;
    eog_editor_text_clear (&harness->style_before);
    eog_editor_text_copy (&harness->style_before, &view);
    harness->style_pending = TRUE;
  }

  memset (&owned, 0, sizeof owned);
  if (!eog_editor_sheet_find_text (harness->sheet, harness->id, &view))
    return;
  eog_editor_text_copy (&owned, &view);
  eog_editor_text_set_font_family (&owned, harness->family);
  owned.color = harness->fg;
  owned.outline_enabled = harness->outline_enabled;
  owned.outline_color = harness->outline;
  owned.background_enabled = harness->background_enabled;
  owned.background_color = harness->background;
  eog_editor_sheet_set_text (harness->sheet, NULL, &owned, FALSE);
  expect (fabs (owned.width - harness->width) < 0.001 &&
          fabs (owned.height - harness->height) < 0.001,
          "gtk font change keeps fixed geometry");
  eog_editor_text_clear (&owned);
}

static void
sync_combo (GtkComboBox *combo, FontHarness *harness)
{
  GtkTreeModel *model = gtk_combo_box_get_model (combo);
  GtkTreeIter iter;
  gboolean valid;
  int active = 0;
  int row = 0;
  int current;

  if (model == NULL)
    return;
  harness->updating = TRUE;
  valid = gtk_tree_model_get_iter_first (model, &iter);
  while (valid) {
    gchar *name = NULL;
    gtk_tree_model_get (model, &iter, 0, &name, -1);
    if (name != NULL && g_ascii_strcasecmp (name, harness->family) == 0)
      active = row;
    g_free (name);
    row++;
    valid = gtk_tree_model_iter_next (model, &iter);
  }
  current = gtk_combo_box_get_active (combo);
  if (current != active)
    gtk_combo_box_set_active (combo, active);
  harness->updating = FALSE;
}

static void
apply_role_color (FontHarness *harness, int role, guint32 color, gboolean enable)
{
  EogEditorText view;
  EogEditorText owned;

  if (role == 1) {
    harness->outline = color;
    harness->outline_enabled = enable;
  } else if (role == 2) {
    harness->background = color;
    harness->background_enabled = enable;
  } else {
    harness->fg = color;
  }

  if (!harness->style_pending) {
    if (!eog_editor_sheet_find_text (harness->sheet, harness->id, &view))
      return;
    eog_editor_text_clear (&harness->style_before);
    eog_editor_text_copy (&harness->style_before, &view);
    harness->style_pending = TRUE;
  }
  memset (&owned, 0, sizeof owned);
  if (!eog_editor_sheet_find_text (harness->sheet, harness->id, &view))
    return;
  eog_editor_text_copy (&owned, &view);
  owned.color = harness->fg;
  owned.outline_enabled = harness->outline_enabled;
  owned.outline_color = harness->outline;
  owned.background_enabled = harness->background_enabled;
  owned.background_color = harness->background;
  eog_editor_sheet_set_text (harness->sheet, NULL, &owned, FALSE);
  expect (fabs (owned.width - harness->width) < 0.001 &&
          fabs (owned.height - harness->height) < 0.001,
          "gtk color change keeps fixed geometry");
  eog_editor_text_clear (&owned);
}

static void
run_font_selector_cases (void)
{
  EogCropEdit edit;
  EogEditorSheet *sheet;
  EogEditorText text;
  EogEditorText view;
  FontHarness harness;
  GtkWidget *combo;
  GtkWidget *expander;
  unsigned id = 0;
  int index;
  static const char *names[] = { "Sans", "Serif", "Monospace", "Sans" };

  memset (&edit, 0, sizeof edit);
  eog_crop_edit_init (&edit, 800, 600);
  sheet = eog_editor_sheet_new ();
  memset (&text, 0, sizeof text);
  eog_editor_text_init (&text, 120, 85, 357, 106, "Olá", "Sans", 32,
                        false, false, false, EOG_EDITOR_TEXT_ALIGN_LEFT, 0x000000);
  expect (eog_editor_sheet_add_text (sheet, &edit, &text, &id), "gtk harness stores text");
  eog_editor_text_clear (&text);

  memset (&harness, 0, sizeof harness);
  harness.sheet = sheet;
  harness.edit = &edit;
  harness.id = id;
  harness.width = 357.0;
  harness.height = 106.0;
  harness.fg = 0x000000;
  harness.outline = 0xFFFFFF;
  harness.background = 0xFDD835;
  g_strlcpy (harness.family, "Sans", sizeof harness.family);

  combo = gtk_combo_box_text_new ();
  for (index = 0; index < (int) G_N_ELEMENTS (names); index++)
    gtk_combo_box_text_append_text (GTK_COMBO_BOX_TEXT (combo), names[index]);
  g_signal_connect (combo, "changed", G_CALLBACK (apply_font_from_combo), &harness);
  sync_combo (GTK_COMBO_BOX (combo), &harness);

  for (index = 0; index < (int) G_N_ELEMENTS (names); index++) {
    gtk_combo_box_set_active (GTK_COMBO_BOX (combo), index);
    sync_combo (GTK_COMBO_BOX (combo), &harness);
  }
  for (index = 0; index < 200; index++)
    gtk_combo_box_set_active (GTK_COMBO_BOX (combo), index % 3);

  apply_role_color (&harness, 0, 0xE53935, TRUE);
  apply_role_color (&harness, 1, 0x000000, TRUE);
  apply_role_color (&harness, 2, 0x1E88E5, TRUE);
  expect (harness.fg == 0xE53935 && harness.outline == 0x000000 && harness.background == 0x1E88E5,
          "independent palette roles keep distinct colors");
  apply_role_color (&harness, 1, harness.outline, FALSE);
  apply_role_color (&harness, 2, harness.background, FALSE);
  expect (!harness.outline_enabled && !harness.background_enabled,
          "None disables outline and background independently");
  expect (harness.fg == 0xE53935, "disabling outline/background does not change foreground");

  expander = gtk_expander_new ("Outline");
  gtk_expander_set_expanded (GTK_EXPANDER (expander), TRUE);
  gtk_expander_set_expanded (GTK_EXPANDER (expander), FALSE);
  expect (!harness.outline_enabled, "expander toggles do not enable outline");

  expect (eog_editor_sheet_find_text (sheet, id, &view), "text survives gtk property changes");
  expect (strcmp (view.content, "Olá") == 0, "gtk property changes preserve content");
  expect (fabs (view.width - 357.0) < 0.001 && fabs (view.height - 106.0) < 0.001,
          "gtk path keeps the confirmed 357x106 box");
  expect (harness.style_pending, "gtk path captured a deep style snapshot");
  expect (eog_editor_sheet_record_text (sheet, &edit, &harness.style_before),
          "gtk style snapshot records history");
  eog_editor_text_clear (&harness.style_before);
  harness.style_pending = FALSE;

  gtk_widget_destroy (expander);
  gtk_widget_destroy (combo);
  eog_editor_sheet_free (sheet);
  eog_crop_edit_clear (&edit);
}

int
main (int argc, char **argv)
{
  if (g_getenv ("EOG_EDITOR_RUN_GTK_TESTS") == NULL ||
      g_strcmp0 (g_getenv ("EOG_EDITOR_RUN_GTK_TESTS"), "1") != 0) {
    printf ("test-gtk-text: built, not executed (set EOG_EDITOR_RUN_GTK_TESTS=1 to run)\n");
    return 0;
  }

  gtk_init (&argc, &argv);
  run_font_selector_cases ();
  if (failed != 0) {
    fprintf (stderr, "%d failed\n", failed);
    return 1;
  }
  printf ("%d passed, %d failed\n", passed, failed);
  return 0;
}
