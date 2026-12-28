CC = gcc
CFLAGS = -Wall -Wextra -std=c11
TARGET = minishell
SRCS = main.c builtins.c execute.c

all: $(TARGET)

$(TARGET): $(SRCS) minishell.h
	$(CC) $(CFLAGS) -o $(TARGET) $(SRCS)

clean:
	rm -f $(TARGET)
