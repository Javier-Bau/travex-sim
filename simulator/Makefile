CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Iinclude -I../common/include
SRCS     = $(wildcard src/*.cpp) $(wildcard src/*/*.cpp)
TARGET   = build/simulator

.PHONY: all clean debug

all:
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET)

debug: CXXFLAGS += -g -O0
debug: all

clean:
	rm -rf build
