# Image Viewer Plugins

**Editor** is a lightweight image editing and annotation plugin for Eye of GNOME (EOG), bringing essential editing tools directly into the native image viewer.

Changes stay in memory until you export a copy. The opened original file is never overwritten in place.

<p align="center">
  <a href="docs/Screenshot%20from%202026-12-15%2015-25-58.png">
    <img src="docs/Screenshot%20from%202026-12-15%2015-25-58.png"
         width="32%"
         alt="Editor Text tool with typography and color properties open in Eye of GNOME">
  </a>
  <a href="docs/Screenshot%20from%202026-12-15%2015-26-30.png">
    <img src="docs/Screenshot%20from%202026-12-15%2015-26-30.png"
         width="32%"
         alt="Editor Crop tool with an active selection, handles, and pixel rulers">
  </a>
  <a href="docs/Screenshot%20from%202026-12-15%2015-27-54.png">
    <img src="docs/Screenshot%20from%202026-12-15%2015-27-54.png"
         width="32%"
         alt="Editor Line tool with stroke width and color palette properties">
  </a>
</p>

## Features

| Tool | Capabilities |
| --- | --- |
| **Select** | Select, move, resize, and delete annotations |
| **Crop** | Pixel-accurate rectangular crop with rulers and remembered selection |
| **Line** | Editable strokes with width, color, and angle constraints |
| **Rectangle** | Border and fill, rounded corners, optional square constraint |
| **Ellipse** | Border and fill, optional circle constraint |
| **Pencil** | Freehand strokes with width, color, and smoothing |
| **Text** | Fixed-size boxes with fonts, formatting, outline, and background |

**Shared capabilities**

- Non-destructive editing session (export a copy; keep the original)
- Editable annotation objects
- Undo and Redo
- Shared color palettes, recent colors, custom color dialog, and Eyedropper
- Clipboard composition of the working image
- PNG and JPEG export
- Persistent tool preferences

## Quick installation

If you have a **compatible prebuilt** Editor package (not the full source tree), installation is a folder copy. No compiler or development headers are required, and ordinary per-user installation does not need administrator privileges.

The package contains:

```text
editor/
    editor.plugin
    libeditor.so
```

Install it as:

```text
~/.local/share/eog/plugins/editor/editor.plugin
~/.local/share/eog/plugins/editor/libeditor.so
```

**Steps**

1. Obtain a compatible prebuilt Editor archive for your system.
2. Extract the archive and confirm the `editor` folder contains both files above.
3. Close Eye of GNOME.
4. Copy the complete `editor` directory into `~/.local/share/eog/plugins/`.
5. Start Eye of GNOME → **Preferences** → **Plugins** → enable **Editor**.
6. Open an image and click **Edit Image**.

A source-code download is not the same as a prebuilt plugin archive. Prebuilt packages are optional and may not be published yet.

**Full instructions:** [INSTALL.md](INSTALL.md)

## Usage

1. Open an image in Eye of GNOME.
2. Click **Edit Image** in the header bar.
3. Choose a tool from the left toolbar (or use its shortcut). Select is active when editing starts.
4. Click an already active drawing tool again to open its properties where applicable.
5. Edit the image.
6. Use **Save As** to export a PNG or JPEG copy when you want a file on disk.

Crop-only exports are suggested as `<name>-crop.png`. Exports that include annotations are suggested as `<name>-edited.png`.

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
| `Ctrl+Shift+Z` / `Ctrl+Y` | Redo |
| `Ctrl+C` | Copy composed image to the clipboard |
| `Ctrl+S` / `Ctrl+Shift+S` | Save As |
| `Ctrl+A` | Select all (Crop tool) |
| `Enter` | Apply crop (Crop tool) |
| `Delete` | Delete the selected annotation |
| `Escape` | Cancel popover, unfinished gesture, or selection |
| Arrow keys | Nudge selection or annotation by 1 px |
| `Shift`+Arrow keys | Nudge by 10 px |
| `Shift` while drawing | Constrain Line / square / circle |

**While editing text inline:** `Ctrl+Enter` confirms, `Escape` cancels. Letter keys insert text and do not switch tools.

More detail: [editor/README.md](editor/README.md#keyboard-shortcuts)

## Compatibility

Verified development target:

- Ubuntu 24.04 LTS (amd64 / x86_64)
- Eye of GNOME 45.3
- GTK 3
- Libpeas 1.x

Editor targets Eye of GNOME only. Other viewers (for example Loupe) do not load this plugin. Snap, Flatpak, and other platforms are not claimed without verification.

**Limitations**

- Export writes PNG or JPEG and does not preserve source metadata.
- The opened original file is never replaced in place.

## Building from source

Developers can compile Editor from this repository:

```shell
make
make check
```

The release output is `dist/editor/` (`editor.plugin` and `libeditor.so`).

Full build, test, debug, and architecture notes: [editor/README.md](editor/README.md)

## Documentation

| Document | Audience |
| --- | --- |
| [INSTALL.md](INSTALL.md) | End-user installation, update, uninstall, troubleshooting |
| [editor/README.md](editor/README.md) | Tools, development, testing, architecture |
| [dist/README.md](dist/README.md) | Generated distribution layout |
