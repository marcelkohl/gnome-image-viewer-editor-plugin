# Image Viewer Plugins

Native plugins for [Eye of GNOME](https://wiki.gnome.org/Apps/EyeOfGnome) (EOG).

This repository currently provides **Editor**, a lightweight native image editing and annotation plugin that loads through libpeas.

## Overview

Editor adds an **Edit Image** control to each Eye of GNOME window. While editing is active, a vertical tool bar provides Select, Crop, Line, Rectangle, Ellipse, Pencil, and Text. Changes stay in memory until you export a copy. The opened original file is never overwritten in place.

## Available plugins

| Plugin | Description |
| --- | --- |
| [Editor](editor/README.md) | Integrated crop and annotation tools for Eye of GNOME |

## Features

- Select, move, resize, and delete annotations
- Rectangular Crop with rulers and remembered selection geometry
- Line, Rectangle, Ellipse, Pencil, and Text tools
- Shared color palettes, recent colors, custom color dialog, and Eyedropper
- Undo and Redo across crops and annotations
- Clipboard composition of the working image
- PNG and JPEG export with safe suggested filenames
- Per-user preferences under the XDG config directory

See [editor/README.md](editor/README.md) for detailed usage, shortcuts, architecture, and development notes.

## Requirements

**Runtime (end users)**

- Ubuntu 24.04+
- Eye of GNOME 45.3
- GTK 3 and Libpeas 1.x (already provided by Eye of GNOME)

**Development (building from source)**

- A C compiler (`cc` / GCC)
- `pkg-config`
- GTK 3 development headers
- Libraries already used by Eye of GNOME at runtime (`libpeas`, `libhandy`, `libeog`)

End users who install a prebuilt `libeditor.so` and `editor.plugin` do not need a compiler or development packages.

## Installation

Editor installs as two files in the per-user Eye of GNOME plugin directory:

```text
~/.local/share/eog/plugins/editor/
    editor.plugin
    libeditor.so
```

If `XDG_DATA_HOME` is set, use `$XDG_DATA_HOME/eog/plugins/editor/` instead.

### From a release package

When a release archive is available, extract the `editor/` folder that contains `editor.plugin` and `libeditor.so`, then copy that folder into the plugin directory above. Enable **Editor** under Preferences → Plugins.

Prebuilt releases are optional. This documentation does not assume that public binaries have already been published.

### From this repository

```shell
make
make install
```

Quit Eye of GNOME before installing or uninstalling if it is already open. Then start Eye of GNOME and enable **Editor** in Preferences → Plugins.

To remove the per-user copy:

```shell
make uninstall
```

Or delete `~/.local/share/eog/plugins/editor` (or the equivalent under `XDG_DATA_HOME`).

## Building from source

From the repository root:

```shell
make              # build dist/editor/
make help         # list targets
make test         # automated tests (does not launch Eye of GNOME)
make check        # tests plus release library verification
make clean        # remove editor/build and dist/editor
```

The same targets work inside `editor/`. Development-only targets such as `debug`, `sanitize`, and optional GTK tests are documented in [editor/README.md](editor/README.md).

After a successful build, the runtime distribution is:

```text
dist/editor/
    editor.plugin
    libeditor.so
```

## Usage

1. Open an image in Eye of GNOME.
2. Click **Edit Image** in the header bar.
3. Choose a tool from the left tool bar (or use its shortcut).
4. Edit the image.
5. Use **Save As** to export a PNG or JPEG copy.
6. Leave editing mode when finished.

Crop-only exports are suggested as `<name>-crop.png`. Exports that include annotations are suggested as `<name>-edited.png`.

Preferences are stored in `$XDG_CONFIG_HOME/image-viewer-plugins/editor.ini`, or `~/.config/image-viewer-plugins/editor.ini` when `XDG_CONFIG_HOME` is unset.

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
| `Ctrl+A` | Select all (Crop tool) |
| `Delete` | Delete the selected annotation |
| `Escape` | Cancel popover, unfinished gesture, or selection |
| Arrow keys | Nudge the crop selection or selected annotation |
| `Shift` (while drawing) | Constrain Line angle, square Rectangle, or circle Ellipse |
| `Ctrl+Enter` | Confirm inline Text editing |
| `Escape` (while editing text) | Cancel inline Text editing |

While the Text inline editor has focus, ordinary letter keys insert text and do not switch tools.

## Uninstallation

1. Disable **Editor** in Preferences → Plugins.
2. Quit Eye of GNOME.
3. Run `make uninstall`, or remove the `editor` plugin directory manually.

## Compatibility

Verified development target:

- Ubuntu 24.04 LTS
- amd64
- Eye of GNOME 45.3
- GTK 3
- Libpeas 1.x

Support for other distributions, architectures, packaging formats (Snap, Flatpak), or image viewers is not claimed without verification.

**Known limitations**

- Export writes PNG or JPEG copies and does not preserve source metadata.
- The opened original file is never replaced in place.
- Some host window actions are temporarily redirected while editing; uncommon save entry points that do not use the standard window actions may not be intercepted.
- Remote images without a local identity cannot be rejected as overwrite targets in the same way as local files.

## Development

Source, tests, and Editor-specific documentation live in [`editor/`](editor/README.md). Generated build products stay under `editor/build/` and `dist/editor/`.

```shell
make -C editor check
make -C editor sanitize-test
EOG_EDITOR_RUN_GTK_TESTS=1 make -C editor test-gtk
```

Set `EOG_EDITOR_DEBUG=1` when launching Eye of GNOME to enable concise runtime diagnostics.
