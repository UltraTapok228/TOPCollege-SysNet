// Это реализация сервера. Для него необходимо:
// - создать файловый дескриптор сокета
// - закрепить сетевой адрес за сокетом
// - начать прослушивание сокета
// - принять соединение
// - читать/писать данные по сокету принятного соединения

#include <network_common.hpp>

#include <iostream>
#include <cstring>
#include <csignal>
#include <thread>
#include <mutex>
#include <atomic>
#include <list>
#include <string>
#include <vector>
#include <algorithm>

std::vector<socket_t> clients;
std::atomic_bool run = true;
std::mutex mutex;

// Функция, принимающая соединения
void HandleConnection(socket_t client)
{
    char data[64];

    // Сначала получаем никнейм
    ssize_t nicknameBytes = recv(client, data, sizeof(data), 0);
    if (nicknameBytes <= 0)
    {
        close(client);
        return;
    }

    std::string nickname(data, nicknameBytes);

    // Добавляем клиента в общий список
    {
        std::lock_guard lock(mutex);
        clients.push_back(client);
        std::cout << nickname << " joined the chat!" << std::endl;
    }

    while (true)
    {
        ssize_t bytes = recv(client, data, sizeof(data), 0);
        if (bytes <= 0)
            break;

        std::string message = nickname + ": " + std::string(data, bytes);

        std::lock_guard lock(mutex);

        std::cout << message << std::endl;

        // Отправляем сообщение всем, кроме отправителя
        for (socket_t other : clients)
        {
            if (other != client)
            {
                send(other, message.c_str(),
                     static_cast<netsize_t>(message.size()), 0);
            }
        }
    }

    // Удаляем отключившегося клиента
    {
        std::lock_guard lock(mutex);

        clients.erase(
            std::remove(clients.begin(), clients.end(), client),
            clients.end()
        );

        std::cout << nickname << " disconnected." << std::endl;
    }

    close(client);
}

int main()
{
    Startup();

    auto stopFunc = [](int){ run = false; };
    std::signal(SIGINT, stopFunc);
    std::signal(SIGTERM, stopFunc);

    // Создаем файловый дескриптор сокета:
    // - AF_INET означает "Address Family - internet IPv4"
    // - SOCK_STREAM - это потоковый сокет, для взаимодействия по сети будет использоваться
    //                 протокол транспортного уровня TCP (выполняется контроль передачи)
    // - 0 - протокол выбирается автоматически, однако можно указать что-либо конкретное
    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == -1)
    {
        std::cerr << "Error creating socket: " << std::strerror( errno ) << std::endl;
        return 1;
    }

    // Задаем адрес сервера, по которому будет закреплен сокет 
    // Например, 127.0.0.1:12345
    // По хорошему, этот адрес должен быть не петлей, но для теста сойдет
    std::string address = "127.0.0.1";
    short port = 12345;

    // Этими действиями мы преобразуем адрес к нужному внутреннему представлению
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    // Обратите внимание на функцию htons - она расшифровывается как
    // Host TO Network Short - перевести порядок следования байт в числе типа short из хостового в сетевой
    // Сетевой порядок следования байт - это Big Endian, а на хосте с архитектурой x86 - Little Endian.
    addr.sin_port = htons(port);
    inet_pton(AF_INET, address.c_str(), &addr.sin_addr);

    // Закрепляем сокет сервера за переданным адресом
    int rv = bind(sock, reinterpret_cast< sockaddr* >( &addr ), sizeof(sockaddr_in));
    if (rv == -1)
    {
        std::cerr << "Error binding socket: " << std::strerror( errno ) << std::endl;
        close(sock); // При любой ошибке и дальше нужно сначала закрыть сокет, а потом выйти
        return 1;
    }

    // Прослушиваем сокет на наличие ожидающих обработки подключений
    // Второй аргумент здесь - это максимальное количество ожидаемых подключений в очереди
    rv = listen(sock, 1);
    if (rv == -1)
    {
        std::cerr << "Error listening socket: " << std::strerror( errno ) << std::endl;
        close(sock);
        return 1;
    }

    std::cout << "Started listening connections on " << address << ":" << port << std::endl;

    // Пул потоков (упрощенный), в каждом потоке будем обрабатывать подключения отдельно
    std::list<std::thread> threadPool;
    while(run)
    {
        socket_t client = accept(sock, nullptr, nullptr);
        if (client == INVALID_SOCKET)
        {
            std::cerr << "Error accepting client: " << std::strerror( errno ) << std::endl;
            close(sock);
            return 1;
        }

        {
            std::lock_guard lock(mutex);
            std::cout << "New client connected!" << std::endl;
        }

        threadPool.emplace_back(HandleConnection, client);
    }

    for (auto& thr : threadPool)
    {
        thr.detach();
    }
    
    std::cout << "Finished!" << std::endl;

    // Закрываем сокет, вместе с ним соединение
    close(sock);

    Cleanup();
    return 0;
}