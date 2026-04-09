CXX = g++
CXXFLAGS = -std=c++17 -Wall

all: stat.exe
	./stat.exe

stat.exe: stat.cpp
	$(CXX) $< $(CXXFLAGS) -o $@

clean:
	del stat.exe
	cls