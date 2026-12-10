CC      := gcc
CFLAGS  := -std=c11 -Wall -Wextra -Wpedantic -O2 -Iinclude
LDFLAGS := -lcurl -lcjson -lsqlite3

TARGET  := api-client-IMSLP
BUILD   := build

SRCS    := src/main.c \
           src/input.c \
           src/http.c \
           src/schema.c \
           src/db.c

OBJS    := $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

$(BUILD)/%.o: src/%.c
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

test: $(TARGET)
	@chmod +x tests/run_tests.sh
	@./tests/run_tests.sh

clean:
	rm -rf $(BUILD) $(TARGET) *.db
