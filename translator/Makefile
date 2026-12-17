CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Iinclude -I../common/include -Ithird_party
SRCS     = $(wildcard src/*.cpp) $(wildcard third_party/*/*.cpp)
TARGET   = build/translator

.PHONY: all clean debug test

all:
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET)

debug: CXXFLAGS += -g -O0
debug: all

test: all
	../tests/run_translator_tests.sh

clean:
	rm -rf build
