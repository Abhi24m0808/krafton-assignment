#pragma once
#include <cstdint>

#define PORT 54321
#define MAX_PLAYERS 2
#define PLAYER_SIZE 20.0f
#define COIN_SIZE 10.0f
#define MAP_WIDTH 800
#define MAP_HEIGHT 600
#define MOVE_SPEED 5.0f

struct InputPacket {
    int8_t dx;
    int8_t dy;
};

struct PlayerState {
    int id;
    float x, y;
    int score;
};

struct GameState {
    PlayerState players[MAX_PLAYERS];
    float coinX, coinY;
    uint32_t sequence_id; 
};