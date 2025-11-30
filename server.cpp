#include <iostream>
#include <vector>
#include <cstring>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <chrono>
#include <cmath>
#include "common.hpp"

void setNonBlocking(int sock) {
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);
}

struct Player {
    int socket;
    float x, y;
    int score;
    bool active;
};

int main() {
    int server_fd;
    struct sockaddr_in address;
    int opt = 1;
    
    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        exit(EXIT_FAILURE);
    }
    
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("setsockopt");
        exit(EXIT_FAILURE);
    }
    
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);
    
    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("bind failed");
        exit(EXIT_FAILURE);
    }
    
    if (listen(server_fd, 3) < 0) {
        perror("listen");
        exit(EXIT_FAILURE);
    }

    std::cout << "Server started on port " << PORT << ". Waiting for 2 players...\n";

    Player players[MAX_PLAYERS];
    int connected_count = 0;

    while (connected_count < MAX_PLAYERS) {
        int new_socket;
        int addrlen = sizeof(address);
        if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen)) < 0) {
            continue;
        }
        
        setNonBlocking(new_socket);
        players[connected_count].socket = new_socket;
        players[connected_count].x = (connected_count == 0) ? 100 : 700;
        players[connected_count].y = 300;
        players[connected_count].score = 0;
        players[connected_count].active = true;
        
        int id = connected_count;
        send(new_socket, &id, sizeof(id), 0);
        
        std::cout << "Player " << id << " connected.\n";
        connected_count++;
    }

    std::cout << "Game Starting!\n";

    float coinX = 400, coinY = 300;
    uint32_t seq = 0;

    while (true) {
        auto start_time = std::chrono::high_resolution_clock::now();

        for (int i = 0; i < MAX_PLAYERS; i++) {
            InputPacket input;
            int valread = recv(players[i].socket, &input, sizeof(InputPacket), 0);
            if (valread > 0) {
                players[i].x += input.dx * MOVE_SPEED;
                players[i].y += input.dy * MOVE_SPEED;

                if (players[i].x < 0) players[i].x = 0;
                if (players[i].x > MAP_WIDTH) players[i].x = MAP_WIDTH;
                if (players[i].y < 0) players[i].y = 0;
                if (players[i].y > MAP_HEIGHT) players[i].y = MAP_HEIGHT;
            }
        }

        for (int i = 0; i < MAX_PLAYERS; i++) {
            float dx = players[i].x - coinX;
            float dy = players[i].y - coinY;
            if (sqrt(dx*dx + dy*dy) < (PLAYER_SIZE + COIN_SIZE)) {
                players[i].score++;
                coinX = rand() % (MAP_WIDTH - 20) + 10;
                coinY = rand() % (MAP_HEIGHT - 20) + 10;
                std::cout << "Player " << i << " collected coin! Score: " << players[i].score << "\n";
            }
        }

        GameState state;
        state.coinX = coinX;
        state.coinY = coinY;
        state.sequence_id = seq++;
        for(int i=0; i<MAX_PLAYERS; i++) {
            state.players[i].id = i;
            state.players[i].x = players[i].x;
            state.players[i].y = players[i].y;
            state.players[i].score = players[i].score;
        }

        for (int i = 0; i < MAX_PLAYERS; i++) {
            send(players[i].socket, &state, sizeof(state), 0);
        }

        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end_time - start_time);
        if (duration.count() < 16) {
            usleep((16 - duration.count()) * 1000);
        }
    }

    return 0;
}