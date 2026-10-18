CC = gcc
CFLAGS = -Wall -Wextra -Werror -pedantic -std=c11 -g
SRC = src/main.c src/scanner.c src/bst.c src/symtable.c src/codegen.c
OBJ = $(SRC:.c=.o)
TARGET = compiler

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(CFLAGS) -o $@ $(OBJ)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJ) $(TARGET)

.PHONY: all clean