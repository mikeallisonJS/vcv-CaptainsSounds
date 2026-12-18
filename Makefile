# Rack SDK location.
# The VCV Library cross-compiles every platform on GNU/Linux and sets RACK_DIR to
# the SDK for the target platform, so nothing here may depend on the host OS.
# Without RACK_DIR, use ./Rack-SDK if present, otherwise the standard ../.. (plugin
# checked out inside Rack/plugins).
ifneq (,$(wildcard Rack-SDK/plugin.mk))
RACK_DIR ?= Rack-SDK
endif
RACK_DIR ?= ../..

# FLAGS will be passed to both the C and C++ compiler
FLAGS +=
CFLAGS +=
CXXFLAGS += -std=c++17

# Careful about linking to shared libraries, since you can't assume much about the user's environment and library search path.
# Static libraries are fine, but they should be added to this plugin's build system.
LDFLAGS +=

# Add .cpp files to the build
SOURCES += $(wildcard src/*.cpp)

# Add files to the ZIP package when running `make dist`
# The compiled plugin and "plugin.json" are automatically added.
DISTRIBUTABLES += res/*.svg res/**/*.svg res/fonts/nunito/Nunito-Bold.ttf
DISTRIBUTABLES += $(wildcard LICENSE*)

OBJECTS +=

# Dependencies: none. A new one goes in DEPS, downloaded pinned to a commit and checked with $(SHA256).
DEPS +=

# Include the Rack plugin Makefile framework
include $(RACK_DIR)/plugin.mk
