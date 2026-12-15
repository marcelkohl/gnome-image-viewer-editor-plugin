# Editor

Native Eye of GNOME plugin for lightweight image editing and annotation.

Editor registers with libpeas and adds an **Edit Image** toggle to each window header bar. Select, Crop, Line, Rectangle, Ellipse, Pencil, and Text are tools inside this single plugin.

| Document | Purpose |
| --- | --- |
| [Root README](../README.md) | Public overview, screenshots, quick start |
| [INSTALL.md](../INSTALL.md) | End-user installation without compiling |
| [dist/README.md](../dist/README.md) | Generated distribution folder layout |

## Features

### Select

- Select annotations
- Move and resize with handles
- Keyboard nudge with arrow keys
- Delete the selected annotation

### Crop

- Rectangular selection with handles
- Pixel rulers
- Consecutive crops within one session
- Pixel-accurate positioning
- Remembered selection geometry between sessions

### Line

- Editable straight strokes
- Configurable stroke width and color
- Shift constrains the angle to 45° steps

### Rectangle

- Editable rectangles
- Shift constrains drawing and corner resize to a square
- Independent border and fill colors, including None where applicable
- Corner radius

### Ellipse

- Editable ellipses
- Shift constrains drawing to a circle
- Independent border and fill colors, including None where applicable

### Pencil

- Freehand strokes stored as editable vector objects
- Configurable stroke width and color
- Smoothing levels: None, Low, Medium, High

### Text

- Drag a fixed-size text box, then edit inline
- Box geometry does not auto-resize
- Font family and size, bold, italic, underline, and alignment
- Independent text, outline, and background colors
- Outline and background support a None swatch
- Overflow is clipped and marked on screen

### Shared

- Non-destructive editing session
- Color palettes with recent colors and a custom color dialog
- Eyedropper sampling from the composed image (with magnifier preview)
- Undo and Redo
- Clipboard composition of the working image
- PNG and JPEG export
- Original image protection (no in-place overwrite of the opened file)
- Persistent preferences in `editor.ini`

## End-user installation

Ordinary users should follow **[INSTALL.md](../INSTALL.md)**.

Developers building from this tree can install a freshly compiled distribution with:

```shell
make
make install
```

Installed layout:

```text
~/.local/share/eog/plugins/editor/
    editor.plugin
    libeditor.so
```

Respect `XDG_DATA_HOME` when set. Quit Eye of GNOME before installing or uninstalling. Then enable **Editor** under Preferences → Plugins.

`make uninstall` removes only that Editor directory.

## Building from source

**Development dependencies** (not required to run a prebuilt plugin):

- C compiler and `pkg-config`
- GTK 3 headers
- Link against Eye of GNOME runtime libraries already present on the system

From this directory or the repository root:

```shell
make                 # release build into ../dist/editor/
make test            # automated tests
make check           # tests plus release verification
make clean           # remove build/ and ../dist/editor/
make install         # copy distribution into the per-user plugin folder
make uninstall       # remove the per-user plugin folder
```

Development-only targets (artifacts stay under `build/` and never replace `dist/editor/`):

```shell
make debug
make sanitize
make sanitize-test
make test-gtk
EOG_EDITOR_RUN_GTK_TESTS=1 make test-gtk
EOG_EDITOR_RUN_GTK_TESTS=1 make sanitize-test-gtk
```

`make test` writes fixtures under `build/editor-fixtures/` and does not modify `~/.config`.

After a successful release build:

```text
../dist/editor/
    editor.plugin
    libeditor.so
```

## Usage

1. Open an image in Eye of GNOME.
2. Click **Edit Image**.
3. Choose a tool. The first click selects the tool. A second click on Line, Rectangle, Ellipse, Pencil, or Text opens properties. Right-click selects that tool and opens its properties. Select and Crop have no properties popover.
4. Edit the image.
5. Export with **Save As** when you want a file on disk.
6. Leave editing mode when finished.

Defaults (current implementation):

- Line: red (`#E53935`), 2 px
- Pencil: red (`#E53935`), 4 px, Low smoothing
- Text: Sans 32 px, black foreground; outline and background available but off by default

Recent colors are shared across tools (up to five distinct colors). Each tool keeps its own active color and stroke settings.

While editing, Eye of GNOME floating previous/next/rotation controls are hidden when they can be identified. Visibility is restored when editing ends.

## Keyboard shortcuts

| Shortcut | Action |
| --- | --- |
| `V` | Select |
| `C` | Crop |
| `L` | Line |
| `R` | Rectangle |
| `O` | Ellipse |
| `P` | Pencil |
| `T` | Text |
| `Ctrl+Z` | Undo |
| `Ctrl+Shift+Z` or `Ctrl+Y` | Redo |
| `Ctrl+C` | Copy composed image to the clipboard |
| `Ctrl+S` / `Ctrl+Shift+S` | Save As |
| `Ctrl+A` | Select all image area (Crop tool) |
| `Enter` | Apply crop (Crop tool) |
| `Delete` | Delete the selected annotation |
| `Escape` | Cancel popover, unfinished gesture, or selection |
| Arrow keys | Nudge crop selection or selected annotation by 1 px |
| `Shift`+Arrow keys | Nudge by 10 px |
| `Shift` while drawing | Constrain Line / square Rectangle / circle Ellipse |
| `Ctrl+Enter` | Confirm inline Text |
| `Escape` while editing text | Cancel inline Text |

While the Text inline editor has focus, letter keys insert characters instead of activating tool shortcuts.

## Save As and clipboard

- The opened file cannot be replaced through Editor.
- Crop-only results suggest `<name>-crop.png`.
- Annotated results suggest `<name>-edited.png` (then `-edited-2`, and so on).
- A successful Save As closes the editor session and asks Eye of GNOME to show the exported file when appropriate.
- Clipboard copies include committed annotations and omit handles, rulers, and crop dimming.

## Preferences

Configuration file:

```text
$XDG_CONFIG_HOME/image-viewer-plugins/editor.ini
```

Default when `XDG_CONFIG_HOME` is unset:

```text
~/.config/image-viewer-plugins/editor.ini
```

Stored values include the remembered crop rectangle, per-tool styles, Text typography and colors, and recent colors. Unused Text `Padding` and `CornerRadius` keys are ignored if present and are no longer written.

Quit Eye of GNOME and delete `editor.ini` to reset preferences. Preference removal is optional and separate from uninstalling the plugin.

## Compatibility and limitations

Verified target: Ubuntu 24.04 LTS, amd64, Eye of GNOME 45.3, GTK 3, Libpeas 1.x.

Known limitations:

- PNG and JPEG export omit source metadata.
- Some nonstandard save entry points may not be redirected while editing.
- Thumbnail activation, Open, drag-and-drop, disabling the plugin, or Close All can leave an applied edit that has not been exported.
- Remote images without a local file identity are handled conservatively for overwrite protection.

## Architecture

| Path | Role |
| --- | --- |
| `src/ui/eog-editor-plugin.c` | Plugin lifecycle, window integration, toolbar, shortcuts, dialogs |
| `src/ui/*.inc` | Tool gestures, properties popovers, Eyedropper |
| `src/ui/eog-editor-color-ui.*` | Shared color palette UI |
| `src/core/` | Tool registry and annotation sheet / undo stack |
| `src/tools/crop/` | Crop geometry and view coordinates |
| `src/tools/line/` | Line geometry and hit testing |
| `src/tools/rect/` | Rectangle geometry |
| `src/tools/ellipse/` | Ellipse geometry |
| `src/tools/pencil/` | Freehand strokes and smoothing |
| `src/tools/text/` | Text model and painting |
| `src/history/` | Applied crop history |
| `src/rendering/` | Overlay, composition, icons, sampling |
| `src/export/` | PNG and JPEG encoding and safe replacement |
| `src/preferences/` | `editor.ini` and remembered selection |
| `src/eog-editor-api.h` | Declarations for EOG, libpeas, and libhandy symbols used by the plugin |
| `editor.plugin` | libpeas metadata (`Module=editor`) |
| `tests/` | Automated geometry, pixel, save, editor, and optional GTK tests |

## Diagnostics

```shell
EOG_EDITOR_DEBUG=1 eog
```

Close existing Eye of GNOME windows before starting a diagnostic session. Diagnostics are off unless `EOG_EDITOR_DEBUG` is set to a non-zero value. Output is concise and does not print image contents, clipboard contents, or user file paths.

## Source layout note

Some modules retain `eog-crop-*` filenames for crop geometry, selection memory helpers, export helpers, and overlay rendering. Crop remains a first-class tool inside Editor; those names are not a separate plugin.
