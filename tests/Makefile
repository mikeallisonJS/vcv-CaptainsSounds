# Host-only unit tests: the DBug protocol and the Rack-free kernels. They don't need the Rack SDK.
#   make -C tests        build and run, with AddressSanitizer and UBSan
#   make -C tests SANITIZE=   build and run without sanitizers
TEST_CXX ?= c++
SANITIZE ?= -fsanitize=address,undefined -fno-sanitize-recover=all
TEST_FLAGS := -std=c++17 -g -O1 -Wall -Wextra -Werror -I../src $(SANITIZE)

BUILD := ../build/tests
TESTS := test_dbug test_vbno test_dip

# Rebuilt on every run (small files), so a build with other SANITIZE/TEST_CXX settings is never reused.
.PHONY: test clean FORCE
test: $(addprefix $(BUILD)/,$(TESTS))
	@set -e; for t in $(TESTS); do echo "$$t:"; $(BUILD)/$$t; done
	@# The example plugin must carry the header verbatim, as a third-party plugin would.
	cmp ../src/DBugProtocol.hpp ../examples/dbug-sender/src/DBugProtocol.hpp

$(BUILD)/%: %.cpp FORCE
	mkdir -p $(BUILD)
	$(TEST_CXX) $(TEST_FLAGS) -o $@ $<

clean:
	rm -rf $(BUILD)

FORCE:
