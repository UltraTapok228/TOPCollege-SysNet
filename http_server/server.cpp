#include <network_common.hpp>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

bool sendAll(socket_t sock, const char* data, size_t totalSize)
{
    size_t sent = 0;
    while (sent < totalSize)
    {
        ssize_t n = send(sock, data + sent, static_cast<netsize_t>(totalSize - sent), 0);
        if (n <= 0)
        {
            return false;
        }
        sent += static_cast<size_t>(n);
    }
    return true;
}

std::string buildResponse(const std::string& status, const std::string& body)
{
    std::ostringstream oss;
    oss << "HTTP/1.1 " << status << "\r\n"
        << "Content-Type: text/plain; charset=utf-8\r\n"
        << "Content-Length: " << body.size() << "\r\n"
        << "Connection: close\r\n"
        << "\r\n"
        << body;
    return oss.str();
}

int main(int argc, char* argv[])
{
    Startup();

    // Корень путей — директория исполняемого файла сервера
    fs::path baseDir = (argc > 0)
        ? fs::weakly_canonical(fs::path(argv[0])).parent_path()
        : fs::current_path();

    socket_t serverSock = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSock == -1)
    {
        std::cerr << "Error creating socket" << std::endl;
        Cleanup();
        return 1;
    }

    int opt = 1;
    setsockopt(serverSock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8081);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1)
    {
        std::cerr << "Error binding to port 8081" << std::endl;
        close(serverSock);
        Cleanup();
        return 1;
    }

    if (listen(serverSock, 10) == -1)
    {
        std::cerr << "Error listening on socket" << std::endl;
        close(serverSock);
        Cleanup();
        return 1;
    }

    std::cout << "HTTP server started on http://127.0.0.1:8081" << std::endl;
    std::cout << "Root directory: " << baseDir.string() << std::endl;

    while (true)
    {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        socket_t clientSock = accept(serverSock, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (clientSock == -1)
        {
            continue;
        }

        char buffer[4096]{};
        ssize_t received = recv(clientSock, buffer, static_cast<netsize_t>(sizeof(buffer) - 1), 0);
        if (received <= 0)
        {
            close(clientSock);
            continue;
        }

        // Парсим первую строку HTTP-запроса: METHOD /path HTTP/1.1
        std::istringstream reqStream(std::string(buffer, static_cast<size_t>(received)));
        std::string method, rawPath;
        reqStream >> method >> rawPath;

        std::cout << "Request: " << method << " " << rawPath << std::endl;

        // Убираем query-параметры (если есть) и ведущий слэш '/'
        size_t qPos = rawPath.find('?');
        if (qPos != std::string::npos)
        {
            rawPath = rawPath.substr(0, qPos);
        }
        if (!rawPath.empty() && rawPath[0] == '/')
        {
            rawPath.erase(0, 1);
        }

        fs::path relPath = fs::path(rawPath).lexically_normal();
        fs::path targetPath = baseDir / relPath;

        // Проверяем, что путь не выходит за пределы baseDir, файл существует и имеет расширение .txt или .log
        bool isSafePath = !relPath.empty() && relPath.string().rfind("..", 0) != 0;
        std::string ext = targetPath.extension().string();
        bool isAllowedExt = (ext == ".txt" || ext == ".log");

        std::string response;
        if (method == "GET" && isSafePath && isAllowedExt && fs::exists(targetPath) && fs::is_regular_file(targetPath))
        {
            std::ifstream file(targetPath, std::ios::binary);
            if (file.is_open())
            {
                std::ostringstream content;
                content << file.rdbuf();
                response = buildResponse("200 OK", content.str());
            }
            else
            {
                response = buildResponse("404 Not Found", "404 Not Found: Cannot open file '" + rawPath + "'.\n");
            }
        }
        else
        {
            response = buildResponse("404 Not Found", "404 Not Found: File '" + rawPath + "' does not exist or is not a .txt/.log file.\n");
        }

        sendAll(clientSock, response.data(), response.size());
        close(clientSock);
    }

    close(serverSock);
    Cleanup();
    return 0;
}
