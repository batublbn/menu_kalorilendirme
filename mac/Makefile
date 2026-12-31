CC      := clang
CFLAGS  := -Wall -Wextra -Werror -O2 -std=c11 -Iinclude
TARGET  := menu_kalori
TESTBIN := test_menu_kalori

CORE_SRCS := src/normalize.c src/matcher.c src/ai_client.c src/csv.c
APP_SRCS  := $(CORE_SRCS) src/main.c
TEST_SRCS := $(CORE_SRCS) tests/test_menu_kalori.c

.PHONY: all test clean

all: $(TARGET)

$(TARGET): $(APP_SRCS) include/menu_kalori.h
	$(CC) $(CFLAGS) $(APP_SRCS) -o $(TARGET)
	@command -v codesign >/dev/null 2>&1 && codesign --force --sign - $(TARGET) >/dev/null 2>&1 || true

test: $(TEST_SRCS) include/menu_kalori.h
	$(CC) $(CFLAGS) $(TEST_SRCS) -o $(TESTBIN)
	./$(TESTBIN)
	rm -f $(TESTBIN)

clean:
	rm -f $(TARGET) $(TESTBIN)
	rm -rf *.dSYM
