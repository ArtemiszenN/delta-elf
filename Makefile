TOOLS := delf-compress delf-extract delf-verify
.PHONY: all build $(TOOLS)
all: $(TOOLS)

build:
	cmake -S . -B build -DCMAKE_BUILD_TYPE=Release $(CMAKE_ARGS)
	cmake --build build --parallel 4 --target $(TOOLS)

$(TOOLS): build
	cmake -E copy_if_different build/$@ $@

ifneq ($(wildcard tests/test.sh),)
.PHONY: test
test: all
	sh tests/test.sh
endif
