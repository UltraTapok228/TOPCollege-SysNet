#include "ticket.hpp"

#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

int main()
{
    Startup();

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
    addr.sin_port = htons(12345);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1)
    {
        std::cerr << "Error binding to port 12345" << std::endl;
        close(serverSock);
        Cleanup();
        return 1;
    }

    if (listen(serverSock, 5) == -1)
    {
        std::cerr << "Error listening on socket" << std::endl;
        close(serverSock);
        Cleanup();
        return 1;
    }

    std::cout << "Support ticket server started on 127.0.0.1:12345..." << std::endl;

    while (true)
    {
        sockaddr_in clientAddr{};
        socklen_t clientLen = sizeof(clientAddr);
        socket_t clientSock = accept(serverSock, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);
        if (clientSock == -1)
        {
            continue;
        }

        uint32_t netSize = 0;
        if (recvAll(clientSock, reinterpret_cast<char*>(&netSize), sizeof(netSize)))
        {
            uint32_t payloadSize = ntohl(netSize);
            std::vector<char> payload(payloadSize);

            Ticket ticket;
            if (recvAll(clientSock, payload.data(), payloadSize) && Ticket::deserialize(payload, ticket))
            {
                std::ostringstream oss;
                oss << "=== New Support Ticket ===\n"
                    << "Applicant: " << ticket.applicantName << "\n"
                    << "Description: " << ticket.description << "\n"
                    << "Priority: " << ticket.priority << "\n"
                    << "Resolution time (h): " << std::fixed << std::setprecision(2) << ticket.resolutionHours << "\n"
                    << "==========================\n\n";

                std::cout << oss.str();

                std::ofstream file("tickets.txt", std::ios::app);
                if (file.is_open())
                {
                    file << oss.str();
                }
            }
            else
            {
                std::cerr << "Error deserializing ticket." << std::endl;
            }
        }

        close(clientSock);
    }

    close(serverSock);
    Cleanup();
    return 0;
}
