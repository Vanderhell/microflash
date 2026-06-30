CC      ?= cc
CPPFLAGS ?=
CFLAGS  ?=
LDFLAGS ?=
LDLIBS  ?=
WARNFLAGS := -std=c99 -Wall -Wextra -Wpedantic -Werror
INCLUDES := -I../include
SRC     := ../src/mflash.c
TESTS   := test_all.c
RM      ?= rm -f

.PHONY: all clean

all: test_all
	@./test_all

test_all: $(TESTS) $(SRC) ../include/mflash.h
	$(CC) $(CPPFLAGS) $(WARNFLAGS) $(CFLAGS) $(INCLUDES) $(SRC) $(TESTS) $(LDFLAGS) $(LDLIBS) -o $@

clean:
	$(RM) test_all test_all.exe
