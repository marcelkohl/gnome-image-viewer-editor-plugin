# Installation

Editor is a lightweight plugin for **Eye of GNOME (Image Viewer)**.

No compilation, terminal commands or administrator privileges are required when using the prebuilt plugin.

## How to install

1. Close Image Viewer on your computer.
2. Download the files from this repo on `dist/editor`.
3. Open your file manager, navigate to:

   ```
   ~/.local/share/eog/plugins/
   ```

   Create the folders if they don't exist.

4. Copy the files from `dist/editor` into the created directory.

5. Open Image Viewer and go to **Preferences → Plugins**.
6. Enable **Editor**.

That's it! Open an image and click the **Edit Image** button in the top toolbar.

## Updating

Close Image Viewer and replace the existing `editor` folder with the new one. Your preferences will be preserved.

## Uninstalling

Disable Editor in **Preferences → Plugins**, close Image Viewer and delete the following folder:

```
~/.local/share/eog/plugins/editor/
```

## Compatibility

Tested on Ubuntu 24.04+ with Eye of GNOME 45.3+.