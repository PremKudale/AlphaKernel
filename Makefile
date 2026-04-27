# ============================================================================
# Makefile — Algorithmic Trading Engine v2.0
# ============================================================================

CC       = gcc
CFLAGS   = -Wall -Wextra -O2 -std=c99 -I. -Iinclude
LDFLAGS  = -lm
DBG      = -g -DDEBUG

# On Windows (MinGW), we don't need -lm but it doesn't hurt
ifdef OS
    # Windows detected
    RM      = del /Q /F
    RMDIR   = rmdir /S /Q
    MKDIR   = if not exist "$1" mkdir "$1"
    EXE     = .exe
    LDFLAGS =
else
    RM      = rm -f
    RMDIR   = rm -rf
    MKDIR   = mkdir -p
    EXE     =
    LDFLAGS = -lm
endif

# Directories
OBJ_DIR = obj
BIN_DIR = bin

# Target
TARGET = $(BIN_DIR)/trading_engine$(EXE)

# Source files — existing (root level)
SRC_ROOT = data_structures.c market_data.c indicators.c strategies.c portfolio_optimizer.c

# Source files — new modules
SRC_NEW  = src/main.c \
           src/core/memory_pool.c \
           src/engine/order.c \
           src/engine/order_book.c \
           src/engine/matching_engine.c \
           src/risk/risk_manager.c \
           src/execution/execution_engine.c \
           src/backtest/backtest_engine.c \
           src/utils/logger.c \
           src/utils/timing.c

ALL_SRC = $(SRC_ROOT) $(SRC_NEW)

# Object files (flatten into obj/)
OBJ_ROOT = $(SRC_ROOT:%.c=$(OBJ_DIR)/%.o)
OBJ_NEW  = $(OBJ_DIR)/main.o \
            $(OBJ_DIR)/memory_pool.o \
            $(OBJ_DIR)/order.o \
            $(OBJ_DIR)/order_book.o \
            $(OBJ_DIR)/matching_engine.o \
            $(OBJ_DIR)/risk_manager.o \
            $(OBJ_DIR)/execution_engine.o \
            $(OBJ_DIR)/backtest_engine.o \
            $(OBJ_DIR)/logger.o \
            $(OBJ_DIR)/timing.o

ALL_OBJ = $(OBJ_ROOT) $(OBJ_NEW)

# Test
TEST_SRC = tests/test_runner.c
TEST_OBJ = $(OBJ_DIR)/test_runner.o
TEST_BIN = $(BIN_DIR)/test_runner$(EXE)
# For tests, we need all objects except main.o
TEST_LINK_OBJ = $(filter-out $(OBJ_DIR)/main.o, $(ALL_OBJ)) $(TEST_OBJ)

# ============================================================================
# Build Rules
# ============================================================================

.PHONY: all clean dirs run test debug help

all: dirs $(TARGET)
	@echo ""
	@echo "  Build complete: $(TARGET)"
	@echo ""

dirs:
	@mkdir -p $(OBJ_DIR) $(BIN_DIR) data

# Link
$(TARGET): $(ALL_OBJ)
	@echo "  Linking..."
	$(CC) $(ALL_OBJ) -o $(TARGET) $(LDFLAGS)

# --- Root-level sources ---
$(OBJ_DIR)/%.o: %.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

# --- New module sources ---
$(OBJ_DIR)/main.o: src/main.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/memory_pool.o: src/core/memory_pool.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/order.o: src/engine/order.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/order_book.o: src/engine/order_book.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/matching_engine.o: src/engine/matching_engine.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/risk_manager.o: src/risk/risk_manager.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/execution_engine.o: src/execution/execution_engine.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/backtest_engine.o: src/backtest/backtest_engine.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/logger.o: src/utils/logger.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

$(OBJ_DIR)/timing.o: src/utils/timing.c
	@echo "  CC  $<"
	$(CC) $(CFLAGS) -c $< -o $@

# --- Tests ---
test: dirs $(TEST_BIN)
	@echo "  Running tests..."
	@./$(TEST_BIN)

$(TEST_BIN): $(TEST_LINK_OBJ)
	$(CC) $(TEST_LINK_OBJ) -o $(TEST_BIN) $(LDFLAGS)

$(OBJ_DIR)/test_runner.o: tests/test_runner.c
	$(CC) $(CFLAGS) -c $< -o $@

# --- Shortcuts ---
run: all
	@./$(TARGET)

clean:
	@echo "  Cleaning..."
	$(RMDIR) $(OBJ_DIR) $(BIN_DIR)
	@echo "  Done."

debug: CFLAGS += $(DBG)
debug: all

help:
	@echo ""
	@echo "  Algorithmic Trading Engine v2.0 — Build System"
	@echo ""
	@echo "  Targets:"
	@echo "    make          Build the engine"
	@echo "    make run      Build and run"
	@echo "    make test     Build and run unit tests"
	@echo "    make debug    Build with debug symbols"
	@echo "    make clean    Remove build artifacts"
	@echo ""