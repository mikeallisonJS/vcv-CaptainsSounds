# A standalone Rack 2 plugin that sends to DBug. Build it like any plugin:
#   RACK_DIR=/path/to/Rack-SDK make -C examples/dbug-sender install
RACK_DIR ?= ../../..

# src/DBugProtocol.hpp is a verbatim copy of vcv-CaptainsSounds/src/DBugProtocol.hpp
# (`make -C tests` checks that it stays identical).
CXXFLAGS += -std=c++17

SOURCES += $(wildcard src/*.cpp)
DISTRIBUTABLES += $(wildcard LICENSE*)

include $(RACK_DIR)/plugin.mk
