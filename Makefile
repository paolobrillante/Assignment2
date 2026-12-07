CC     = gcc
CFLAGS = -Wall -Wextra -pedantic -std=c99 -g

# group number for the archive name: make tar GROUP=3
GROUP ?= 1

.PHONY: test clean tar

# default rule
main: main.o packInv.o readInv.o
	$(CC) $(CFLAGS) -o main main.o packInv.o readInv.o

main.o: main.c sharedInv.h packInv.h readInv.h
	$(CC) $(CFLAGS) -c main.c

packInv.o: packInv.c packInv.h sharedInv.h
	$(CC) $(CFLAGS) -c packInv.c

readInv.o: readInv.c readInv.h sharedInv.h
	$(CC) $(CFLAGS) -c readInv.c

# test-only program
testing/testInv: testing/testInv.o packInv.o readInv.o
	$(CC) $(CFLAGS) -o testing/testInv testing/testInv.o packInv.o readInv.o

testing/testInv.o: testing/testInv.c sharedInv.h packInv.h readInv.h
	$(CC) $(CFLAGS) -c testing/testInv.c -o testing/testInv.o

# runs the module tests
test: testing/testInv
	mkdir -p testing/out
	./testing/testInv

clean:
	rm -f main *.o testing/testInv testing/*.o
	rm -rf testing/out

# builds A2Group<GROUP>.tar.gz from the source files only
tar: Makefile sharedInv.h packInv.c packInv.h readInv.c readInv.h main.c design.txt README.md testing/testInv.c testing/logSample.log testing/expectedSample.txt testing/testing.txt
	tar -czvf A2Group$(GROUP).tar.gz Makefile sharedInv.h packInv.c packInv.h readInv.c readInv.h main.c design.txt README.md testing/testInv.c testing/logSample.log testing/expectedSample.txt testing/testing.txt
	@echo "Built A2Group$(GROUP).tar.gz"
	