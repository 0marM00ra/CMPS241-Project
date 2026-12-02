SOURCES = src/main.c src/board.c src/input.c src/game.c src/bot.c src/net.c src/netgame.c
OBJECTS = $(SOURCES:.c=.o)

CC = gcc
CFLAGS = -Wall -g -c
OUTPUT = dotsboxes
LIBS = -pthread

$(OUTPUT): $(OBJECTS)
	$(CC) -o $@ $^ $(LIBS)

src/main.o: src/main.c src/game.h src/input.h src/netgame.h src/board.h
	$(CC) $(CFLAGS) -o $@ $<

src/board.o: src/board.c src/board.h
	$(CC) $(CFLAGS) -o $@ $<

src/input.o: src/input.c src/input.h src/board.h
	$(CC) $(CFLAGS) -o $@ $<

src/game.o: src/game.c src/game.h src/input.h src/bot.h src/board.h
	$(CC) $(CFLAGS) -o $@ $<

src/bot.o: src/bot.c src/bot.h src/board.h
	$(CC) $(CFLAGS) -o $@ $<

src/net.o: src/net.c src/net.h
	$(CC) $(CFLAGS) -o $@ $<

src/netgame.o: src/netgame.c src/netgame.h src/net.h src/game.h src/input.h src/board.h
	$(CC) $(CFLAGS) -o $@ $<

.PHONY: clean valgrind gdb
valgrind: $(OUTPUT)
	valgrind --leak-check=full ./$(OUTPUT) 2> valgrind.txt
	@cat valgrind.txt

gdb: $(OUTPUT)
	gdb ./$(OUTPUT)

clean:
	@rm -rf src/*.o $(OUTPUT)
