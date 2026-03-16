CXX = g++-13
CXXFLAGS = -std=c++23 -Wall -Wextra -Wpedantic
TARGET = main
SRCS = main.cpp instructions.cpp
HEADERS = $(wildcard *.hpp)

$(TARGET): $(SRCS) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET)

get-compiler:
	git submodule update --init --remote
	$(MAKE) -C compiler mcc
	cp compiler/mcc mcc

clean:
	rm -f $(TARGET)

.PHONY: clean get-compiler
