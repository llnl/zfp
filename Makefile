# see Config file for compile-time settings
include Config

MAKEFLAGS += --no-print-directory

# installation prefix; set on command line, e.g., "make install PREFIX=$HOME/zfp"
locations; use we.g. "make install PREFIX=$HOME/zfp"
PREFIX ?= /usr/local
INCLUDEDIR = $(PREFIX)/include
LIBDIR = $(PREFIX)/lib
BINDIR = $(PREFIX)/bin


# default: build all targets enabled in Config
all:
	@echo $(LIBRARY)
	@cd src; $(MAKE) clean $(LIBRARY)
ifneq ($(BUILD_CFP),0)
	@cd cfp; $(MAKE) clean $(LIBRARY)
endif
ifneq ($(BUILD_ZFORP),0)
	@cd fortran; $(MAKE) clean $(LIBRARY)
endif
ifneq ($(BUILD_UTILITIES),0)
	@cd utils; $(MAKE) clean all
endif
ifneq ($(BUILD_TESTING),0)
	@cd tests; $(MAKE) clean all
endif
ifneq ($(BUILD_EXAMPLES),0)
	@cd examples; $(MAKE) clean all
endif


# run basic regression tests
test:
	@cd tests; $(MAKE) test


# clean all
clean:
	@cd src; $(MAKE) clean
	@cd cfp; $(MAKE) clean
	@cd fortran; $(MAKE) clean
	@cd utils; $(MAKE) clean
	@cd tests; $(MAKE) clean
	@cd examples; $(MAKE) clean


# install headers, libraries, and zfp executable
install:
	install -d $(DESTDIR)$(INCLUDEDIR) $(DESTDIR)$(LIBDIR)
	cp -R include/. $(DESTDIR)$(INCLUDEDIR)/
	install -m 644 lib/$(LIBZFP) $(DESTDIR)$(LIBDIR)/
ifneq ($(BUILD_CFP),0)
	install -m 644 lib/$(LIBCFP) $(DESTDIR)$(LIBDIR)/
endif
ifneq ($(BUILD_UTILITIES),0)
	install -d $(DESTDIR)$(BINDIR)
	install -m 755 bin/zfp $(DESTDIR)$(BINDIR)/
endif