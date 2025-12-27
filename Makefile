# ==========================================
#   C++ Order Book Engine Makefile
# ==========================================

# 1. Compiler Settings
CXX      = g++
# -std=c++17:  Use modern C++ features
# -O3:         Max optimization (Critical for speed tests)
# -Wall:       Show all warnings (Helps catch bugs)
# -pthread:    Required if you use std::thread in Engine.h
CXXFLAGS = -std=c++17 -O3 -Wall -Wextra -pthread

# 2. Files
# List your source files here. 
# You can use a wildcard if you prefer: SRCS = $(wildcard *.cpp)
SRCS     = main.cpp engine.cpp pricelevel.cpp
TARGET   = main.exe

# 3. Magic (Convert .cpp list to .o list)
OBJS     = $(SRCS:.cpp=.o)

# ==========================================
#   Rules
# ==========================================

# Default rule: "make" runs this
all: $(TARGET)

# Linking: Combines object files into the executable
$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS)

# Compiling: Turns .cpp into .o
# $< means "input file", $@ means "output file"
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean: "make clean" removes generated files
clean:
	del /Q $(OBJS) $(TARGET)

# Phony targets (not real files)
.PHONY: all clean