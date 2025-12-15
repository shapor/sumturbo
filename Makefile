# SumTurbo Benchmark - Makefile
# Compares performance of summing Apache log bytes across languages

CC = gcc
CXX = g++
CFLAGS = -O3 -march=native -Wall
CXXFLAGS = -O3 -march=native -Wall -std=c++17
LDFLAGS =

# Directories
IMPL_DIR = implementations
OUT_DIR = out
DATA_DIR = data
RESULTS_DIR = results

# Source files
C_NAIVE = $(IMPL_DIR)/sum_naive.c
C_OPT = $(IMPL_DIR)/sum_optimized.c
C_PGO = $(IMPL_DIR)/sum_pgo.c
CPP_SRC = $(IMPL_DIR)/sum.cpp
JAVA_SRC = $(IMPL_DIR)/Sum.java
ASM_SCALAR = $(IMPL_DIR)/sum_scalar.S
ASM_SIMD = $(IMPL_DIR)/sum_simd.S
ASM_DRIVER = $(IMPL_DIR)/sum_asm.c

# Build targets
C_NAIVE_BIN = $(OUT_DIR)/sum_naive
C_OPT_BIN = $(OUT_DIR)/sum_optimized
C_PGO_BIN = $(OUT_DIR)/sum_pgo
CPP_BIN = $(OUT_DIR)/sum_cpp
ASM_SCALAR_BIN = $(OUT_DIR)/sum_asm_scalar
ASM_SIMD_BIN = $(OUT_DIR)/sum_asm_simd

.PHONY: all build build-pgo generate benchmark report clean help

all: build

help:
	@echo "SumTurbo Benchmark"
	@echo ""
	@echo "Targets:"
	@echo "  make build      - Compile all implementations"
	@echo "  make build-pgo  - Build C with Profile-Guided Optimization"
	@echo "  make generate   - Generate test data files"
	@echo "  make benchmark  - Run all benchmarks"
	@echo "  make report     - Generate charts and summary"
	@echo "  make clean      - Remove build artifacts"
	@echo ""

$(OUT_DIR):
	mkdir -p $(OUT_DIR)

# C Naive
$(C_NAIVE_BIN): $(C_NAIVE) | $(OUT_DIR)
	$(CC) $(CFLAGS) -o $@ $<

# C Optimized
$(C_OPT_BIN): $(C_OPT) | $(OUT_DIR)
	$(CC) $(CFLAGS) -o $@ $<

# C++
$(CPP_BIN): $(CPP_SRC) | $(OUT_DIR)
	$(CXX) $(CXXFLAGS) -o $@ $<

# Java
$(OUT_DIR)/Sum.class: $(JAVA_SRC) | $(OUT_DIR)
	javac -d $(OUT_DIR) $<

# Assembly - Scalar
$(ASM_SCALAR_BIN): $(ASM_DRIVER) $(ASM_SCALAR) | $(OUT_DIR)
	$(CC) $(CFLAGS) -DUSE_SCALAR_ASM -o $@ $^

# Assembly - SIMD
$(ASM_SIMD_BIN): $(ASM_DRIVER) $(ASM_SIMD) | $(OUT_DIR)
	$(CC) $(CFLAGS) -DUSE_SIMD_ASM -o $@ $^

# Standard build (no PGO)
build: $(OUT_DIR) $(C_NAIVE_BIN) $(C_OPT_BIN) $(CPP_BIN) $(OUT_DIR)/Sum.class $(ASM_SCALAR_BIN) $(ASM_SIMD_BIN)
	@echo "Build complete."

# PGO Build (three-phase)
build-pgo: $(C_PGO) | $(OUT_DIR)
	@echo "Phase 1: Building with instrumentation..."
	$(CC) $(CFLAGS) -fprofile-generate -o $(C_PGO_BIN)_instrumented $<
	@echo "Phase 2: Generating profile data..."
	@if [ -f $(DATA_DIR)/test_10mb.txt ]; then \
		$(C_PGO_BIN)_instrumented $(DATA_DIR)/test_10mb.txt > /dev/null; \
	else \
		echo "Warning: test_10mb.txt not found. Run 'make generate' first."; \
		exit 1; \
	fi
	@echo "Phase 3: Building with profile optimization..."
	$(CC) $(CFLAGS) -fprofile-use -o $(C_PGO_BIN) $<
	rm -f $(C_PGO_BIN)_instrumented *.gcda
	@echo "PGO build complete."

# Generate test data
generate:
	@echo "Generating test data..."
	python3 tools/generate_testdata.py
	@echo "Test data generation complete."

# Run benchmarks
benchmark: build
	@echo "Running benchmarks..."
	python3 tools/benchmark.py
	@echo "Benchmarks complete."

# Generate report
report:
	@echo "Generating report..."
	python3 tools/report.py
	@echo "Report generation complete."

# Clean build artifacts
clean:
	rm -rf $(OUT_DIR)
	rm -f *.gcda *.gcno
	rm -f $(RESULTS_DIR)/benchmark.csv
	rm -rf $(RESULTS_DIR)/charts/*
	@echo "Clean complete."

# Clean everything including test data
distclean: clean
	rm -f $(DATA_DIR)/*.txt
	@echo "Full clean complete."
