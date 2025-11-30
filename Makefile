CXX = g++
CXXFLAGS = -std=c++11 -Wall
LDFLAGS = -lsfml-graphics -lsfml-window -lsfml-system

all: server client

server: server.cpp common.hpp
	$(CXX) $(CXXFLAGS) server.cpp -o server

client: client.cpp common.hpp
	$(CXX) $(CXXFLAGS) client.cpp -o client $(LDFLAGS)

clean:
	rm -f server client