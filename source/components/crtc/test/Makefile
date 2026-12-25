# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Tests the 6845 : lines, syncs, addresses and the cursor.
#       Date :      25th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

test: build/crtctest
	build/crtctest

build/crtctest: crtctest.c $(wildcard ../src/*.[ch] ../include/*.h)
	mkdir -p build
	$(CC) -O2 -Wall -Werror -DRUNTIME -I../include -I../src -I../../common/include -o $@ crtctest.c ../src/crtc.c

clean:
	rm -rf build

.PHONY: test clean
