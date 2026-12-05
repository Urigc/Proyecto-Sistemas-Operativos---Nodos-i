CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2
SRCS = main.c file_system.c inode.c bitmap.c directory.c
OBJS = $(SRCS:.c=.o)
TARGET = fsys

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

%.o: %.c fsys.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET) *.disc