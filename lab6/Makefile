CC ?= cc
AR ?= ar
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS += -D_POSIX_C_SOURCE=200809L -Isrc
LDLIBS += -pthread

BUILD_DIR := build
BIN_DIR := bin
COMMON_LIB := $(BUILD_DIR)/liblab6common.a

.PHONY: all clean

all: $(BIN_DIR)/client $(BIN_DIR)/server

$(BUILD_DIR) $(BIN_DIR):
	mkdir -p $@

$(BUILD_DIR)/common.o: src/common.c src/common.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(COMMON_LIB): $(BUILD_DIR)/common.o
	$(AR) rcs $@ $<

$(BUILD_DIR)/client.o: src/client.c src/common.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD_DIR)/server.o: src/server.c src/common.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BIN_DIR)/client: $(BUILD_DIR)/client.o $(COMMON_LIB) | $(BIN_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

$(BIN_DIR)/server: $(BUILD_DIR)/server.o $(COMMON_LIB) | $(BIN_DIR)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

clean:
	rm -f $(BUILD_DIR)/*.o $(COMMON_LIB) $(BIN_DIR)/client $(BIN_DIR)/server
