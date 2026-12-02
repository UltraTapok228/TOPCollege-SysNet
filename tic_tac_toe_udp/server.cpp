#include <network_common.hpp>
#include <protocol.hpp>

#include <iostream>
#include <cstring>
#include <array>

#if defined(_WIN32) || defined(WIN32)
using socklen_t = int;
#endif

bool isSameAddr(const sockaddr_in& a, const sockaddr_in& b)
{
    return a.sin_addr.s_addr == b.sin_addr.s_addr && a.sin_port == b.sin_port;
}

uint8_t checkWinner(const std::array<char, 9>& b)
{
    const int wins[8][3] = {
        {0, 1, 2}, {3, 4, 5}, {6, 7, 8}, // строки
        {0, 3, 6}, {1, 4, 7}, {2, 5, 8}, // столбцы
        {0, 4, 8}, {2, 4, 6}             // диагонали
    };

    for (const auto& w : wins)
    {
        if (b[w[0]] != ' ' && b[w[0]] == b[w[1]] && b[w[1]] == b[w[2]])
        {
            return (b[w[0]] == 'X') ? 1 : 2;
        }
    }

    for (char cell : b)
    {
        if (cell == ' ')
        {
            return 0; // Игра продолжается
        }
    }

    return 3; // Ничья
}

void sendPacket(socket_t sock, const sockaddr_in& dest, const Packet& pkt)
{
    sendto(sock,
           reinterpret_cast<const char*>(&pkt),
           static_cast<netsize_t>(sizeof(Packet)),
           0,
           reinterpret_cast<const sockaddr*>(&dest),
           sizeof(sockaddr_in));
}

int main()
{
    Startup();

    socket_t sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock == INVALID_SOCKET)
    {
        std::cerr << "Error creating UDP socket" << std::endl;
        return 1;
    }

    std::string address = "127.0.0.1";
    short port = 12345;

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &serverAddr.sin_addr);

    if (bind(sock, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(sockaddr_in)) == -1)
    {
        std::cerr << "Error binding socket" << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    std::cout << "UDP Tic-Tac-Toe server started on " << address << ":" << port << std::endl;

    sockaddr_in players[2]{};
    int playerCount = 0;

    std::array<char, 9> board{};
    board.fill(' ');
    uint8_t currentTurn = 1; // 1 - X, 2 - O
    bool gameRunning = false;

    while (true)
    {
        Packet inPkt{};
        sockaddr_in clientAddr{};
        socklen_t addrLen = sizeof(sockaddr_in);

        ssize_t bytes = recvfrom(sock,
                                 reinterpret_cast<char*>(&inPkt),
                                 static_cast<netsize_t>(sizeof(Packet)),
                                 0,
                                 reinterpret_cast<sockaddr*>(&clientAddr),
                                 &addrLen);

        if (bytes != static_cast<ssize_t>(sizeof(Packet)))
        {
            continue;
        }

        // Проверяем, известен ли отправитель
        int senderIdx = -1;
        for (int i = 0; i < playerCount; ++i)
        {
            if (isSameAddr(players[i], clientAddr))
            {
                senderIdx = i;
                break;
            }
        }

        // Новый клиент
        if (senderIdx == -1)
        {
            if (playerCount < 2 && inPkt.type == MsgType::JOIN)
            {
                players[playerCount] = clientAddr;
                senderIdx = playerCount;
                playerCount++;

                std::cout << "Player " << playerCount << " joined." << std::endl;

                Packet startPkt{};
                startPkt.type = MsgType::START;
                startPkt.player = static_cast<uint8_t>(playerCount);
                sendPacket(sock, clientAddr, startPkt);

                // Если набралось 2 игрока — начинаем игру
                if (playerCount == 2)
                {
                    gameRunning = true;
                    board.fill(' ');
                    currentTurn = 1;

                    Packet statePkt{};
                    statePkt.type = MsgType::STATE;
                    statePkt.player = currentTurn;
                    std::memcpy(statePkt.board, board.data(), 9);

                    sendPacket(sock, players[0], statePkt);
                    sendPacket(sock, players[1], statePkt);
                    std::cout << "Game started!" << std::endl;
                }
            }
            else
            {
                // Третий лишний или некорректный пакет
                Packet busyPkt{};
                busyPkt.type = MsgType::BUSY;
                sendPacket(sock, clientAddr, busyPkt);
            }
            continue;
        }

        // Обработка хода от зарегистрированного игрока
        if (gameRunning && inPkt.type == MsgType::MOVE)
        {
            uint8_t playerNum = static_cast<uint8_t>(senderIdx + 1);

            // Проверка: тот ли игрок ходит, валидны ли координаты и свободна ли клетка
            if (playerNum != currentTurn || inPkt.player != playerNum ||
                inPkt.row > 2 || inPkt.col > 2 ||
                board[inPkt.row * 3 + inPkt.col] != ' ')
            {
                Packet errPkt{};
                errPkt.type = MsgType::ERR_MOVE;
                sendPacket(sock, clientAddr, errPkt);
                continue;
            }

            // Делаем ход
            board[inPkt.row * 3 + inPkt.col] = (playerNum == 1) ? 'X' : 'O';
            uint8_t win = checkWinner(board);

            if (win != 0)
            {
                Packet overPkt{};
                overPkt.type = MsgType::GAME_OVER;
                overPkt.winner = win;
                std::memcpy(overPkt.board, board.data(), 9);

                sendPacket(sock, players[0], overPkt);
                sendPacket(sock, players[1], overPkt);

                std::cout << "Game over. Winner code: " << static_cast<int>(win) << std::endl;
                // Сброс для следующей партии
                playerCount = 0;
                gameRunning = false;
            }
            else
            {
                currentTurn = (currentTurn == 1) ? 2 : 1;

                Packet statePkt{};
                statePkt.type = MsgType::STATE;
                statePkt.player = currentTurn;
                std::memcpy(statePkt.board, board.data(), 9);

                sendPacket(sock, players[0], statePkt);
                sendPacket(sock, players[1], statePkt);
            }
        }
    }

    close(sock);
    Cleanup();
    return 0;
}
