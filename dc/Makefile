DG := ../doomgeneric/doomgeneric

test: test_dc_input
	./test_dc_input

test_dc_input: test_dc_input.c dc_input.c dc_input.h
	$(CC) -Wall -Wextra -O1 -I$(DG) -I. test_dc_input.c dc_input.c -o $@

clean:
	rm -f test_dc_input
