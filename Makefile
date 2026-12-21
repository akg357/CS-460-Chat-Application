# Many thanks to Job Vranish - see https://spin.atomicobject.com/2016/08/26/makefile-c-projects/

CLIENT := chat_client
SERVER := chat_server

BUILD_DIR := ./build
SRC_DIRS  := ./src

SHARED := $(wildcard src/shared/*.c)
CLIENT_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.c.o,$(wildcard src/client/*.c) $(SHARED))
SERVER_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.c.o,$(wildcard src/server/*.c) $(SHARED))

OBJS := $(sort $(CLIENT_OBJS) $(SERVER_OBJS))
DEPS := $(OBJS:.o=.d)

INC_DIRS  := $(shell find $(SRC_DIRS) -type d)
INC_FLAGS := $(addprefix -I,$(INC_DIRS))

CPPFLAGS := -D_POSIX_C_SOURCE=200809L $(INC_FLAGS) -MMD -MP
LDFLAGS  := -pthread

all: $(BUILD_DIR)/$(CLIENT) $(BUILD_DIR)/$(SERVER)

$(BUILD_DIR)/$(CLIENT): $(CLIENT_OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR)/$(SERVER): $(SERVER_OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

# compile the C files
$(BUILD_DIR)/%.c.o: %.c
	$(MKDIR_P) $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

.PHONY: all clean

clean:
	$(RM) -r $(BUILD_DIR)

-include $(DEPS)

MKDIR_P ?= mkdir -p
