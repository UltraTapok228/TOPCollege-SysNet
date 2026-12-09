#include "ticket.hpp"

#include <iostream>
#include <limits>

int main()
{
    Startup();

    Ticket ticket;

    std::cout << "Applicant name: ";
    std::getline(std::cin, ticket.applicantName);

    std::cout << "Problem description: ";
    std::getline(std::cin, ticket.description);

    std::cout << "Priority (integer, e.g. 1-5): ";
    while (!(std::cin >> ticket.priority))
    {
        std::cin.clear();
        std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
        std::cout << "Please enter an integer: ";
    }

    std::cout << "Resolution time (in hours, e.g. 2.5): ";
    while (!(std::cin >> ticket.resolutionHours))
    {
        std::cin.clear();
        std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
        std::cout << "Please enter a valid number: ";
    }

    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == -1)
    {
        std::cerr << "Error creating socket" << std::endl;
        Cleanup();
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(12345);
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

    if (connect(sock, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) == -1)
    {
        std::cerr << "Failed to connect to server 127.0.0.1:12345" << std::endl;
        close(sock);
        Cleanup();
        return 1;
    }

    std::vector<char> payload = ticket.serialize();
    uint32_t payloadSize = htonl(static_cast<uint32_t>(payload.size()));

    bool ok = sendAll(sock, reinterpret_cast<const char*>(&payloadSize), sizeof(payloadSize))
           && sendAll(sock, payload.data(), payload.size());

    if (ok)
    {
        std::cout << "Ticket successfully sent to the server!" << std::endl;
    }
    else
    {
        std::cerr << "Error sending ticket." << std::endl;
    }

    close(sock);
    Cleanup();
    return ok ? 0 : 1;
}
