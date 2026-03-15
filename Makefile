CXX = g++-13
CXXFLAGS = -std=c++23 -Wall -Wextra -Wpedantic
TARGET = main
SRCS = main.cpp instructions.cpp
HEADERS = $(wildcard *.hpp)

$(TARGET): $(SRCS) $(HEADERS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o $(TARGET)

clean:
	rm -f $(TARGET)

.PHONY: clean
