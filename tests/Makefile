CC      ?= cc
CPPFLAGS ?=
CFLAGS  ?=
LDFLAGS ?=
WARNFLAGS := -std=c99 -Wall -Wextra -Wpedantic -Werror
SRC     := ../src/mflash.c
TESTS   := test_all.c
RM      ?= rm -f

.PHONY: all clean

all: test_all
	@./test_all

test_all: $(TESTS) $(SRC) ../include/mflash.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNFLAGS) $(SRC) $(TESTS) $(LDFLAGS) -o $@

clean:
	$(RM) test_all test_all.exe
