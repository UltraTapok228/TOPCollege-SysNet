// Игра "Камень-ножницы-бумага". Это реализация клиента. Для него необходимо:
// - создать файловый дескриптор сокета
// - подключиться по адресу и прикрепить подключение к сокету
// - читать сообщения сервера и отвечать на просьбу сделать ход
//
// Протокол описан в server.cpp. Сообщения сервера заканчиваются символом '\n',
// поэтому принятые данные складываем в буфер и разбираем по строкам.

#include <network_common.hpp>

#include <iostream>
#include <string>
#include <cstring>
#include <exception>

// Спрашиваем у игрока ход, пока он не введет корректное значение.
// Возвращаем 'r', 'p' или 's', а если игрок хочет выйти (q или Ctrl + D) - 0
char AskMove()
{
    while (true)
    {
        std::cout << "Your move [r - rock, p - paper, s - scissors, q - quit]: " << std::flush;

        std::string line;
        std::getline(std::cin, line);
        if (std::cin.eof() || line == "q")
        {
            return 0;
        }

        if (line == "r" || line == "p" || line == "s")
        {
            return line[0];
        }

        std::cout << "Wrong input, try again" << std::endl;
    }
}

int main()
{
    Startup();

    // Создаем файловый дескриптор сокета (описание аргументов - в client_server/client.cpp)
    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET)
    {
        std::cerr << "Error creating socket: " << std::strerror( errno ) << std::endl;
        return 1;
    }

    // Пользователь вводит адрес сервера, к которому нужно подключиться
    // Например, 127.0.0.1:12346
    std::cout << "Enter IP-address to connect to [xxx.xxx.xxx.xxx:ppppp]:" << std::endl;

    std::string line;
    std::getline(std::cin, line);

    std::string address;
    short port;
    try
    {
        size_t colon = line.find(':');
        if (colon == std::string::npos)
        {
            throw std::exception{};
        }
        address = line.substr(0, colon);
        port = static_cast<short>(std::stoi(line.substr(colon + 1)));
    }
    catch ( const std::exception& )
    {
        // Защита от неправильно введенных данных
        std::cerr << "Error occured: wrong IP address format" << std::endl;
        close(sock);
        return 1;
    }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);

    // Подключаемся к серверу по заданному адресу
    int rv = connect(sock, reinterpret_cast< sockaddr* >( &addr ), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Error connecting to server: " << std::strerror( errno ) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Connected!" << std::endl;

    // Буфер, в который складываем все, что прислал сервер, пока не получим строку целиком
    std::string buffer;
    char data[256];
    bool running = true;

    while (running)
    {
        ssize_t bytes = recv(sock, data, static_cast<netsize_t>(sizeof(data)), 0);
        if (bytes <= 0)
        {
            std::cout << "Connection closed by server" << std::endl;
            break;
        }
        buffer.append(data, static_cast<size_t>(bytes));

        // Разбираем буфер на строки. За один recv их может прийти несколько
        // (например, итог раунда и сразу следом просьба сделать ход)
        size_t pos;
        while (running && (pos = buffer.find('\n')) != std::string::npos)
        {
            std::string message = buffer.substr(0, pos);
            buffer.erase(0, pos + 1);

            if (message.rfind("MSG ", 0) == 0)
            {
                // Обычное сообщение - просто показываем его
                std::cout << message.substr(4) << std::endl;
            }
            else if (message == "MOVE")
            {
                // Сервер просит ход
                char move = AskMove();
                if (move == 0)
                {
                    running = false;
                    break;
                }
                send(sock, &move, 1, 0);
            }
        }
    }

    // Закрываем сокет, вместе с ним соединение
    #ifdef _WIN32
        shutdown(sock, SD_BOTH);
    #else
        shutdown(sock, SHUT_RDWR);
    #endif

    close(sock);

    Cleanup();
    return 0;
}
