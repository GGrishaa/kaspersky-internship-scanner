CXX = g++
CXXFLAGS = -std=c++17 -Wall
LDFLAGS = -lws2_32

all: client.exe
	./client.exe content1.txt 8080

client.exe: client.cpp
	$(CXX) $< $(CXXFLAGS) -o $@ $(LDFLAGS)

clean:
	del client.exe
	cls