CC = gcc
CFLAGS = -Wall -std=c99
.PHONY = test, clean, tar

#default rule
main: main.o packInv.o readInv.o
	$(CC) $(CFLAGS) -o main main.o packInv.o readInv.o

main.o: main.c sharedInv.h packInv.h readInv.h
	$(CC) $(CFLAGS) -c main.c

packInv.o: packInv.c packInv.h sharedInv.h
	$(CC) $(CFLAGS) -c packInv.c

readInv.o: readInv.c readInv.h sharedInv.h
	$(CC) $(CFLAGS) -c readInv.c

#test program
testing/testInv: testing/testInv.o packInv.o readInv.o
	$(CC) $(CFLAGS) -o testing/testInv testing/testInv.o packInv.o readInv.o

testing/testInv.o: testing/testInv.c sharedInv.h packInv.h readInv.h
	$(CC) $(CFLAGS) -c testing/testInv.c -o testing/testInv.o
	
#runs the module tests, then the command line tests on ./main
test: main testing/testInv
	mkdir -p testing/out
	./testing/testInv
	sh testing/testCli.sh

clean:
	rm -f main *.o testing/testInv testing/*.o testing/out/*

tar: Makefile sharedInv.h packInv.c packInv.h readInv.c readInv.h main.c design.txt testing/testInv.c testing/testCli.sh testing/testing.txt testing/logSample.log testing/expectedSample.txt
	tar -czvf A2Group$(GROUP).tar.gz Makefile sharedInv.h packInv.c packInv.h readInv.c readInv.h main.c design.txt testing/testInv.c testing/testCli.sh testing/testing.txt testing/logSample.log testing/expectedSample.txt

