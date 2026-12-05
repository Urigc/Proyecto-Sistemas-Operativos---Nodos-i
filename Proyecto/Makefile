CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2
SRCS = main.c sistema_archivos.c inodo.c bitmap.c directorio.c
OBJS = $(SRCS:.c=.o)
TARGET = vfs

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS)

%.o: %.c vfs.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET) *.vfs