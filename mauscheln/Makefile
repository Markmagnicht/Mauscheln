CC ?= gcc
CPPFLAGS := -Iinclude -D_POSIX_C_SOURCE=200809L
CFLAGS ?= -std=c17 -O2 -Wall -Wextra -Wpedantic
CORE := src/game.c src/bot.c
.PHONY: all run test debug clean
all: build/mauscheln
build:
	mkdir -p build
build/mauscheln: src/server.c $(CORE) include/game.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) src/server.c $(CORE) -o $@
build/test_game: tests/test_game.c $(CORE) include/game.h | build
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_game.c $(CORE) -o $@
run: all
	./build/mauscheln
test: build/test_game build/mauscheln
	./build/test_game
	python3 tests/test_http.py
debug:
	$(MAKE) clean
	$(MAKE) CFLAGS='-std=c17 -O1 -g -Wall -Wextra -Wpedantic -fsanitize=address,undefined -fno-omit-frame-pointer' all build/test_game
	./build/test_game
clean:
	rm -rf build
