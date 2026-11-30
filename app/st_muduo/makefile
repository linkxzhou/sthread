ST_ROOT = ../..
include $(ST_ROOT)/make.inc

INCLUDE = $(ST_INC) -I.
FLAGS = $(ST_CXXFLAGS) -Wno-unused-value
LIBS = $(ST_ROOT)/libmthread.a $(ST_LDFLAGS) $(ST_LDLIBS)

.PHONY: all clean

all: st_muduo_probe st_muduo_echo st_muduo_daytime st_muduo_timer

st_muduo_probe: probe.cc $(ST_ROOT)/libmthread.a
	$(CC) probe.cc $(INCLUDE) $(FLAGS) $(LIBS) -o st_muduo_probe

st_muduo_echo: echo_server.cc muduo.h $(ST_ROOT)/libmthread.a
	$(CC) echo_server.cc $(INCLUDE) $(FLAGS) $(LIBS) -o st_muduo_echo

st_muduo_daytime: daytime_client.cc muduo.h $(ST_ROOT)/libmthread.a
	$(CC) daytime_client.cc $(INCLUDE) $(FLAGS) $(LIBS) -o st_muduo_daytime

clean:
	@rm -rf st_muduo_probe st_muduo_echo st_muduo_daytime st_muduo_timer *.dSYM

st_muduo_timer: timer_test.cc muduo.h muduo_net.h $(ST_ROOT)/libmthread.a
	$(CC) timer_test.cc $(INCLUDE) $(FLAGS) $(LIBS) -o st_muduo_timer
