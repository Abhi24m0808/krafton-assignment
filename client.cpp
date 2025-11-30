#include <SFML/Graphics.hpp>
#include <iostream>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <deque>
#include <vector>
#include "common.hpp"
#include <chrono>

const int LATENCY_MS = 100;
const int INTERP_DELAY_MS = 150;

long long now() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

struct DelayedPacket {
    long long readyTime;
    GameState state;
};

struct DelayedInput {
    long long readyTime;
    InputPacket packet;
};

int main(int argc, char const *argv[]) {
    if(argc != 2) {
        std::cout << "Usage: ./client <SERVER_IP>\n";
        return -1;
    }

    int sock = 0;
    struct sockaddr_in serv_addr;
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        std::cerr << "Socket creation error\n";
        return -1;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    if (inet_pton(AF_INET, argv[1], &serv_addr.sin_addr) <= 0) {
        std::cerr << "Invalid address\n";
        return -1;
    }

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        std::cerr << "Connection Failed. Is server running?\n";
        return -1;
    }
    int myID;
    recv(sock, &myID, sizeof(myID), 0);
    std::cout << "Connected! I am Player " << myID << "\n";

    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    sf::RenderWindow window(sf::VideoMode(MAP_WIDTH, MAP_HEIGHT), "Coin Collector");
    window.setFramerateLimit(60);

    sf::RectangleShape playerShapes[2];
    playerShapes[0].setSize(sf::Vector2f(PLAYER_SIZE * 2, PLAYER_SIZE * 2));
    playerShapes[0].setFillColor(sf::Color::Blue);
    playerShapes[0].setOrigin(PLAYER_SIZE, PLAYER_SIZE);
    
    playerShapes[1].setSize(sf::Vector2f(PLAYER_SIZE * 2, PLAYER_SIZE * 2));
    playerShapes[1].setFillColor(sf::Color::Red);
    playerShapes[1].setOrigin(PLAYER_SIZE, PLAYER_SIZE);

    sf::CircleShape coinShape(COIN_SIZE);
    coinShape.setFillColor(sf::Color::Yellow);
    coinShape.setOrigin(COIN_SIZE, COIN_SIZE);

    sf::Font font;
    if (!font.loadFromFile("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf")) {
    }
    sf::Text scoreText;
    scoreText.setFont(font);
    scoreText.setCharacterSize(20);
    scoreText.setFillColor(sf::Color::White);

    std::deque<DelayedInput> outgoingQueue;
    std::deque<DelayedPacket> incomingQueue;
    std::deque<std::pair<long long, GameState>> stateHistory;

    while (window.isOpen()) {
        long long currentTime = now();
        sf::Event event;
        while (window.pollEvent(event)) {
            if (event.type == sf::Event::Closed) window.close();
        }

        if (window.hasFocus()) {
            InputPacket input = {0, 0};
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::W)) input.dy = -1;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::S)) input.dy = 1;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::A)) input.dx = -1;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::D)) input.dx = 1;

            if (input.dx != 0 || input.dy != 0) {
                DelayedInput dInput;
                dInput.packet = input;
                dInput.readyTime = currentTime + LATENCY_MS;
                outgoingQueue.push_back(dInput);
            }
        }

        while (!outgoingQueue.empty() && outgoingQueue.front().readyTime <= currentTime) {
            send(sock, &outgoingQueue.front().packet, sizeof(InputPacket), 0);
            outgoingQueue.pop_front();
        }

        GameState tempState;
        int len = recv(sock, &tempState, sizeof(GameState), 0);
        if (len > 0) {
            DelayedPacket dPacket;
            dPacket.state = tempState;
            dPacket.readyTime = currentTime + LATENCY_MS;
            incomingQueue.push_back(dPacket);
        }

        while (!incomingQueue.empty() && incomingQueue.front().readyTime <= currentTime) {
            stateHistory.push_back({currentTime, incomingQueue.front().state});
            incomingQueue.pop_front();
        }

        while (stateHistory.size() > 20) {
            stateHistory.pop_front();
        }

        GameState renderState;
        bool canRender = false;

        long long renderTime = currentTime - INTERP_DELAY_MS;

        if (stateHistory.size() >= 2) {
            size_t idx = 0;
            while(idx < stateHistory.size() - 1 && stateHistory[idx+1].first < renderTime) {
                idx++;
            }

            auto& p1 = stateHistory[idx];
            auto& p2 = stateHistory[idx+1];

            if (p1.first <= renderTime && p2.first >= renderTime) {
                float alpha = (float)(renderTime - p1.first) / (float)(p2.first - p1.first);
                
                renderState.coinX = p1.second.coinX;
                renderState.coinY = p1.second.coinY;
                
                for(int i=0; i<MAX_PLAYERS; i++) {
                    float x1 = p1.second.players[i].x;
                    float y1 = p1.second.players[i].y;
                    float x2 = p2.second.players[i].x;
                    float y2 = p2.second.players[i].y;

                    renderState.players[i].x = x1 + (x2 - x1) * alpha;
                    renderState.players[i].y = y1 + (y2 - y1) * alpha;
                    renderState.players[i].score = p1.second.players[i].score;
                }
                canRender = true;
            }
        }
        
        if (!canRender && !stateHistory.empty()) {
            renderState = stateHistory.back().second;
        }

        window.clear(sf::Color::Black);

        if (!stateHistory.empty()) {
            coinShape.setPosition(renderState.coinX, renderState.coinY);
            window.draw(coinShape);

            for (int i = 0; i < MAX_PLAYERS; i++) {
                playerShapes[i].setPosition(renderState.players[i].x, renderState.players[i].y);
                window.draw(playerShapes[i]);
            }

            std::string s = "P1 Score: " + std::to_string(renderState.players[0].score) + 
                          "\nP2 Score: " + std::to_string(renderState.players[1].score);
            if (myID >= 0 && myID < 2) s += "\nYOU ARE P" + std::to_string(myID + 1);
            scoreText.setString(s);
            window.draw(scoreText);
        } else {
             scoreText.setString("Waiting for data...");
             window.draw(scoreText);
        }

        window.display();
    }

    return 0;
}