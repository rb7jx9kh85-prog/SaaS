CC ?= cc
CFLAGS ?= -std=c99 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined
SRC = test_core.c ../core/fm_band.c ../core/rds.c ../core/hci.c ../core/bt_script.c ../core/bcm_fm.c
test_core: $(SRC) $(wildcard ../core/*.h)
	$(CC) $(CFLAGS) -o $@ $(SRC)
check: test_core
	./test_core
clean:
	rm -f test_core
.PHONY: check clean
