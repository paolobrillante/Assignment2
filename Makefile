CC = gcc
CFLAGS = -Wall -std=c99

#default rule
main: main.o packInv.o readInv.o
	$(CC) $(CFLAGS) -o main main.o packInv.o readInv.o

main.o: main.c sharedInv.h packInv.h readInv.h
	$(CC) $(CFLAGS) -c main.c

packInv.o: packInv.c packInv.h sharedInv.h
	$(CC) $(CFLAGS) -c packInv.c

readInv.o: readInv.c readInv.h sharedInv.h
	$(CC) $(CFLAGS) -c readInv.c

clean:
	rm -f main *.o testing/testInv testing/*.o testing/out/*