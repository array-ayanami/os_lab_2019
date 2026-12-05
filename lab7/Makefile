CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS += -D_POSIX_C_SOURCE=200809L

BUILD_DIR := build
BIN_DIR := bin

PROGRAMS := tcpserver tcpclient udpserver udpclient

.PHONY: all clean

all: $(addprefix $(BIN_DIR)/,$(PROGRAMS))

$(BUILD_DIR) $(BIN_DIR):
	mkdir -p $@

$(BUILD_DIR)/%.o: src/%.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BIN_DIR)/tcpserver: $(BUILD_DIR)/tcpserver.o | $(BIN_DIR)
	$(CC) $(LDFLAGS) -o $@ $<

$(BIN_DIR)/tcpclient: $(BUILD_DIR)/tcpclient.o | $(BIN_DIR)
	$(CC) $(LDFLAGS) -o $@ $<

$(BIN_DIR)/udpserver: $(BUILD_DIR)/udpserver.o | $(BIN_DIR)
	$(CC) $(LDFLAGS) -o $@ $<

$(BIN_DIR)/udpclient: $(BUILD_DIR)/udpclient.o | $(BIN_DIR)
	$(CC) $(LDFLAGS) -o $@ $<

clean:
	rm -f $(BUILD_DIR)/*.o $(addprefix $(BIN_DIR)/,$(PROGRAMS))
