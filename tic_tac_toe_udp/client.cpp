#include <network_common.hpp>
#include <protocol.hpp>

#include <iostream>
#include <string>
#include <cstring>

#if defined(_WIN32) || defined(WIN32)
using socklen_t = int;
#endif

void printBoard(const char board[9])
{
    std::cout << "\n  0 1 2\n";
    for (int r = 0; r < 3; ++r)
    {
        std::cout << r << " ";
        for (int c = 0; c < 3; ++c)
        {
            std::cout << board[r * 3 + c];
            if (c < 2) std::cout << "|";
        }
        std::cout << "\n";
        if (r < 2) std::cout << "  -+-+-\n";
    }
    std::cout << std::endl;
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

    std::cout << "Enter server IP-address [xxx.xxx.xxx.xxx:ppppp]:" << std::endl;
    std::string line;
    std::getline(std::cin, line);

    std::string address;
    short port = 0;
    try
    {
        size_t colon = line.find(':');
        if (colon == std::string::npos) throw std::exception{};
        address = line.substr(0, colon);
        port = static_cast<short>(std::stoi(line.substr(colon + 1)));
    }
    catch (const std::exception&)
    {
        std::cerr << "Wrong IP address format" << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &serverAddr.sin_addr);

    // Отправляем запрос на подключение
    Packet joinPkt{};
    joinPkt.type = MsgType::JOIN;
    sendto(sock,
           reinterpret_cast<const char*>(&joinPkt),
           static_cast<netsize_t>(sizeof(Packet)),
           0,
           reinterpret_cast<const sockaddr*>(&serverAddr),
           sizeof(sockaddr_in));

    std::cout << "Waiting for server response..." << std::endl;

    uint8_t myPlayerNum = 0;

    while (true)
    {
        Packet inPkt{};
        sockaddr_in fromAddr{};
        socklen_t addrLen = sizeof(sockaddr_in);

        ssize_t bytes = recvfrom(sock,
                                 reinterpret_cast<char*>(&inPkt),
                                 static_cast<netsize_t>(sizeof(Packet)),
                                 0,
                                 reinterpret_cast<sockaddr*>(&fromAddr),
                                 &addrLen);

        if (bytes != static_cast<ssize_t>(sizeof(Packet)))
        {
            continue;
        }

        if (inPkt.type == MsgType::BUSY)
        {
            std::cout << "Server is busy (already 2 players in game)." << std::endl;
            break;
        }
        else if (inPkt.type == MsgType::START)
        {
            myPlayerNum = inPkt.player;
            char sym = (myPlayerNum == 1) ? 'X' : 'O';
            std::cout << "Joined! You are Player " << static_cast<int>(myPlayerNum)
                      << " (" << sym << "). Waiting for opponent..." << std::endl;
        }
        else if (inPkt.type == MsgType::STATE || inPkt.type == MsgType::ERR_MOVE)
        {
            if (inPkt.type == MsgType::ERR_MOVE)
            {
                std::cout << "Invalid move! Try again." << std::endl;
            }
            else
            {
                printBoard(inPkt.board);
            }

            if (inPkt.type == MsgType::ERR_MOVE || inPkt.player == myPlayerNum)
            {
                int r = -1, c = -1;
                std::cout << "Your turn! Enter row and col (0-2, e.g. '1 1'): ";
                if (!(std::cin >> r >> c))
                {
                    break;
                }

                Packet movePkt{};
                movePkt.type = MsgType::MOVE;
                movePkt.player = myPlayerNum;
                movePkt.row = static_cast<uint8_t>(r);
                movePkt.col = static_cast<uint8_t>(c);

                sendto(sock,
                       reinterpret_cast<const char*>(&movePkt),
                       static_cast<netsize_t>(sizeof(Packet)),
                       0,
                       reinterpret_cast<const sockaddr*>(&serverAddr),
                       sizeof(sockaddr_in));
            }
            else
            {
                std::cout << "Opponent's turn. Waiting..." << std::endl;
            }
        }
        else if (inPkt.type == MsgType::GAME_OVER)
        {
            printBoard(inPkt.board);
            if (inPkt.winner == 3)
            {
                std::cout << "Game Over: Draw!" << std::endl;
            }
            else if (inPkt.winner == myPlayerNum)
            {
                std::cout << "Game Over: You WIN ("
                          << (myPlayerNum == 1 ? 'X' : 'O') << ")!" << std::endl;
            }
            else
            {
                std::cout << "Game Over: You LOSE! Winner is "
                          << (inPkt.winner == 1 ? 'X' : 'O') << "." << std::endl;
            }
            break;
        }
    }

    close(sock);
    Cleanup();
    return 0;
}
