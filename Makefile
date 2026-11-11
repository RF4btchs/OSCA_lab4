CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2
BIN     = bin

all: $(BIN)/parent.exe $(BIN)/child.exe

$(BIN)/parent.exe: src/parent.c src/common.c src/common.h src/shm.h | $(BIN)
	$(CC) $(CFLAGS) -o $@ src/parent.c src/common.c

$(BIN)/child.exe: src/child.c src/vowels.c src/common.c src/vowels.h src/common.h src/shm.h | $(BIN)
	$(CC) $(CFLAGS) -o $@ src/child.c src/vowels.c src/common.c

# папка создаётся, только если её ещё нет (иначе make -B падает)
$(BIN):
	$(if $(wildcard $(BIN)),,mkdir $(BIN))

clean:
	-del /q $(BIN)\*.exe

.PHONY: all clean
