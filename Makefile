TARGET = mutualExclusion
CC     = gcc
CFLAGS = -Wall -std=c99 -g
LFLAGS = -o $(TARGET) -lpthread

$(TARGET): $(TARGET).c bankAccount.h
	$(CC) $(CFLAGS) $(TARGET).c $(LFLAGS)

clean:
	rm -f $(TARGET) *.o *~ *#
	rm -rf extratos/

