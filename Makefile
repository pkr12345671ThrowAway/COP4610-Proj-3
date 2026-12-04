SRC := src
OBJ := obj
BIN := bin
EXECUTABLE:= filesys

SRCS := $(wildcard $(SRC)/*.c)
OBJS := $(patsubst $(SRC)/%.c,$(OBJ)/%.o,$(SRCS))
DEPS := $(OBJS:.o=.d)
INCS := -Iinclude/
DIRS := $(OBJ)/ $(BIN)/
EXEC := $(BIN)/$(EXECUTABLE)

CC := gcc
CFLAGS := -g -Wall -std=c99 $(INCS)
LDFLAGS :=

all: $(EXEC)

$(EXEC): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(EXEC) $(LDFLAGS)

# -MMD -MP: rebuild an object when a header it includes changes
$(OBJ)/%.o: $(SRC)/%.c
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

run: $(EXEC)
	$(EXEC) $(IMAGE)

clean:
	rm -f $(OBJ)/*.o $(OBJ)/*.d $(EXEC)

-include $(DEPS)

$(shell mkdir -p $(DIRS))

.PHONY: run clean all
