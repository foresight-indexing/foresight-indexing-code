PKGCONF ?= pkg-config

ifneq ($(shell $(PKGCONF) --exists libdpdk && echo 0),0)
$(error "no installation of DPDK found")
endif

PC_FILE:=$(shell $(PKGCONF) --path libdpdk 2>/dev/null)
CC=g++
CFLAGS=-O0 -std=c++17 -g -Wall -pthread -I./
CFLAGS += -DALLOW_EXPERIMENTAL_API
LDFLAGS= -lpthread
LDFLAGS+=$(shell $(PKGCONF) --static --libs libdpdk)
SUBDIRS=core db
SUBSRCS=$(wildcard core/*.cc) $(wildcard db/*.cc)
OBJECTS=$(SUBSRCS:.cc=.o)
EXEC=ycsbc

all: $(SUBDIRS) $(EXEC)

$(SUBDIRS):
	$(MAKE) -C $@

$(EXEC): $(wildcard *.cc) $(OBJECTS) $(PC_FILE)
	$(CC) $(CFLAGS) $^ $(LDFLAGS) -o $@

clean:
	for dir in $(SUBDIRS); do \
		$(MAKE) -C $$dir $@; \
	done
	$(RM) $(EXEC)

.PHONY: $(SUBDIRS) $(EXEC)