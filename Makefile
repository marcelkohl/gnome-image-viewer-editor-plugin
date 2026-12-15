# Image Viewer Plugins
#
# Targets are implemented in editor/Makefile. From this directory:
#
#   make              build the Editor plugin into dist/editor/
#   make help         list every target
#   make check        rebuild and verify the shared library
#   make install      copy dist/editor/ into the per-user EOG plugin folder
#   make run          install, then start Eye of GNOME
#   make uninstall    remove the per-user Editor copy
#   make clean        delete build output and dist/editor/

.DEFAULT_GOAL := build

.PHONY: build help all dist test check install run uninstall clean

build help all dist test check install run uninstall clean:
	$(MAKE) -C editor $@
