# Compiler and flags
CC = clang
CFLAGS = -fsanitize=address -fsanitize=undefined -Wall -Wextra -Werror -pedantic -std=c17 -g
LDFLAGS = 

# Directories
SRC_DIR = src
BIN_DIR = bin

# Targets
TARGETS = $(BIN_DIR)/server $(BIN_DIR)/client

# Default rule
all: $(BIN_DIR) $(TARGETS)

# Create bin directory
$(BIN_DIR):
	mkdir -p $(BIN_DIR)

# Build server
$(BIN_DIR)/server: $(SRC_DIR)/server.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Build client
$(BIN_DIR)/client: $(SRC_DIR)/client.c
	$(CC) $(CFLAGS) -o $@ $< $(LDFLAGS)

# Clean build artifacts
clean:
	rm -rf $(BIN_DIR)

# Run server (for quick testing)
run-server: $(BIN_DIR)/server
	./$(BIN_DIR)/server

# Run client (in separate terminal)
run-client: $(BIN_DIR)/client
	./$(BIN_DIR)/client localhost


.PHONY: all clean run-server run-client
