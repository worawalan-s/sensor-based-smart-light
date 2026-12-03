CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -pedantic

TEST_BINARY := build/test_smart_light_controller
CONTROLLER_INCLUDE := build/smart_light_controller_under_test.inc

.PHONY: all test clean

all: test

$(CONTROLLER_INCLUDE): ../Core/Src/main.c
	@mkdir -p $(dir $@)
	awk '/SMART_LIGHT_CONTROLLER_TYPES_BEGIN/{copy=1;next} \
	     /SMART_LIGHT_CONTROLLER_TYPES_END/{copy=0;next} \
	     /SMART_LIGHT_CONTROLLER_FUNCTIONS_BEGIN/{copy=1;next} \
	     /SMART_LIGHT_CONTROLLER_FUNCTIONS_END/{copy=0;next} \
	     copy {print}' $< > $@

$(TEST_BINARY): test_smart_light_controller.c $(CONTROLLER_INCLUDE)
	$(CC) $(CFLAGS) -Ibuild $< -o $@

test: $(TEST_BINARY)
	./$(TEST_BINARY)

clean:
	$(RM) -r build
