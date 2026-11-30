ST_ROOT = ../..
include $(ST_ROOT)/make.inc

INCLUDE = $(ST_INC) -I.
FLAGS = $(ST_CXXFLAGS) -Wno-unused-value
LIBS = $(ST_ROOT)/libmthread.a $(ST_LDFLAGS) $(ST_LDLIBS)

.PHONY: all clean

all: st_uws_server

st_uws_server: server.cc st_uws.h st_uws_impl.h $(ST_ROOT)/libmthread.a
	$(CC) server.cc $(INCLUDE) $(FLAGS) $(LIBS) -o st_uws_server

clean:
	@rm -rf st_uws_server *.dSYM
