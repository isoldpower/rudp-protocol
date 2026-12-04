BUILD_DIR ?= build
SOURCE_DIR ?= .
CPP_COMPILER ?= g++
C_COMPILER ?= gcc
BUILD_TYPE ?= Debug
CLEAN ?= 0
PRESERVE ?= 0


compile: ## Build from SOURCE_DIR to BUILD_DIR using specified options;
	if test "$(CLEAN)" -eq "1" && test -d "$(BUILD_DIR)"; then rm -rf "$(BUILD_DIR)"; fi
	cmake -B "$(BUILD_DIR)" -S "$(SOURCE_DIR)" -G "Ninja Multi-Config" \
		-DCMAKE_CXX_COMPILER="$(CPP_COMPILER)" \
		-DCMAKE_C_COMPILER="$(C_COMPILER)" \
		-DCMAKE_BUILD_TYPE="$(BUILD_TYPE)" \
		$(if $(filter Debug,$(BUILD_TYPE)),-DBUILD_TESTING=ON,-DBUILD_TESTING=OFF) \
		$(EXTRA_CMAKE_FLAGS)
	
	cmake --build "$(BUILD_DIR)" --config "$(BUILD_TYPE)"

rebuild: ## Recompile from scratch;
	$(MAKE) compile CLEAN=1

compile-debug: ## Recompile Debug build into BUILD_DIR from changed indexes;
	$(MAKE) compile CLEAN=0 BUILD_TYPE=Debug
compile-release: ## Recompile Release build into BUILD_DIR from changed indexes;
	$(MAKE) compile CLEAN=0 BUILD_TYPE=Release
compile-asan: ## Recompile Debug build with ASAN into BUILD_DIR from changed indexes;
	$(MAKE) compile CLEAN=0 BUILD_TYPE=Debug EXTRA_CMAKE_FLAGS="-DENABLE_ASAN=ON"

rebuild-debug: ## Recompile Debug build into BUILD_DIR from scratch;
	$(MAKE) compile CLEAN=1 BUILD_TYPE=Debug
rebuild-release: ## Recompile Release build into BUILD_DIR from scratch;
	$(MAKE) compile CLEAN=1 BUILD_TYPE=Release
rebuild-asan: ## Recompile with Address Sanitizer into BUILD_DIR from scratch;
	$(MAKE) compile CLEAN=1 BUILD_TYPE=Debug EXTRA_CMAKE_FLAGS="-DENABLE_ASAN=ON"

test: ## Run test tasks (optionally recompile beforehand); 
	if test "$(PRESERVE)" -eq "0"; then $(MAKE) rebuild-debug; fi
	GTEST_COLOR=1 ctest --test-dir "$(BUILD_DIR)" --build-config "Debug" --output-on-failure
test-asan: ## Run test tasks with Adress Sanitizer (optionally recompile beforehand);
	if test "$(PRESERVE)" -eq "0"; then $(MAKE) rebuild-asan; fi
	GTEST_COLOR=1 ctest --test-dir "$(BUILD_DIR)" --build-config "Debug" --output-on-failure

help: ## Show this help message
	@grep -hE '^[A-Za-z0-9_ -]+?:.*##.*$$' $(MAKEFILE_LIST) | sort | awk 'BEGIN {FS = ":.*?## "}; {printf "\033[36m%-20s\033[0m %s\n", $$1, $$2}'


.DEFAULT_GOAL := help


.PHONY: help compile rebuild compile-debug compile-release compile-asan rebuild-debug rebuild-release rebuild-asan test test-asan
