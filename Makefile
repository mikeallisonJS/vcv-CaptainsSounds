# Rack SDK location.
# The VCV Library cross-compiles every platform on GNU/Linux and sets RACK_DIR to
# the SDK for the target platform, so nothing here may depend on the host OS.
# Without RACK_DIR, use ./Rack-SDK if present, otherwise the standard ../.. (plugin
# checked out inside Rack/plugins).
ifneq (,$(wildcard Rack-SDK/plugin.mk))
RACK_DIR ?= Rack-SDK
endif
RACK_DIR ?= ../..

# MoogLadders (header-only use), pinned so every build gets the same source.
MOOGLADDERS_COMMIT := fd147415573e723ba102dfc63dc46af0b7fe55b9
MOOGLADDERS_SHA256 := 687351d86579762c57240a1acc7632c33bf8ed51ab9582da8ebbe925936d4873
moogFilters := dep/MoogLadders-$(MOOGLADDERS_COMMIT)/src

# FLAGS will be passed to both the C and C++ compiler
FLAGS += -I$(moogFilters)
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

# Dependencies
DEPS += $(moogFilters)

$(moogFilters):
	cd dep && $(WGET) https://github.com/mikeallisonJS/MoogLadders/archive/$(MOOGLADDERS_COMMIT).zip
	cd dep && $(SHA256) $(MOOGLADDERS_COMMIT).zip $(MOOGLADDERS_SHA256)
	cd dep && $(UNZIP) $(MOOGLADDERS_COMMIT).zip

# Include the Rack plugin Makefile framework
include $(RACK_DIR)/plugin.mk
