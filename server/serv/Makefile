CXX = g++
CXXFLAGS = -std=c++17 -Wall
LDFLAGS = -lws2_32

all: server.exe child.exe
	./server.exe patterns/patterns1.csv 8080

server.exe: server.cpp
	$(CXX) $< $(CXXFLAGS) -o $@ $(LDFLAGS)

child.exe: child.cpp common.h
	$(CXX) $< $(CXXFLAGS) -o $@ $(LDFLAGS)

clean:
	del server.exe child.exe
	cls