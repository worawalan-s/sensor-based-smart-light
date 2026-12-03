CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -pedantic

TEST_BINARY := build/test_smart_light_controller

.PHONY: all test clean

all: test

$(TEST_BINARY): test_smart_light_controller.c ../Core/Src/smart_light_controller.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -I../Core/Inc $^ -o $@

test: $(TEST_BINARY)
	./$(TEST_BINARY)

clean:
	$(RM) -r build
