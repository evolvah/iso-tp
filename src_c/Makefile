CC := gcc
CFLAGS := -std=c99 -O2 -I.

SRCS := iso_tp.c
TEST_SRCS := ../test_c/test_iso_tp.c

all: unit-tests-c

unit-tests-c: $(SRCS) $(TEST_SRCS)
	$(CC) $(CFLAGS) -o unit-tests-c $(SRCS) $(TEST_SRCS)

clean:
	rm -f unit-tests-c

.PHONY: all clean
