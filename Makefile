CC     = gcc
CFLAGS = -Wall -std=c99

test: testing/test_readInv.c readInv.c readInv.h
	$(CC) $(CFLAGS) -I. -o testing/test_readInv testing/test_readInv.c readInv.c
	./testing/test_readInv

clean:
	rm -f testing/test_readInv tmp_test.bin tmp_report.txt