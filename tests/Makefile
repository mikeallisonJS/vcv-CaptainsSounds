# Host-only unit tests for the DBug protocol; they don't need the Rack SDK.
#   make -C tests        build and run, with AddressSanitizer and UBSan
#   make -C tests SANITIZE=   build and run without sanitizers
TEST_CXX ?= c++
SANITIZE ?= -fsanitize=address,undefined -fno-sanitize-recover=all
TEST_FLAGS := -std=c++17 -g -O1 -Wall -Wextra -Werror -I../src $(SANITIZE)

BUILD := ../build/tests

# Rebuilt on every run (one small file), so a build with other SANITIZE/TEST_CXX settings is never reused.
.PHONY: test clean FORCE
test: $(BUILD)/test_dbug
	$(BUILD)/test_dbug
	@# The example plugin must carry the header verbatim, as a third-party plugin would.
	cmp ../src/DBugProtocol.hpp ../examples/dbug-sender/src/DBugProtocol.hpp

$(BUILD)/test_dbug: FORCE
	mkdir -p $(BUILD)
	$(TEST_CXX) $(TEST_FLAGS) -o $@ test_dbug.cpp

clean:
	rm -rf $(BUILD)

FORCE:
