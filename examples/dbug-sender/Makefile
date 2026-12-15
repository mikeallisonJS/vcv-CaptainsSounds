# A standalone Rack 2 plugin that sends to DBug. Build it like any plugin:
#   RACK_DIR=/path/to/Rack-SDK make -C examples/dbug-sender install
# Default: this repo checked out inside Rack/plugins/, so the SDK root is four levels up. (In your own plugin, at
# Rack/plugins/<YourPlugin>, it is the usual ../..)
RACK_DIR ?= ../../../..

# src/DBugProtocol.hpp is a verbatim copy of vcv-CaptainsSounds/src/DBugProtocol.hpp
# (`make -C tests` checks that it stays identical).
CXXFLAGS += -std=c++17

SOURCES += $(wildcard src/*.cpp)
DISTRIBUTABLES += $(wildcard LICENSE*)

include $(RACK_DIR)/plugin.mk
