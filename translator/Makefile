CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -Iinclude -I../common/include -Ithird_party
SRCS     = $(wildcard src/*.cpp) $(wildcard third_party/*/*.cpp)
TARGET   = build/translator

.PHONY: all clean

all:
	@mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET)

clean:
	rm -rf build
