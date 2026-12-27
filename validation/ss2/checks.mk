# Load after NME's generated top-level Makefile, in the build directory.
ss2_dir := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
ss2_flags = $(DEFS) -D_TME_IMPL -I. -I$(top_srcdir) $(CPPFLAGS) $(CFLAGS)
ss2_libs = $(LDFLAGS) -Lgeneric/.libs -Llibtme/.libs -lnme-generic -lnme $(LIBS)
.PHONY: check-ss2-bus check-ss2-bridge
check-ss2-bus:
	$(CC) $(ss2_flags) $(ss2_dir)test-slot.c generic/bus/.libs/nme_generic.a $(ss2_libs) -o test-slot
	./test-slot
	./test-slot threaded
check-ss2-bridge:
	$(CC) $(ss2_flags) -UNDEBUG $(ss2_dir)test-stp2220.c ic/stp22xx/.libs/nme_ic_stp22xx.a -Lmachine/sun/.libs -lnme-machine-sun $(ss2_libs) -o test-stp2220
	./test-stp2220
.PHONY: check-ss2-calendar
check-ss2-calendar:
	$(CC) $(ss2_flags) $(ss2_dir)test-calendar.c $(ss2_libs) -o test-calendar
	./test-calendar
	./test-calendar threaded
