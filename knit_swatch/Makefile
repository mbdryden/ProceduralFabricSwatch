# Linux / macOS build. Windows: open knit_swatch.sln (VS 2026, x64).
#   make          viewer (needs GLFW + pkg-config)
#   make check    yarn-yarn intersection test on the stitch templates (no GLFW needed)
#   make tune     re-run the template tuner
#   make obj PATTERN=patterns/rib2x2.txt OUT=swatch.obj    export a mesh for Blender/MeshLab
CXX ?= c++
PKG_CONFIG ?= pkg-config
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra
CXXFLAGS += -pthread   # plied yarn contact shading runs on all cores
CPPFLAGS += -Isrc $(shell $(PKG_CONFIG) --cflags glfw3 2>/dev/null)
LDLIBS += $(shell $(PKG_CONFIG) --libs glfw3 2>/dev/null)
BUILD_DIR := build/unix
CORE := src/bspline.cpp src/tube.cpp src/stitch.cpp src/pattern.cpp src/swatch.cpp src/check.cpp src/plied_yarn.cpp
PATTERN ?= patterns/rib2x2.txt
OUT ?= swatch.obj

.PHONY: all check tune obj clean
all: knit_swatch

knit_swatch: $(CORE) src/main.cpp | $(BUILD_DIR)
	@$(PKG_CONFIG) --exists glfw3 || { echo "Install GLFW development files and pkg-config (see README.txt)."; exit 1; }
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CORE) src/main.cpp $(LDFLAGS) $(LDLIBS) -o $@

$(BUILD_DIR)/check_geometry: tests/check_geometry.cpp $(CORE) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@
$(BUILD_DIR)/tune_template: tests/tune_template.cpp $(CORE) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@
$(BUILD_DIR)/swatch_obj: tools/swatch_obj.cpp $(CORE) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

check: $(BUILD_DIR)/check_geometry
	$(BUILD_DIR)/check_geometry
tune: $(BUILD_DIR)/tune_template
	$(BUILD_DIR)/tune_template
obj: $(BUILD_DIR)/swatch_obj
	$(BUILD_DIR)/swatch_obj $(PATTERN) $(OUT)

$(BUILD_DIR):
	mkdir -p $@
clean:
	rm -rf build knit_swatch
