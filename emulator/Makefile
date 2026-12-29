CC     = gcc
CFLAGS = -std=c11 -Wall -Wextra -g -Isrc

CORE    = src/cpu.c src/bus.c
HEADERS = src/cpu.h src/bus.h

emu: src/main.c $(CORE) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ src/main.c $(CORE)

test_cpu: tests/test_cpu.c $(CORE) $(HEADERS)
	$(CC) $(CFLAGS) -o $@ tests/test_cpu.c $(CORE)

# make test         測全部指令
# make test I=sub   只測 sub
.PHONY: test clean
test: test_cpu
	@./test_cpu $(I)

clean:
	rm -f emu test_cpu
