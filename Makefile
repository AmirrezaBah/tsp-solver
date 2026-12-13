CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -O2 -D_POSIX_C_SOURCE=200809L -Iinclude
LDLIBS = -lm

all: tsp

libtsp.a: src/instance.o src/distance.o src/initial.o src/moves.o src/solver.o
	ar rcs libtsp.a src/instance.o src/distance.o src/initial.o src/moves.o src/solver.o

tsp: src/main.o libtsp.a
	$(CC) $(CFLAGS) src/main.o libtsp.a $(LDLIBS) -o tsp

src/instance.o: src/instance.c include/instance.h include/distance.h
	$(CC) $(CFLAGS) -c src/instance.c -o src/instance.o

src/distance.o: src/distance.c include/distance.h include/instance.h
	$(CC) $(CFLAGS) -c src/distance.c -o src/distance.o

src/initial.o: src/initial.c include/initial.h include/instance.h include/distance.h
	$(CC) $(CFLAGS) -c src/initial.c -o src/initial.o

src/moves.o: src/moves.c include/tour_utils.h include/moves.h include/instance.h include/distance.h
	$(CC) $(CFLAGS) -c src/moves.c -o src/moves.o

src/solver.o: src/solver.c include/tour_utils.h include/solver.h include/moves.h include/instance.h
	$(CC) $(CFLAGS) -c src/solver.c -o src/solver.o

src/main.o: src/main.c include/tsp.h include/instance.h include/distance.h include/initial.h include/moves.h include/solver.h
	$(CC) $(CFLAGS) -c src/main.c -o src/main.o

clean:
	rm -f tsp src/*.o

fclean: clean
	rm -f libtsp.a

.PHONY: all clean fclean
