// Игра "Камень-ножницы-бумага" на двух соединениях. Это реализация сервера.
// Сервер:
// - принимает ДВА подключения (двух игроков)
// - в каждом раунде просит у обоих ход, определяет победителя и сообщает результат
// - играет, пока один из игроков не отключится
//
// Протокол (сервер -> клиент), каждое сообщение заканчивается символом '\n':
// - "MSG <текст>" - просто показать текст игроку
// - "MOVE"        - сервер просит сделать ход
// Протокол (клиент -> сервер): один байт - 'r' (камень), 'p' (бумага) или 's' (ножницы)
//
// Почему нужен '\n': TCP - это поток байт, и два send подряд могут прийти клиенту
// одним recv (или один send - несколькими). Разделитель позволяет разобрать сообщения.

#include <network_common.hpp>

#include <iostream>
#include <cstring>
#include <csignal>
#include <string>

// В Unix запись в закрытый сокет по умолчанию убивает программу сигналом SIGPIPE.
// Нам это не нужно, мы сами проверяем результат send
void IgnoreBrokenPipe()
{
#ifndef _WIN32
    std::signal(SIGPIPE, SIG_IGN);
#endif
}

// Отправляем одно сообщение клиенту (с завершающим '\n').
// Возвращаем false, если отправить не удалось (клиент отключился)
bool SendLine(socket_t client, const std::string& line)
{
    std::string data = line + "\n";
    size_t sent = 0;

    // send может отправить не все данные за один вызов, поэтому отправляем в цикле
    while (sent < data.size())
    {
        ssize_t bytes = send(client, data.data() + sent,
                             static_cast<netsize_t>(data.size() - sent), 0);
        if (bytes <= 0)
        {
            return false;
        }
        sent += static_cast<size_t>(bytes);
    }
    return true;
}

// Принимаем ход игрока. Возвращаем 'r', 'p' или 's',
// а если игрок отключился или прислал что-то непонятное - 0
char ReceiveMove(socket_t client)
{
    char move = 0;
    ssize_t bytes = recv(client, &move, 1, 0);
    if (bytes <= 0)
    {
        return 0;
    }

    if (move == 'r' || move == 'p' || move == 's')
    {
        return move;
    }
    return 0;
}

const char* MoveName(char move)
{
    switch (move)
    {
    case 'r': return "rock";
    case 'p': return "paper";
    default:  return "scissors";
    }
}

// Побеждает ли ход a ход b: камень бьет ножницы, ножницы бьют бумагу, бумага бьет камень
bool Beats(char a, char b)
{
    return (a == 'r' && b == 's') ||
           (a == 's' && b == 'p') ||
           (a == 'p' && b == 'r');
}

// Формируем сообщение с итогами раунда для одного из игроков
std::string RoundMessage(int round, char mine, char other, int myScore, int otherScore)
{
    std::string verdict;
    if (mine == other)
        verdict = "Draw!";
    else if (Beats(mine, other))
        verdict = "You win!";
    else
        verdict = "You lose!";

    return "MSG Round " + std::to_string(round) + ": you - " + MoveName(mine) +
           ", opponent - " + MoveName(other) + ". " + verdict +
           " Score " + std::to_string(myScore) + ":" + std::to_string(otherScore);
}

// Принимаем одного игрока и приветствуем его
socket_t AcceptPlayer(socket_t listener, int number)
{
    // Принимаем подключение, если его нет - блокируемся и ждем
    socket_t player = accept(listener, nullptr, nullptr);
    if (player == INVALID_SOCKET)
    {
        std::cerr << "Error accepting player " << number << ": " << std::strerror( errno ) << std::endl;
        return INVALID_SOCKET;
    }

    std::cout << "Player " << number << " connected" << std::endl;
    SendLine(player, "MSG You are player " + std::to_string(number));
    return player;
}

// Сама игра: раунд за раундом, пока кто-то не отключится
void PlayGame(socket_t player1, socket_t player2)
{
    SendLine(player1, "MSG Game started!");
    SendLine(player2, "MSG Game started!");

    int score1 = 0;
    int score2 = 0;

    for (int round = 1; ; ++round)
    {
        // Просим ходы у обоих игроков. Пока мы ждем первого, второй может уже
        // ввести ход - данные подождут в буфере сокета до нашего recv
        if (!SendLine(player1, "MOVE") || !SendLine(player2, "MOVE"))
        {
            break;
        }

        char move1 = ReceiveMove(player1);
        if (move1 == 0)
        {
            std::cout << "Player 1 left" << std::endl;
            SendLine(player2, "MSG Opponent left the game.");
            break;
        }

        char move2 = ReceiveMove(player2);
        if (move2 == 0)
        {
            std::cout << "Player 2 left" << std::endl;
            SendLine(player1, "MSG Opponent left the game.");
            break;
        }

        if (Beats(move1, move2))
            ++score1;
        else if (Beats(move2, move1))
            ++score2;

        std::cout << "Round " << round << ": " << MoveName(move1) << " vs " << MoveName(move2)
                  << ", score " << score1 << ":" << score2 << std::endl;

        // Каждому игроку результат отправляем "с его стороны"
        SendLine(player1, RoundMessage(round, move1, move2, score1, score2));
        SendLine(player2, RoundMessage(round, move2, move1, score2, score1));
    }
}

int main()
{
    Startup();
    IgnoreBrokenPipe();

    // Создаем файловый дескриптор сокета:
    // - AF_INET означает "Address Family - internet IPv4"
    // - SOCK_STREAM - это потоковый сокет, для взаимодействия по сети будет использоваться
    //                 протокол транспортного уровня TCP (выполняется контроль передачи)
    // - 0 - протокол выбирается автоматически, однако можно указать что-либо конкретное
    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        std::cerr << "Error creating socket: " << std::strerror( errno ) << std::endl;
        return 1;
    }

    // Задаем адрес сервера, по которому будет закреплен сокет
    // Порт отличается от client_server (12345), чтобы можно было запускать оба сервера сразу
    std::string address = "127.0.0.1";
    short port = 12346;

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    // htons - Host TO Network Short, перевод порядка байт из хостового в сетевой
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);

    // Закрепляем сокет сервера за переданным адресом
    int rv = bind(sock, reinterpret_cast< sockaddr* >( &addr ), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Error binding socket: " << std::strerror( errno ) << std::endl;
        close(sock); // При любой ошибке сначала закрываем сокет, а потом выходим
        return 1;
    }

    // Прослушиваем сокет. В очереди может ждать до двух подключений - ровно столько нам нужно
    rv = listen(sock, 2);
    if (rv == -1)
    {
        std::cerr << "Error listening socket: " << std::strerror( errno ) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Started listening connections on " << address << ":" << port << std::endl;

    // Ждем двух игроков
    socket_t player1 = AcceptPlayer(sock, 1);
    if (player1 == INVALID_SOCKET)
    {
        close(sock);
        return 1;
    }
    SendLine(player1, "MSG Waiting for the second player...");

    socket_t player2 = AcceptPlayer(sock, 2);
    if (player2 == INVALID_SOCKET)
    {
        close(player1);
        close(sock);
        return 1;
    }

    PlayGame(player1, player2);

    // Закрываем сокеты игроков и сокет сервера, вместе с ними соединения
    close(player1);
    close(player2);
    close(sock);

    std::cout << "Finished!" << std::endl;

    Cleanup();
    return 0;
}
