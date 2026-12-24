CC=gcc
CXX=g++
CFLAGS=-Wall -pthread
LDFLAGS=$(shell pkg-config --cflags --libs opencv4) -ljpeg -lpthread

SRCS=ArducamDemo.c framebuffer_utils.c intelligence.cpp
OBJS=$(SRCS:.c=.o)
OBJS:=$(OBJS:.cpp=.o)

TARGET=run_Arducam_Demo

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.cpp
	$(CXX) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
