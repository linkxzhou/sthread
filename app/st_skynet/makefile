ST_ROOT = ../..
include $(ST_ROOT)/make.inc

INCLUDE = $(ST_INC) -I.
FLAGS = $(ST_CXXFLAGS) -Wno-unused-value
LIBS = $(ST_ROOT)/libmthread.a $(ST_LDFLAGS) $(ST_LDLIBS)

.PHONY: all clean

all: st_skynet

st_skynet: main.cc st_skynet.h $(ST_ROOT)/libmthread.a
	$(CC) main.cc $(INCLUDE) $(FLAGS) $(LIBS) -o st_skynet

clean:
	@rm -rf st_skynet *.dSYM
