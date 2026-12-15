/*
 * Minimal declarations for the EOG 45.3, libpeas 1.36, and libhandy 1
 * entry points used by this plugin.
 *
 * The corresponding development packages (eog-dev, libpeas-dev, and
 * libhandy-1-dev) are not required at runtime. These prototypes match
 * the public ABI exported by the libraries shipped with Eye of GNOME.
 */

#pragma once

#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

typedef struct _EogWindow EogWindow;
typedef struct _EogWindowActivatable EogWindowActivatable;
typedef struct _EogImage EogImage;
typedef struct _EogScrollView EogScrollView;
typedef struct _EogListStore EogListStore;
typedef struct _EogThumbView EogThumbView;
typedef struct _PeasObjectModule PeasObjectModule;

typedef enum {
  EOG_IMAGE_STATUS_UNKNOWN = 0,
  EOG_IMAGE_STATUS_LOADING = 1,
  EOG_IMAGE_STATUS_LOADED = 2,
  EOG_IMAGE_STATUS_SAVING = 3,
  EOG_IMAGE_STATUS_FAILED = 4
} EogImageStatus;

typedef struct _EogWindowActivatableInterface {
  GTypeInterface g_iface;

  void (*activate) (EogWindowActivatable *activatable);
  void (*deactivate) (EogWindowActivatable *activatable);
} EogWindowActivatableInterface;

GType eog_window_activatable_get_type (void);
GType hdy_header_bar_get_type (void);

GtkWidget *eog_window_get_view (EogWindow *window);
GtkWidget *eog_window_get_statusbar (EogWindow *window);
EogImage *eog_window_get_image (EogWindow *window);
gboolean eog_window_is_empty (EogWindow *window);
EogListStore *eog_window_get_store (EogWindow *window);
GtkWidget *eog_window_get_thumb_view (EogWindow *window);
void eog_window_open_file_list (EogWindow *window, GSList *file_list);

EogImageStatus eog_image_get_status (EogImage *image);
GdkPixbuf *eog_image_get_pixbuf (EogImage *image);
GFile *eog_image_get_file (EogImage *image);
void eog_image_get_size (EogImage *image, gint *width, gint *height);
void eog_image_file_changed (EogImage *image);
void eog_window_reload_image (EogWindow *window);

gint eog_list_store_length (EogListStore *store);
EogImage *eog_list_store_get_image_by_pos (EogListStore *store, gint pos);
void eog_list_store_add_files (EogListStore *store, GList *file_list);
void eog_thumb_view_set_current_image (EogThumbView *thumbview,
                                       EogImage *image,
                                       gboolean deselect_other);

typedef enum {
  EOG_ZOOM_MODE_FREE = 0,
  EOG_ZOOM_MODE_SHRINK_TO_FIT = 1
} EogZoomMode;

gdouble eog_scroll_view_get_zoom (EogScrollView *view);
void eog_scroll_view_set_zoom (EogScrollView *view, gdouble zoom);
EogZoomMode eog_scroll_view_get_zoom_mode (EogScrollView *view);
void eog_scroll_view_set_zoom_mode (EogScrollView *view, EogZoomMode mode);

void hdy_header_bar_pack_end (gpointer header_bar, GtkWidget *child);

void peas_object_module_register_extension_type (PeasObjectModule *module,
                                                 GType extension_type,
                                                 GType implementation_type);

G_END_DECLS
