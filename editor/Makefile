# Editor plugin for Eye of GNOME 45 (GTK 3, libpeas).
#
#   make              build libeditor.so and copy it to ../dist/editor/
#   make test         run the automated tests without opening Eye of GNOME
#   make check        run the tests, then confirm the libpeas entry point
#   make install      copy the distribution into ~/.local/share/eog/plugins/editor
#   make run          install and start Eye of GNOME
#   make uninstall    delete that per-user copy
#   make clean        delete editor/build and ../dist/editor
#   make help         print this list
#
# The link uses the runtime libraries shipped with EOG. It does not require
# eog-dev, libpeas-dev, or libhandy-1-dev. There is no RPATH: inside EOG,
# libeog.so is already loaded, the same way the shipped plugins work.

CC ?= gcc
PKG_CONFIG ?= pkg-config

GTK_CFLAGS := $(shell $(PKG_CONFIG) --cflags gtk+-3.0)
GTK_LIBS := $(shell $(PKG_CONFIG) --libs gtk+-3.0)
INCLUDES := -Isrc -Isrc/core -Isrc/tools/crop -Isrc/tools/line -Isrc/tools/rect -Isrc/tools/ellipse -Isrc/tools/pencil -Isrc/tools/text -Isrc/history -Isrc/export -Isrc/preferences -Isrc/rendering -Isrc/ui

PLUGIN_SRCS := \
	src/ui/eog-editor-plugin.c \
	src/tools/crop/eog-crop-geometry.c \
	src/tools/crop/eog-crop-coords.c \
	src/history/eog-crop-edit.c \
	src/export/eog-crop-save.c \
	src/preferences/eog-editor-prefs.c \
	src/rendering/eog-crop-render.c \
	src/rendering/eog-editor-compose.c \
	src/rendering/eog-editor-icons.c \
	src/rendering/eog-editor-sample.c \
	src/ui/eog-editor-color-ui.c \
	src/core/eog-editor-sheet.c \
	src/core/eog-editor-tools.c \
	src/tools/line/eog-editor-line.c \
	src/tools/rect/eog-editor-rect.c \
	src/tools/ellipse/eog-editor-ellipse.c \
	src/tools/pencil/eog-editor-pencil.c \
	src/tools/text/eog-editor-text.c

COMMON_SRCS := \
	src/tools/crop/eog-crop-geometry.c \
	src/tools/crop/eog-crop-coords.c \
	src/history/eog-crop-edit.c

BUILD_DIR := build
DEBUG_DIR := build/debug
SANITIZE_DIR := build/sanitize
DIST_DIR := ../dist/editor
TARGET := $(BUILD_DIR)/libeditor.so
DEBUG_TARGET := $(DEBUG_DIR)/libeditor.so
SANITIZE_TARGET := $(SANITIZE_DIR)/libeditor.so
TEST_BIN := $(BUILD_DIR)/test-geometry
PIXEL_BIN := $(BUILD_DIR)/test-pixels
SAVE_BIN := $(BUILD_DIR)/test-save
EDITOR_BIN := $(BUILD_DIR)/test-editor
GTK_TEST_BIN := $(BUILD_DIR)/test-gtk-text
SANITIZE_EDITOR_BIN := $(SANITIZE_DIR)/test-editor
SANITIZE_GTK_TEST_BIN := $(SANITIZE_DIR)/test-gtk-text
SANITIZE_TEST_BIN := $(SANITIZE_DIR)/test-geometry
SANITIZE_PIXEL_BIN := $(SANITIZE_DIR)/test-pixels
SANITIZE_SAVE_BIN := $(SANITIZE_DIR)/test-save
PIXBUF_CFLAGS := $(shell $(PKG_CONFIG) --cflags gdk-pixbuf-2.0)
PIXBUF_LIBS := $(shell $(PKG_CONFIG) --libs gdk-pixbuf-2.0)
GIO_LIBS := $(shell $(PKG_CONFIG) --libs gio-2.0)
CAIRO_CFLAGS := $(shell $(PKG_CONFIG) --cflags cairo)
CAIRO_LIBS := $(shell $(PKG_CONFIG) --libs cairo)
PANGOCAIRO_CFLAGS := $(shell $(PKG_CONFIG) --cflags pangocairo)
PANGOCAIRO_LIBS := $(shell $(PKG_CONFIG) --libs pangocairo)
GTK_TEST_SRCS := tests/test-gtk-text.c $(COMMON_SRCS) src/core/eog-editor-sheet.c src/tools/line/eog-editor-line.c src/tools/rect/eog-editor-rect.c src/tools/ellipse/eog-editor-ellipse.c src/tools/pencil/eog-editor-pencil.c src/tools/text/eog-editor-text.c

PEAS_LIB := /usr/lib/x86_64-linux-gnu/libpeas-1.0.so.0
HANDY_LIB := /usr/lib/x86_64-linux-gnu/libhandy-1.so.0
EOG_LIB_DIR := /usr/lib/x86_64-linux-gnu/eog

DATA_HOME := $(if $(XDG_DATA_HOME),$(XDG_DATA_HOME),$(HOME)/.local/share)
PLUGIN_DIR := $(DATA_HOME)/eog/plugins/editor
IMAGE ?=

CFLAGS ?= -O2
CFLAGS += -Wall -Wextra -Wmissing-prototypes -fPIC $(GTK_CFLAGS) $(INCLUDES)
LDFLAGS := -shared -s -Wl,-z,defs -Wl,-z,relro -Wl,-z,now -Wl,--as-needed -Wl,--no-undefined
DEBUG_CFLAGS := -g3 -O0 -fno-omit-frame-pointer -Wall -Wextra -Wmissing-prototypes -fPIC $(GTK_CFLAGS) $(INCLUDES)
DEBUG_LDFLAGS := -shared -Wl,-z,defs -Wl,-z,relro -Wl,-z,now -Wl,--as-needed -Wl,--no-undefined
SANITIZE_CFLAGS := -g3 -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -Wall -Wextra -Wmissing-prototypes -fPIC $(GTK_CFLAGS) $(INCLUDES)
SANITIZE_LDFLAGS := -shared -fsanitize=address,undefined -Wl,-z,defs -Wl,-z,relro -Wl,-z,now -Wl,--as-needed -Wl,--no-undefined
TEST_CFLAGS := -O2 -Wall -Wextra -Wmissing-prototypes $(INCLUDES)
SANITIZE_TEST_CFLAGS := -g3 -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -Wall -Wextra -Wmissing-prototypes $(INCLUDES)
EDITOR_TEST_SRCS := tests/test-editor.c $(COMMON_SRCS) src/export/eog-crop-save.c src/preferences/eog-editor-prefs.c src/rendering/eog-editor-compose.c src/rendering/eog-editor-icons.c src/rendering/eog-editor-sample.c src/core/eog-editor-sheet.c src/core/eog-editor-tools.c src/tools/line/eog-editor-line.c src/tools/rect/eog-editor-rect.c src/tools/ellipse/eog-editor-ellipse.c src/tools/pencil/eog-editor-pencil.c src/tools/text/eog-editor-text.c

.DEFAULT_GOAL := all
.PHONY: all build dist test check debug sanitize sanitize-test test-gtk sanitize-test-gtk install run uninstall clean help

all: dist

build: dist

help:
	@echo "Editor plugin"
	@echo ""
	@echo "  make              Build libeditor.so and write ../dist/editor/"
	@echo "  make build        Same as make"
	@echo "  make test         Run geometry, pixel, save, and editor tests without opening Eye of GNOME"
	@echo "  make check        Run the tests, then verify peas_register_types and no RPATH"
	@echo "  make debug        Build an unstripped debug plugin into build/debug/ (not dist/)"
	@echo "  make sanitize     Build AddressSanitizer/UBSan plugin and tests into build/sanitize/"
	@echo "  make sanitize-test  Build sanitize artifacts and run the automated tests under them"
	@echo "  make test-gtk     Build optional GTK font-selector tests (set EOG_EDITOR_RUN_GTK_TESTS=1 to execute)"
	@echo "  make sanitize-test-gtk  Build sanitized GTK tests (opt-in execution via EOG_EDITOR_RUN_GTK_TESTS=1)"
	@echo "  make install      Copy ../dist/editor/ to $(PLUGIN_DIR)"
	@echo "  make run          Install, then start Eye of GNOME"
	@echo "  make run IMAGE=f  Install, then open f in Eye of GNOME"
	@echo "  make uninstall    Remove $(PLUGIN_DIR)"
	@echo "  make clean        Remove editor/build and ../dist/editor"
	@echo "  make help         Show this list"
	@echo ""
	@echo "Quit Image Viewer before install or uninstall if it is already open."
	@echo "Debug and sanitize outputs stay under editor/build/ and never replace dist/editor/."

$(TARGET): $(PLUGIN_SRCS) src/ui/eog-editor-interaction.inc src/ui/eog-editor-rect.inc src/ui/eog-editor-ellipse.inc src/ui/eog-editor-pencil.inc src/ui/eog-editor-text.inc
	mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -o $@ $(PLUGIN_SRCS) $(LDFLAGS) $(GTK_LIBS) \
		$(PEAS_LIB) $(HANDY_LIB) -L$(EOG_LIB_DIR) -leog -lm

$(DEBUG_TARGET): $(PLUGIN_SRCS) src/ui/eog-editor-interaction.inc src/ui/eog-editor-rect.inc src/ui/eog-editor-ellipse.inc src/ui/eog-editor-pencil.inc src/ui/eog-editor-text.inc
	mkdir -p $(DEBUG_DIR)
	$(CC) $(DEBUG_CFLAGS) -o $@ $(PLUGIN_SRCS) $(DEBUG_LDFLAGS) $(GTK_LIBS) \
		$(PEAS_LIB) $(HANDY_LIB) -L$(EOG_LIB_DIR) -leog -lm
	cp -f editor.plugin $(DEBUG_DIR)/editor.plugin

debug: $(DEBUG_TARGET)
	@echo "debug: $(DEBUG_TARGET) (symbols preserved, not installed)"

$(SANITIZE_TARGET): $(PLUGIN_SRCS) src/ui/eog-editor-interaction.inc src/ui/eog-editor-rect.inc src/ui/eog-editor-ellipse.inc src/ui/eog-editor-pencil.inc src/ui/eog-editor-text.inc
	mkdir -p $(SANITIZE_DIR)
	$(CC) $(SANITIZE_CFLAGS) -o $@ $(PLUGIN_SRCS) $(SANITIZE_LDFLAGS) $(GTK_LIBS) \
		$(PEAS_LIB) $(HANDY_LIB) -L$(EOG_LIB_DIR) -leog -lm
	cp -f editor.plugin $(SANITIZE_DIR)/editor.plugin

$(TEST_BIN): tests/test-geometry.c $(COMMON_SRCS)
	mkdir -p $(BUILD_DIR)
	$(CC) $(TEST_CFLAGS) -o $@ tests/test-geometry.c $(COMMON_SRCS) -lm

$(PIXEL_BIN): tests/test-pixels.c $(COMMON_SRCS)
	mkdir -p $(BUILD_DIR)
	$(CC) $(TEST_CFLAGS) $(PIXBUF_CFLAGS) -o $@ tests/test-pixels.c $(COMMON_SRCS) $(PIXBUF_LIBS) -lm

$(SAVE_BIN): tests/test-save.c $(COMMON_SRCS) src/export/eog-crop-save.c src/preferences/eog-editor-prefs.c
	mkdir -p $(BUILD_DIR)
	$(CC) $(TEST_CFLAGS) $(PIXBUF_CFLAGS) -o $@ tests/test-save.c $(COMMON_SRCS) src/export/eog-crop-save.c src/preferences/eog-editor-prefs.c $(PIXBUF_LIBS) $(GIO_LIBS) -lm

$(EDITOR_BIN): $(EDITOR_TEST_SRCS)
	mkdir -p $(BUILD_DIR)
	$(CC) $(TEST_CFLAGS) $(PIXBUF_CFLAGS) $(CAIRO_CFLAGS) $(PANGOCAIRO_CFLAGS) -o $@ $(EDITOR_TEST_SRCS) $(PIXBUF_LIBS) $(GIO_LIBS) $(CAIRO_LIBS) $(PANGOCAIRO_LIBS) -lm

$(GTK_TEST_BIN): $(GTK_TEST_SRCS)
	mkdir -p $(BUILD_DIR)
	$(CC) $(TEST_CFLAGS) $(GTK_CFLAGS) $(PIXBUF_CFLAGS) $(CAIRO_CFLAGS) $(PANGOCAIRO_CFLAGS) -o $@ $(GTK_TEST_SRCS) $(GTK_LIBS) $(PIXBUF_LIBS) $(GIO_LIBS) $(CAIRO_LIBS) $(PANGOCAIRO_LIBS) -lm

$(SANITIZE_TEST_BIN): tests/test-geometry.c $(COMMON_SRCS)
	mkdir -p $(SANITIZE_DIR)
	$(CC) $(SANITIZE_TEST_CFLAGS) -o $@ tests/test-geometry.c $(COMMON_SRCS) -lm

$(SANITIZE_PIXEL_BIN): tests/test-pixels.c $(COMMON_SRCS)
	mkdir -p $(SANITIZE_DIR)
	$(CC) $(SANITIZE_TEST_CFLAGS) $(PIXBUF_CFLAGS) -o $@ tests/test-pixels.c $(COMMON_SRCS) $(PIXBUF_LIBS) -lm

$(SANITIZE_SAVE_BIN): tests/test-save.c $(COMMON_SRCS) src/export/eog-crop-save.c src/preferences/eog-editor-prefs.c
	mkdir -p $(SANITIZE_DIR)
	$(CC) $(SANITIZE_TEST_CFLAGS) $(PIXBUF_CFLAGS) -o $@ tests/test-save.c $(COMMON_SRCS) src/export/eog-crop-save.c src/preferences/eog-editor-prefs.c $(PIXBUF_LIBS) $(GIO_LIBS) -lm

$(SANITIZE_EDITOR_BIN): $(EDITOR_TEST_SRCS)
	mkdir -p $(SANITIZE_DIR)
	$(CC) $(SANITIZE_TEST_CFLAGS) $(PIXBUF_CFLAGS) $(CAIRO_CFLAGS) $(PANGOCAIRO_CFLAGS) -o $@ $(EDITOR_TEST_SRCS) $(PIXBUF_LIBS) $(GIO_LIBS) $(CAIRO_LIBS) $(PANGOCAIRO_LIBS) -lm

$(SANITIZE_GTK_TEST_BIN): $(GTK_TEST_SRCS)
	mkdir -p $(SANITIZE_DIR)
	$(CC) $(SANITIZE_TEST_CFLAGS) $(GTK_CFLAGS) $(PIXBUF_CFLAGS) $(CAIRO_CFLAGS) $(PANGOCAIRO_CFLAGS) -o $@ $(GTK_TEST_SRCS) $(GTK_LIBS) $(PIXBUF_LIBS) $(GIO_LIBS) $(CAIRO_LIBS) $(PANGOCAIRO_LIBS) -lm

sanitize: $(SANITIZE_TARGET) $(SANITIZE_TEST_BIN) $(SANITIZE_PIXEL_BIN) $(SANITIZE_SAVE_BIN) $(SANITIZE_EDITOR_BIN)
	@echo "sanitize: artifacts in $(SANITIZE_DIR)/ (not installed, not copied to dist/)"

sanitize-test: sanitize
	$(SANITIZE_TEST_BIN)
	$(SANITIZE_PIXEL_BIN)
	$(SANITIZE_SAVE_BIN)
	LSAN_OPTIONS=suppressions=$(CURDIR)/tests/lsan-suppressions.txt:print_suppressions=0 $(SANITIZE_EDITOR_BIN)

test-gtk: $(GTK_TEST_BIN)
	@echo "test-gtk: $(GTK_TEST_BIN)"
	@$(GTK_TEST_BIN)

sanitize-test-gtk: $(SANITIZE_GTK_TEST_BIN)
	@echo "sanitize-test-gtk: $(SANITIZE_GTK_TEST_BIN)"
	@LSAN_OPTIONS=suppressions=$(CURDIR)/tests/lsan-suppressions.txt:print_suppressions=0 $(SANITIZE_GTK_TEST_BIN)

test: $(TEST_BIN) $(PIXEL_BIN) $(SAVE_BIN) $(EDITOR_BIN)
	$(TEST_BIN)
	$(PIXEL_BIN)
	$(SAVE_BIN)
	$(EDITOR_BIN)

dist: $(TARGET) editor.plugin
	mkdir -p $(DIST_DIR)
	cp -f $(TARGET) $(DIST_DIR)/libeditor.so
	cp -f editor.plugin $(DIST_DIR)/editor.plugin

check: test dist
	@test -f $(DIST_DIR)/libeditor.so
	@test -f $(DIST_DIR)/editor.plugin
	@readelf -Ws $(DIST_DIR)/libeditor.so | grep -q ' peas_register_types'
	@if readelf -d $(DIST_DIR)/libeditor.so | grep -Eq 'RPATH|RUNPATH'; then \
		echo "error: libeditor.so has an unexpected runtime search path"; \
		exit 1; \
	fi
	@if readelf -d $(DIST_DIR)/libeditor.so | grep -qi 'asan\|ubsan\|lsan'; then \
		echo "error: release libeditor.so links a sanitizer runtime"; \
		exit 1; \
	fi
	@echo "check: libeditor.so exports peas_register_types and has no RPATH, RUNPATH, or sanitizer runtime"

install: dist
	mkdir -p $(PLUGIN_DIR)
	cp -f $(DIST_DIR)/libeditor.so $(DIST_DIR)/editor.plugin $(PLUGIN_DIR)/
	@echo "Installed to $(PLUGIN_DIR)"
	@echo "Disable Crop, then enable Editor in Image Viewer preferences."

run: install
	eog $(IMAGE)

uninstall:
	rm -rf $(PLUGIN_DIR)
	@echo "Removed $(PLUGIN_DIR)"

clean:
	rm -rf $(BUILD_DIR) $(DIST_DIR)
